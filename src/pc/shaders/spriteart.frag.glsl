#version 450

layout(location = 0) in vec2 uv; // in game pixels if psxScale is not zero
layout(location = 1) in vec4 tintFade; // and how much of it is gone

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D cape; // lining, outside
layout(set = 3, binding = 0) uniform Draw {
    int blend;
    int psxScale; // zero for painted sprites
    int pass;     // 0: over, 1: subtract, 2: PS1 framebuffer mask bit
    int mode;     // 0: as painted, 1: colors of the cape, 2: five tones,
                  // 3: palette of the moment, 4 and 5: light, 6: the screen,
                  // 7: painted, and dark as the PS1 makes it, 8: a cross
    float pixelU; // size of a game pixel in the picture
    float pixelV;
    float cornerU; // of the sprite in the picture, in game pixels
    float cornerV;
    int erased; // the game took points away from the sprite
    int partly; // only the colors with the STP bit are transparent. In mode 6
                // they have it in alpha
    int wraps;  // the picture goes on where it ends
    int unused2;
    // Mode 1: dark and light tone of the lining, then of the outside. Mode 2:
    // from the darkest to the lightest. No alpha means a color not drawn.
    vec4 colors[5];
    vec4 outline;
};
#ifdef SHAPE // everything but the body of Alucard: see spriteart_draw.h
layout(set = 3, binding = 1) uniform Shape {
    // Sprites that turn have two halves, as the PS1 draws them. This is the
    // line between them, and the sign of the half to draw or zero for both.
    vec4 side;
    // Mode 3: for every number in the map, the color that it has in the
    // painting in the low half and the one of this moment in the high half.
    uvec4 pairs[16];
    // and the numbers of the next color of the same thing, darker and lighter
    uvec4 ramps[16];
};
layout(set = 3, binding = 2) uniform Erased {
#else
layout(set = 3, binding = 1) uniform Erased {
#endif
    uvec4 points[160]; // 128 by 80 points of the game, two bits in each one
    uvec4 around[2];   // the same for all blocks of 16 by 16 out of there
    vec4 dark;
};

layout(location = 0) out vec4 result;

ivec2 psxTexel(vec2 at) {
    vec2 pos = at + 1.0 / 512.0;
    if (psxScale > 1) {
        // Step back to the first subpixel of a mirrored texel, as Psyz does.
        vec2 dx = dFdx(at);
        vec2 dy = dFdy(at);
        bvec2 alongX = greaterThanEqual(abs(dx), abs(dy));
        ivec2 nth = ivec2(gl_FragCoord.xy) % psxScale;
        vec2 steps = mix(vec2(nth.y), vec2(nth.x), alongX);
        vec2 back = max(-mix(dy, dx, alongX), vec2(0.0)) * steps;
        back = min(back, steps / float(psxScale));
        vec2 skew = mix(dx, dy, alongX);
        if (abs(skew.x) + abs(skew.y) > 1.0 / 1024.0) {
            bool mirrored = dx.x * dy.y < dx.y * dy.x;
            back = mirrored ? vec2(back.x, 0.0) : vec2(0.0);
        }
        pos += back;
    }
    return ivec2(floor(pos));
}

const vec3 luma = vec3(0.299, 0.587, 0.114);

vec4 recolor(vec4 c) {
    // The painting has the colors of the Twilight Cloak at its reddest: those
    // of the palette then give the same picture back, bit by bit.
    const vec3 liningDark = vec3(156.0, 8.0, 8.0) / 255.0;
    const vec3 liningLight = vec3(214.0, 8.0, 8.0) / 255.0;
    const vec3 outsideDark = vec3(8.0) / 255.0;
    const vec3 outsideLight = vec3(58.0) / 255.0;
    if (mode == 6) {
        // what it has in alpha is the STP bit: only black without it is nothing
        return c == vec4(0.0) ? c : vec4(c.rgb, 1.0);
    }
    if (mode == 0 || mode == 7 || c.a == 0.0) {
        return c;
    }
    vec3 p = c.rgb / c.a;
    if (mode == 2) {
        float at = sqrt(clamp(dot(p, luma), 0.0, 1.0)) * 4.0;
        int i = min(int(at), 3);
        return vec4(mix(colors[i], colors[i + 1], at - float(i)).rgb * c.a, c.a);
    }
    vec2 part = texture(cape, uv).rg;
    float t = smoothstep(0.25, 0.62, p.r);
    vec3 was = mix(liningDark, liningLight, t);
    vec4 now = mix(colors[0], colors[1], t);
    float hidden = part.r * (1.0 - now.a);
    // What the painting has besides that red is a hue of the same light: the
    // farther the new color is, the less it fits.
    vec3 rest = p - p.r / was.r * was;
    float far = min(distance(now.rgb, was) * 3.0, 1.0);
    c.rgb += part.r * (p.r / was.r * (now.rgb - was) +
                       far * (vec3(dot(rest, luma)) - rest));
    float light = dot(p, luma);
    t = smoothstep(0.06, 0.3, light);
    was = mix(outsideDark, outsideLight, t);
    now = mix(colors[2], colors[3], t);
    hidden += part.g * (1.0 - now.a);
    c.rgb += part.g * (0.35 + 0.65 * smoothstep(0.0, 0.12, light)) *
             (now.rgb - was);
    c = max(c, vec4(0.0));
    return c * (1.0 - min(hidden / c.a, 1.0));
}

#ifdef SHAPE
bool isOtherHalf() {
    return side.w != 0.0 &&
           (dot(side.xy, gl_FragCoord.xy) + side.z < 0.0) == (side.w > 0.0);
}

const int nothing = 255;

int numberAt(ivec2 at) {
    // the second picture is the map here
    int number = int(texelFetch(cape, at, 0).r * 255.0 + 0.5);
    return number < 64 ? number : nothing;
}

uint pairOf(int number) { return pairs[number >> 2][number & 3]; }

vec3 expand(uint color) {
    uvec3 c = (uvec3(color) >> uvec3(0u, 5u, 10u)) & 31u;
    return vec3((c * 255u + 15u) / 31u) / 255.0;
}

// What the palette of this moment changes in a color, and how much of it is
// left. The painting has many tones where the sprite has a few: between two
// of the same thing goes what is between their changes.
vec4 changeOf(int number, float light) {
    uint pair = pairOf(number);
    vec3 was = expand(pair & 0xFFFFu);
    vec4 change =
        vec4(expand(pair >> 16) - was, (pair >> 16) == 0u ? 0.0 : 1.0);
    float here = dot(was, luma);
    uint ramp = ramps[number >> 2][number & 3];
    int other = int(light < here ? ramp & 255u : ramp >> 8);
    if (other == nothing) {
        // black stays black
        change.rgb *= here > 0.0 ? min(light / here, 1.0) : 1.0;
        return change;
    }
    pair = pairOf(other);
    was = expand(pair & 0xFFFFu);
    vec4 next = vec4(expand(pair >> 16) - was, (pair >> 16) == 0u ? 0.0 : 1.0);
    float there = dot(was, luma);
    return there == here
               ? change
               : mix(change, next,
                     clamp((light - here) / (there - here), 0.0, 1.0));
}

// How much of what is around a point has the STP bit, for the sprites with
// some colors that are transparent and others that are not.
float stpAt() {
    ivec2 size = textureSize(cape, 0);
    vec2 at = uv * vec2(size) - 0.5;
    vec2 part = fract(at);
    float some = 0.0;
    float total = 0.0;
    for (int i = 0; i < 4; i++) {
        ivec2 corner = ivec2(i & 1, i >> 1);
        ivec2 texel = ivec2(floor(at)) + corner;
        int number = numberAt(clamp(texel, ivec2(0), size - 1));
        if (number != nothing) {
            vec2 near = mix(1.0 - part, part, vec2(corner));
            float weight = near.x * near.y + 1.0 / 4096.0;
            some += weight * float(pairOf(number) >> 31);
            total += weight;
        }
    }
    return total == 0.0 ? 1.0 : some / total;
}

// Light has no painting, only the colors that the game has for it at this
// moment. The map is much bigger than on the screen: every point of it gets
// its color and only then they are mixed, as in between two numbers there can
// be any color. In mode 5 the map goes on from a color to the next one, 16
// steps in each. Gives what is solid, and in more what the STP bit makes
// transparent.
vec4 lightAt(out vec4 more) {
    vec2 size = vec2(textureSize(cape, 0));
    // as soft as a painted edge, or as a point of the screen if that is more
    vec2 reach = max(fwidth(uv), vec2(pixelU, pixelV) * 0.4);
    vec4 solid = vec4(0.0);
    float total = 0.0;
    more = vec4(0.0);
    for (int i = 0; i < 49; i++) {
        vec2 step = vec2(i % 7 - 3, i / 7 - 3) / 3.0;
        float weight = exp(-2.0 * dot(step, step));
        ivec2 at = ivec2(floor((uv + step * reach) * size));
        total += weight;
        if (any(lessThan(at, ivec2(0))) ||
            any(greaterThanEqual(at, ivec2(size)))) {
            continue;
        }
        int number = int(texelFetch(cape, at, 0).r * 255.0 + 0.5);
        if (number == nothing) {
            continue;
        }
        float next = mode == 5 ? float(number & 15) / 16.0 : 0.0;
        number = mode == 5 ? number >> 4 : number;
        for (int j = 0; j < 2; j++) {
            uint color = pairOf(min(number + j, 63)) >> 16;
            float part = weight * (j == 0 ? 1.0 - next : next);
            vec4 c = color == 0u ? vec4(0.0) : vec4(expand(color), 1.0) * part;
            if (color >= 0x8000u) {
                more += c;
            } else {
                solid += c;
            }
        }
    }
    more /= total;
    return solid / total;
}

vec4 recolorShape(vec4 c) {
    if (mode != 3 || c.a == 0.0) {
        return c;
    }
    vec3 p = c.rgb / c.a;
    float light = dot(p, luma);
    ivec2 size = textureSize(cape, 0);
    vec2 at = uv * vec2(size) - 0.5;
    vec2 part = fract(at);
    vec4 change = vec4(0.0);
    float total = 0.0;
    for (int i = 0; i < 4; i++) {
        ivec2 corner = ivec2(i & 1, i >> 1);
        ivec2 texel = ivec2(floor(at)) + corner;
        int number = numberAt(clamp(texel, ivec2(0), size - 1));
        if (number != nothing) {
            vec2 near = mix(1.0 - part, part, vec2(corner));
            // enough to count when there is nothing else around
            float weight = near.x * near.y + 1.0 / 4096.0;
            change += weight * changeOf(number, light);
            total += weight;
        }
    }
    if (total == 0.0) {
        return c;
    }
    change /= total;
    p = clamp(p + change.rgb, 0.0, 1.0);
    return vec4(p, 1.0) * (c.a * change.a);
}
#endif

// The game draws one more pixel around the body in this color.
vec4 addOutline(vec4 c) {
    if (outline.a == 0.0) {
        return c;
    }
    float around = 0.0;
    for (int i = 0; i < 16; i++) {
        float angle = float(i) * 0.39269908;
        vec2 step = vec2(cos(angle) * pixelU, sin(angle) * pixelV);
        around = max(around, textureLod(picture, uv + step, 0.0).a);
        around = max(around, textureLod(picture, uv + step * 0.5, 0.0).a);
    }
    around *= 1.0 - c.a;
    return c + vec4(outline.rgb * around, around);
}

// The big crosses of Richter, see effectart.c: the picture is the crucifix, the
// cape is the blue cross and the tint is where the point is in the model.
float grainAt(ivec3 at) {
    uvec3 p = uvec3(at + 1024);
    uint n = (p.x * 0x8DA6B343u) ^ (p.y * 0xD8163841u) ^ (p.z * 0xCB1AB31Fu);
    n = (n ^ (n >> 13)) * 0x5BD1E995u;
    return float((n ^ (n >> 15)) & 0xFFFFu) / 32767.5 - 1.0;
}

float roughAt(vec3 at) {
    ivec3 low = ivec3(floor(at));
    vec3 part = smoothstep(vec3(0.0), vec3(1.0), at - floor(at));
    float sum = 0.0;
    for (int i = 0; i < 8; i++) {
        ivec3 corner = ivec3(i & 1, (i >> 1) & 1, i >> 2);
        vec3 near = mix(1.0 - part, part, vec3(corner));
        sum += grainAt(low + corner) * near.x * near.y * near.z;
    }
    return sum;
}

// When the light gets there, from 0 to 1: around the sapphire first, and then
// along the arms. The lower one is twice as long, so there it goes faster and
// is at all of the ends at once, and in the back a little later.
float orderAt(vec3 at) {
    vec2 from = vec2(abs(at.x), abs(at.y + 24.0));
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
vec3 burnAt(float d) {
    const float places[10] = float[10](
        -0.06, -0.034, -0.016, -0.003, 0.006, 0.015, 0.028, 0.05, 0.081, 0.205);
    const vec3 lights[10] = vec3[10](
        vec3(0.0), vec3(19.0, 23.0, 33.0), vec3(59.0, 71.0, 95.0),
        vec3(255.0), vec3(255.0, 255.0, 245.0), vec3(255.0, 206.0, 109.0),
        vec3(166.0, 84.0, 23.0), vec3(101.0, 48.0, 12.0),
        vec3(55.0, 24.0, 5.0), vec3(0.0));
    vec3 light = vec3(0.0);
    for (int i = 0; i < 9; i++) {
        if (d >= places[i] && d < places[i + 1]) {
            light = mix(lights[i], lights[i + 1],
                        (d - places[i]) / (places[i + 1] - places[i]));
        }
    }
    return light / 255.0;
}

vec4 crossAt(
    vec4 blue, vec4 last, vec3 at, float time,
    float lit, vec3 tone) {
    float d = time - orderAt(at);
    float glow = exp(-length(at - vec3(0.0, -24.0, -4.0)) / 14.0);
    blue.rgb += blue.rgb * lit * 0.35 +
                vec3(0.10, 0.30, 0.62) * (lit * (0.1 + glow) * blue.a);
    vec4 c = mix(blue, last, smoothstep(-0.008, 0.008, d));
    c.rgb = c.rgb * tone * (255.0 / 256.0) + burnAt(d * 0.65) * c.a;
    return min(c, vec4(1.0));
}

// What the game did to its point there: 0 nothing, 1 erased, 2 made dark.
uint pointAt(vec2 at) {
    ivec2 p = ivec2(floor(at)) + ivec2(4, 1); // as in the copy of the game
    if (all(greaterThanEqual(p, ivec2(0))) &&
        all(lessThan(p, ivec2(128, 80)))) {
        int i = p.y * 128 + p.x;
        return points[i >> 6][(i >> 4) & 3] >> ((i & 15) * 2) & 3u;
    }
    int i = (p.y & 15) * 16 + (p.x & 15);
    return around[i >> 7][(i >> 5) & 3] >> (i & 31) & 1u;
}

void main() {
    vec3 tint = tintFade.rgb;
    vec4 c;
    uint point = 0u;
    int abr = blend;
    float stpPart = 1.0;
#ifndef SHAPE
    if (mode == 8) {
        result = crossAt(texture(cape, uv), texture(picture, uv), tint,
                         colors[0].x, colors[0].y, colors[1].rgb);
        return;
    }
#endif
#ifdef SHAPE
    if (mode >= 4) {
        vec4 more;
        c = lightAt(more);
        if (isOtherHalf()) {
            discard;
        }
        c.rgb = min(c.rgb * tint * (255.0 / 256.0), vec3(1.0));
        more.rgb = min(more.rgb * tint * (255.0 / 256.0), vec3(1.0));
        result = abr < 0   ? c + more
                 : abr == 0 ? c + more * 0.5
                 : abr == 1 ? c + vec4(more.rgb, 0.0)
                 : abr == 3 ? c + vec4(more.rgb * 0.25, 0.0)
                 : pass == 1 ? vec4(more.rgb, 0.0)
                             : c;
        return;
    }
#endif
    if (psxScale != 0) {
        ivec2 size = textureSize(picture, 0);
        ivec2 at = psxTexel(uv);
        if (wraps != 0) {
            vec2 turn = floor(1.0 / vec2(pixelU, pixelV) + 0.5);
            at -= ivec2(turn * floor(vec2(at) / turn));
        }
        // the picture has the same point of the game many times
        ivec2 first = ivec2(vec2(at * size) * vec2(pixelU, pixelV) + 0.5);
        if (any(lessThan(at, ivec2(0))) || any(greaterThanEqual(first, size))) {
            discard;
        }
        c = texelFetch(picture, first, 0);
#ifdef SHAPE
        if (isOtherHalf()) {
            discard;
        }
        if (mode == 3) {
            int number = numberAt(first);
            uint color = number == nothing ? 0u : pairOf(number) >> 16;
            c = vec4((uvec3(color) >> uvec3(0u, 5u, 10u)) & 31u, 0.0) / 31.0;
            c.a = color == 0u ? 0.0 : color >= 0x8000u ? 0.5 : 1.0;
        }
#endif
        if (erased != 0) {
            point = pointAt(vec2(at) + 0.5 - vec2(cornerU, cornerV));
            c = point == 0u ? c : point == 1u ? vec4(0.0) : dark;
        }
        if (c.a == 0.0) {
            discard;
        }
        bool stp = c.a < 0.75;
        if (pass == 2) {
            result = vec4(0.0, 0.0, 0.0, stp ? 1.0 : 0.0);
            return;
        }
        if (abr == 2 && stp != (pass == 1)) {
            discard;
        }
        vec3 tex5 = floor(c.rgb * 31.0 + 0.5);
        vec3 col8 = min(floor(tint * 127.5 + 0.5), vec3(255.0));
        c = vec4(min(floor(tex5 * col8 / 128.0), vec3(31.0)) / 31.0, 1.0);
        if (!stp) {
            abr = -1;
        }
    } else {
#ifdef SHAPE
        c = recolorShape(texture(picture, uv));
        if (isOtherHalf()) { // after everything that looks at its neighbors
            discard;
        }
        if (mode == 2) {
            c = recolor(c);
        }
        if (partly != 0) {
            stpPart = stpAt();
        }
#else
        c = addOutline(recolor(texture(picture, uv)));
#endif
        if (erased != 0) {
            point = pointAt(uv / vec2(pixelU, pixelV) - vec2(cornerU, cornerV));
            c = point == 0u ? c : point == 1u ? vec4(0.0) : vec4(dark.rgb, 1.0);
        }
        c.rgb = min(c.rgb * tint * (255.0 / 256.0), vec3(c.a));
        if (mode == 6) {
            // what gets darker loses the half of a color of the PS1 on average
            vec3 lost = step(tint, vec3(127.75 / 127.5)) * (4.0 / 255.0);
            c.rgb = max(c.rgb - lost, vec3(0.0));
        }
        if (mode == 7 && c.a > 0.0) {
            // It adds up on itself for many frames, and the PS1 rounds every
            // time: the dark colors never add anything. Between two of them
            // goes what is between their results.
            vec3 at = clamp(texture(picture, uv).rgb / c.a * 31.0, 0.0, 31.0);
            vec3 light = floor(tint * 127.5 + 0.5) / 128.0;
            vec3 low = floor(at);
            c.rgb = mix(floor(low * light), floor((low + 1.0) * light),
                        at - low) / 31.0 * c.a;
        }
    }

    if (pass == 2) { // a painting that the game takes from the screen
        if (c.a < 0.5) {
            discard;
        }
        result = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    if (mode == 6 && partly != 0) {
        stpPart = step(0.5, texture(picture, uv).a);
    }
    c *= 1.0 - tintFade.a;
    if (abr == 0) {
        result = c * 0.5;
    } else if (abr == 1 || abr == 2) {
        result = vec4(c.rgb, 0.0);
    } else if (abr == 3) {
        result = vec4(c.rgb * 0.25, 0.0);
    } else {
        result = c;
    }
    if (stpPart < 1.0 || (mode == 6 && partly != 0)) {
        // the pass that subtracts has only the part that is transparent, and
        // then the other one has the rest, even if that is nothing: what comes
        // from the screen would add up all that was just taken away
        result = blend != 2  ? mix(c, result, stpPart)
                 : pass == 1 ? result * stpPart
                             : c * (1.0 - stpPart);
    }
}
