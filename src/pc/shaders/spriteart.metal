// Keep this in sync with spriteart.vert.glsl and spriteart.frag.glsl.
#include <metal_stdlib>
using namespace metal;

struct Quad {
    float4 positionUv[4];
    float4 tint[4];
};

struct Draw {
    int blend;
    int psxScale;
    int pass;
    int mode;
    float pixelU, pixelV;
    float cornerU, cornerV;
    int erased;
    int partly, wraps, unused2;
    float4 colors[5];
    float4 outline;
};

struct Erased {
    uint4 points[160];
    uint4 around[2];
    float4 dark;
};

struct Shape {
    float4 side;
    uint4 pairs[16];
    uint4 ramps[16];
};

struct Fragment {
    float4 position [[position]];
    float2 uv;
    float3 tint;
    float fade; // how much of it is gone
};

vertex Fragment spriteart_vertex(
    uint id [[vertex_id]], uint instance [[instance_id]],
    constant Quad* quads [[buffer(0)]]) {
    constant Quad& quad = quads[instance];
    float4 corner = quad.positionUv[id];
    Fragment out;
    out.position = float4(corner.xy, 0.0, 1.0);
    out.uv = corner.zw;
    out.tint = quad.tint[id].rgb;
    out.fade = quad.tint[id].a;
    return out;
}

static int2 psxTexel(float2 at, float2 position, constant Draw& draw) {
    float2 pos = at + 1.0 / 512.0;
    if (draw.psxScale > 1) {
        float2 dx = dfdx(at);
        float2 dy = dfdy(at);
        bool2 alongX = abs(dx) >= abs(dy);
        int2 nth = int2(position) % draw.psxScale;
        float2 steps = select(float2(nth.y), float2(nth.x), alongX);
        float2 back = max(-select(dy, dx, alongX), float2(0.0)) * steps;
        back = min(back, steps / float(draw.psxScale));
        float2 skew = select(dx, dy, alongX);
        if (abs(skew.x) + abs(skew.y) > 1.0 / 1024.0) {
            bool mirrored = dx.x * dy.y < dx.y * dy.x;
            back = mirrored ? float2(back.x, 0.0) : float2(0.0);
        }
        pos += back;
    }
    return int2(floor(pos));
}

constant float3 luma = float3(0.299, 0.587, 0.114);

static float4 recolor(float4 c, float2 part, constant Draw& draw) {
    const float3 liningDark = float3(156.0, 8.0, 8.0) / 255.0;
    const float3 liningLight = float3(214.0, 8.0, 8.0) / 255.0;
    const float3 outsideDark = float3(8.0) / 255.0;
    const float3 outsideLight = float3(58.0) / 255.0;
    if (draw.mode == 6) {
        return all(c == 0.0) ? c : float4(c.rgb, 1.0);
    }
    if (draw.mode == 0 || draw.mode == 7 || c.a == 0.0) {
        return c;
    }
    float3 p = c.rgb / c.a;
    if (draw.mode == 2) {
        float at = sqrt(clamp(dot(p, luma), 0.0, 1.0)) * 4.0;
        int i = min(int(at), 3);
        return float4(
            mix(draw.colors[i], draw.colors[i + 1], at - float(i)).rgb * c.a,
            c.a);
    }
    float t = smoothstep(0.25, 0.62, p.r);
    float3 was = mix(liningDark, liningLight, t);
    float4 now = mix(draw.colors[0], draw.colors[1], t);
    float hidden = part.r * (1.0 - now.a);
    float3 rest = p - p.r / was.r * was;
    float far = min(distance(now.rgb, was) * 3.0, 1.0);
    c.rgb += part.r * (p.r / was.r * (now.rgb - was) +
                       far * (float3(dot(rest, luma)) - rest));
    float light = dot(p, luma);
    t = smoothstep(0.06, 0.3, light);
    was = mix(outsideDark, outsideLight, t);
    now = mix(draw.colors[2], draw.colors[3], t);
    hidden += part.g * (1.0 - now.a);
    c.rgb += part.g * (0.35 + 0.65 * smoothstep(0.0, 0.12, light)) *
             (now.rgb - was);
    c = max(c, float4(0.0));
    return c * (1.0 - min(hidden / c.a, 1.0));
}

constant int nothing = 255;

static int numberAt(int2 at, texture2d<float> map) {
    int number = int(map.read(uint2(at)).r * 255.0 + 0.5);
    return number < 64 ? number : nothing;
}

static uint pairOf(int number, constant Shape& shape) {
    return shape.pairs[number >> 2][number & 3];
}

static float3 expand(uint color) {
    uint3 c = (uint3(color) >> uint3(0, 5, 10)) & 31;
    return float3((c * 255 + 15) / 31) / 255.0;
}

static float4 changeOf(int number, float light, constant Shape& shape) {
    uint pair = pairOf(number, shape);
    float3 was = expand(pair & 0xFFFF);
    float4 change =
        float4(expand(pair >> 16) - was, (pair >> 16) == 0 ? 0.0 : 1.0);
    float here = dot(was, luma);
    uint ramp = shape.ramps[number >> 2][number & 3];
    int other = int(light < here ? ramp & 255 : ramp >> 8);
    if (other == nothing) {
        change.rgb *= here > 0.0 ? min(light / here, 1.0) : 1.0;
        return change;
    }
    pair = pairOf(other, shape);
    was = expand(pair & 0xFFFF);
    float4 next =
        float4(expand(pair >> 16) - was, (pair >> 16) == 0 ? 0.0 : 1.0);
    float there = dot(was, luma);
    return there == here
               ? change
               : mix(change, next,
                     clamp((light - here) / (there - here), 0.0, 1.0));
}

static float stpAt(float2 uv, constant Shape& shape, texture2d<float> map) {
    int2 size = int2(map.get_width(), map.get_height());
    float2 at = uv * float2(size) - 0.5;
    float2 part = fract(at);
    float some = 0.0;
    float total = 0.0;
    for (int i = 0; i < 4; i++) {
        int2 corner = int2(i & 1, i >> 1);
        int2 texel = int2(floor(at)) + corner;
        int number = numberAt(clamp(texel, int2(0), size - 1), map);
        if (number != nothing) {
            float2 near = mix(1.0 - part, part, float2(corner));
            float weight = near.x * near.y + 1.0 / 4096.0;
            some += weight * float(pairOf(number, shape) >> 31);
            total += weight;
        }
    }
    return total == 0.0 ? 1.0 : some / total;
}

static float4 lightAt(float2 uv, constant Draw& draw, constant Shape& shape,
                      texture2d<float> map, thread float4& more) {
    float2 size = float2(map.get_width(), map.get_height());
    float2 reach = max(fwidth(uv), float2(draw.pixelU, draw.pixelV) * 0.4);
    float4 solid = float4(0.0);
    float total = 0.0;
    more = float4(0.0);
    for (int i = 0; i < 49; i++) {
        float2 step = float2(i % 7 - 3, i / 7 - 3) / 3.0;
        float weight = exp(-2.0 * dot(step, step));
        int2 at = int2(floor((uv + step * reach) * size));
        total += weight;
        if (any(at < 0) || any(at >= int2(size))) {
            continue;
        }
        int number = int(map.read(uint2(at)).r * 255.0 + 0.5);
        if (number == nothing) {
            continue;
        }
        float next = draw.mode == 5 ? float(number & 15) / 16.0 : 0.0;
        number = draw.mode == 5 ? number >> 4 : number;
        for (int j = 0; j < 2; j++) {
            uint color = pairOf(min(number + j, 63), shape) >> 16;
            float part = weight * (j == 0 ? 1.0 - next : next);
            float4 c =
                color == 0 ? float4(0.0) : float4(expand(color), 1.0) * part;
            if (color >= 0x8000) {
                more += c;
            } else {
                solid += c;
            }
        }
    }
    more /= total;
    return solid / total;
}

static float4 recolorShape(float4 c, float2 uv, constant Draw& draw,
                           constant Shape& shape, texture2d<float> map) {
    if (draw.mode != 3 || c.a == 0.0) {
        return c;
    }
    float3 p = c.rgb / c.a;
    float light = dot(p, luma);
    int2 size = int2(map.get_width(), map.get_height());
    float2 at = uv * float2(size) - 0.5;
    float2 part = fract(at);
    float4 change = float4(0.0);
    float total = 0.0;
    for (int i = 0; i < 4; i++) {
        int2 corner = int2(i & 1, i >> 1);
        int2 texel = int2(floor(at)) + corner;
        int number = numberAt(clamp(texel, int2(0), size - 1), map);
        if (number != nothing) {
            float2 near = mix(1.0 - part, part, float2(corner));
            float weight = near.x * near.y + 1.0 / 4096.0;
            change += weight * changeOf(number, light, shape);
            total += weight;
        }
    }
    if (total == 0.0) {
        return c;
    }
    change /= total;
    p = clamp(p + change.rgb, 0.0, 1.0);
    return float4(p, 1.0) * (c.a * change.a);
}

static float4 addOutline(float4 c, float2 uv, constant Draw& draw,
                         texture2d<float> picture, sampler filter) {
    if (draw.outline.a == 0.0) {
        return c;
    }
    float around = 0.0;
    for (int i = 0; i < 16; i++) {
        float angle = float(i) * 0.39269908;
        float2 step =
            float2(cos(angle) * draw.pixelU, sin(angle) * draw.pixelV);
        around = max(around, picture.sample(filter, uv + step, level(0)).a);
        around =
            max(around, picture.sample(filter, uv + step * 0.5, level(0)).a);
    }
    around *= 1.0 - c.a;
    return c + float4(draw.outline.rgb * around, around);
}

// The big crosses of Richter, see effectart.c: the picture is the crucifix, the
// cape is the blue cross and the tint is where the point is in the model.
static float grainAt(int3 at) {
    uint3 p = uint3(at + 1024);
    uint n = (p.x * 0x8DA6B343u) ^ (p.y * 0xD8163841u) ^ (p.z * 0xCB1AB31Fu);
    n = (n ^ (n >> 13)) * 0x5BD1E995u;
    return float((n ^ (n >> 15)) & 0xFFFFu) / 32767.5 - 1.0;
}

static float roughAt(float3 at) {
    int3 low = int3(floor(at));
    float3 part = smoothstep(float3(0.0), float3(1.0), at - floor(at));
    float sum = 0.0;
    for (int i = 0; i < 8; i++) {
        int3 corner = int3(i & 1, (i >> 1) & 1, i >> 2);
        float3 near = mix(1.0 - part, part, float3(corner));
        sum += grainAt(low + corner) * near.x * near.y * near.z;
    }
    return sum;
}

// When the light gets there, from 0 to 1: around the sapphire first, and then
// along the arms. The lower one is twice as long, so there it goes faster and
// is at all of the ends at once, and in the back a little later.
static float orderAt(float3 at) {
    float2 from = float2(abs(at.x), abs(at.y + 24.0));
    float longest = max(from.x, from.y);
    float far =
        mix(length(from), longest, clamp((longest - 5.0) / 6.0, 0.0, 1.0));
    if (at.y + 24.0 > from.x && far > 8.0) {
        far = 8.0 + (far - 8.0) * 40.0 / 88.0;
    }
    float rough = roughAt(at / 2.6) + roughAt(at / 1.2 + 31.0) * 0.5 +
                  roughAt(at / 0.6 + 67.0) * 0.2;
    return 0.02 + 0.86 * min(far / 48.0, 1.02) + 0.05 * (at.z + 4.0) / 8.0 +
           rough * 0.1;
}

// What the light adds, from just ahead of it to what is left glowing behind
static float3 burnAt(float d) {
    const float places[10] = {-0.06, -0.034, -0.016, -0.003, 0.006, 0.015,
                              0.028, 0.05, 0.081, 0.205};
    const float3 lights[10] = {
        float3(0.0), float3(19.0, 23.0, 33.0), float3(59.0, 71.0, 95.0),
        float3(255.0), float3(255.0, 255.0, 245.0), float3(255.0, 206.0, 109.0),
        float3(166.0, 84.0, 23.0), float3(101.0, 48.0, 12.0),
        float3(55.0, 24.0, 5.0), float3(0.0)};
    float3 light = float3(0.0);
    for (int i = 0; i < 9; i++) {
        if (d >= places[i] && d < places[i + 1]) {
            light = mix(lights[i], lights[i + 1],
                        (d - places[i]) / (places[i + 1] - places[i]));
        }
    }
    return light / 255.0;
}

static float4 crossAt(
    float4 blue, float4 last, float3 at, float time,
    float lit, float3 tone) {
    float d = time - orderAt(at);
    float glow = exp(-length(at - float3(0.0, -24.0, -4.0)) / 14.0);
    blue.rgb += blue.rgb * lit * 0.35 +
                float3(0.10, 0.30, 0.62) * (lit * (0.1 + glow) * blue.a);
    float4 c = mix(blue, last, smoothstep(-0.008, 0.008, d));
    c.rgb = c.rgb * tone * (255.0 / 256.0) + burnAt(d * 0.65) * c.a;
    return min(c, float4(1.0));
}

static uint pointAt(float2 at, constant Erased& e) {
    int2 p = int2(floor(at)) + int2(4, 1);
    if (all(p >= 0) && all(p < int2(128, 80))) {
        int i = p.y * 128 + p.x;
        return e.points[i >> 6][(i >> 4) & 3] >> ((i & 15) * 2) & 3u;
    }
    int i = (p.y & 15) * 16 + (p.x & 15);
    return e.around[i >> 7][(i >> 5) & 3] >> (i & 31) & 1u;
}

fragment float4 spriteart_fragment(
    Fragment in [[stage_in]], constant Draw& draw [[buffer(0)]],
    constant Erased& erased [[buffer(1)]],
    texture2d<float> picture [[texture(0)]], sampler filter [[sampler(0)]],
    texture2d<float> cape [[texture(1)]], sampler capeFilter [[sampler(1)]]) {
    const float2 pixel = float2(draw.pixelU, draw.pixelV);
    const float2 corner = float2(draw.cornerU, draw.cornerV);
    float4 c;
    int abr = draw.blend;
    uint point = 0;
    if (draw.mode == 8) {
        return crossAt(cape.sample(capeFilter, in.uv),
                       picture.sample(filter, in.uv), in.tint,
                       draw.colors[0].x, draw.colors[0].y, draw.colors[1].rgb);
    }
    if (draw.psxScale != 0) {
        int2 size = int2(picture.get_width(), picture.get_height());
        int2 at = psxTexel(in.uv, in.position.xy, draw);
        if (draw.wraps != 0) {
            float2 turn = floor(1.0 / pixel + 0.5);
            at -= int2(turn * floor(float2(at) / turn));
        }
        int2 first = int2(float2(at * size) * pixel + 0.5);
        if (any(at < 0) || any(first >= size)) {
            discard_fragment();
        }
        c = picture.read(uint2(first));
        if (draw.erased != 0) {
            point = pointAt(float2(at) + 0.5 - corner, erased);
            c = point == 0 ? c : point == 1 ? float4(0.0) : erased.dark;
        }
        if (c.a == 0.0) {
            discard_fragment();
        }
        bool stp = c.a < 0.75;
        if (draw.pass == 2) {
            return float4(0.0, 0.0, 0.0, stp ? 1.0 : 0.0);
        }
        if (abr == 2 && stp != (draw.pass == 1)) {
            discard_fragment();
        }
        float3 tex5 = floor(c.rgb * 31.0 + 0.5);
        float3 col8 = min(floor(in.tint * 127.5 + 0.5), float3(255.0));
        c = float4(min(floor(tex5 * col8 / 128.0), float3(31.0)) / 31.0, 1.0);
        if (!stp) {
            abr = -1;
        }
    } else {
        c = recolor(picture.sample(filter, in.uv),
                    cape.sample(capeFilter, in.uv).rg, draw);
        c = addOutline(c, in.uv, draw, picture, filter);
        if (draw.erased != 0) {
            point = pointAt(in.uv / pixel - corner, erased);
            c = point == 0   ? c
                : point == 1 ? float4(0.0)
                             : float4(erased.dark.rgb, 1.0);
        }
        c.rgb = min(c.rgb * in.tint * (255.0 / 256.0), float3(c.a));
        if (draw.mode == 6) {
            float3 lost = step(in.tint, float3(127.75 / 127.5)) * (4.0 / 255.0);
            c.rgb = max(c.rgb - lost, float3(0.0));
        }
        if (draw.mode == 7 && c.a > 0.0) {
            float3 at = clamp(picture.sample(filter, in.uv).rgb / c.a * 31.0,
                              0.0, 31.0);
            float3 light = floor(in.tint * 127.5 + 0.5) / 128.0;
            float3 low = floor(at);
            c.rgb = mix(floor(low * light), floor((low + 1.0) * light),
                        at - low) / 31.0 * c.a;
        }
    }

    if (draw.pass == 2) {
        if (c.a < 0.5) {
            discard_fragment();
        }
        return float4(0.0, 0.0, 0.0, 1.0);
    }
    c *= 1.0 - in.fade;
    float4 result = abr == 0               ? c * 0.5
                    : abr == 1 || abr == 2 ? float4(c.rgb, 0.0)
                    : abr == 3             ? float4(c.rgb * 0.25, 0.0)
                                           : c;
    if (draw.mode == 6 && draw.partly != 0 &&
        picture.sample(filter, in.uv).a < 0.5) {
        result = draw.blend == 2 && draw.pass == 1 ? float4(0.0) : c;
    } else if (draw.mode == 6 && draw.partly != 0 && draw.blend == 2 &&
               draw.pass == 0) {
        result = float4(0.0);
    }
    return result;
}

// The same for everything but the body of Alucard: compare it with the parts
// of spriteart.frag.glsl that need SHAPE.
fragment float4 spriteart_shape(
    Fragment in [[stage_in]], constant Draw& draw [[buffer(0)]],
    constant Shape& shape [[buffer(1)]], constant Erased& erased [[buffer(2)]],
    texture2d<float> picture [[texture(0)]], sampler filter [[sampler(0)]],
    texture2d<float> map [[texture(1)]], sampler mapFilter [[sampler(1)]]) {
    float4 c;
    int abr = draw.blend;
    float stpPart = 1.0;
    const float2 pixel = float2(draw.pixelU, draw.pixelV);
    const float2 corner = float2(draw.cornerU, draw.cornerV);
    uint point = 0;
    bool isOtherHalf =
        shape.side.w != 0.0 &&
        (dot(shape.side.xy, in.position.xy) + shape.side.z < 0.0) ==
            (shape.side.w > 0.0);
    if (draw.mode >= 4) {
        float4 more;
        c = lightAt(in.uv, draw, shape, map, more);
        if (isOtherHalf) {
            discard_fragment();
        }
        c.rgb = min(c.rgb * in.tint * (255.0 / 256.0), float3(1.0));
        more.rgb = min(more.rgb * in.tint * (255.0 / 256.0), float3(1.0));
        return abr < 0         ? c + more
               : abr == 0      ? c + more * 0.5
               : abr == 1      ? c + float4(more.rgb, 0.0)
               : abr == 3      ? c + float4(more.rgb * 0.25, 0.0)
               : draw.pass == 1 ? float4(more.rgb, 0.0)
                                : c;
    }
    if (draw.psxScale != 0) {
        int2 size = int2(picture.get_width(), picture.get_height());
        int2 at = psxTexel(in.uv, in.position.xy, draw);
        int2 first = int2(float2(at * size) * pixel + 0.5);
        if (any(at < 0) || any(first >= size) || isOtherHalf) {
            discard_fragment();
        }
        c = picture.read(uint2(first));
        if (draw.mode == 3) {
            int number = numberAt(first, map);
            uint color = number == nothing ? 0 : pairOf(number, shape) >> 16;
            c = float4(float3((uint3(color) >> uint3(0, 5, 10)) & 31), 0.0) /
                31.0;
            c.a = color == 0 ? 0.0 : color >= 0x8000 ? 0.5 : 1.0;
        }
        if (draw.erased != 0) {
            point = pointAt(float2(at) + 0.5 - corner, erased);
            c = point == 0 ? c : point == 1 ? float4(0.0) : erased.dark;
        }
        if (c.a == 0.0) {
            discard_fragment();
        }
        bool stp = c.a < 0.75;
        if (draw.pass == 2) {
            return float4(0.0, 0.0, 0.0, stp ? 1.0 : 0.0);
        }
        if (abr == 2 && stp != (draw.pass == 1)) {
            discard_fragment();
        }
        float3 tex5 = floor(c.rgb * 31.0 + 0.5);
        float3 col8 = min(floor(in.tint * 127.5 + 0.5), float3(255.0));
        c = float4(min(floor(tex5 * col8 / 128.0), float3(31.0)) / 31.0, 1.0);
        if (!stp) {
            abr = -1;
        }
    } else {
        c = recolorShape(
            picture.sample(filter, in.uv), in.uv, draw, shape, map);
        if (isOtherHalf) {
            discard_fragment();
        }
        if (draw.mode == 2) {
            c = recolor(c, float2(0.0), draw);
        }
        if (draw.partly != 0) {
            stpPart = stpAt(in.uv, shape, map);
        }
        if (draw.erased != 0) {
            point = pointAt(in.uv / pixel - corner, erased);
            c = point == 0   ? c
                : point == 1 ? float4(0.0)
                             : float4(erased.dark.rgb, 1.0);
        }
        c.rgb = min(c.rgb * in.tint * (255.0 / 256.0), float3(c.a));
    }

    float4 result = abr == 0               ? c * 0.5
                    : abr == 1 || abr == 2 ? float4(c.rgb, 0.0)
                    : abr == 3             ? float4(c.rgb * 0.25, 0.0)
                                           : c;
    if (draw.partly != 0) { // see spriteart.frag.glsl
        result = draw.blend != 2  ? mix(c, result, stpPart)
                 : draw.pass == 1 ? result * stpPart
                                  : c * (1.0 - stpPart);
    }
    return result;
}
