// The same as roomart.vert.glsl and roomart.frag.glsl: change them together
#include <metal_stdlib>
using namespace metal;

struct Place {
    float4 corners[4];
    float4 uv;
    float4 cell;
};

struct Tone {
    float4 tone;
    float4 options;
};

struct Fragment {
    float4 position [[position]];
    float2 uv;
    float2 cell;
};

vertex Fragment roomart_vertex(
    uint id [[vertex_id]], constant Place& in [[buffer(0)]]) {
    float2 corner = float2(id & 1, id >> 1);
    Fragment out;
    float3 at = in.corners[id].xyz;
    out.position = float4(at.xy * at.z, 0.0, at.z);
    out.uv = mix(in.uv.xy, in.uv.zw, corner);
    out.cell = mix(in.cell.xy, in.cell.zw, corner);
    return out;
}

fragment float4 roomart_fragment(
    Fragment in [[stage_in]], constant Tone& tone [[buffer(0)]],
    texture2d<float> picture [[texture(0)]],
    texture2d<float> light [[texture(1)]],
    sampler pictureSampler [[sampler(0)]],
    sampler lightSampler [[sampler(1)]]) {
    int2 size = int2(light.get_width(), light.get_height());
    float2 at = in.cell - float2(size) * floor(in.cell / float2(size));
    int2 tile = min(int2(at), size - 1);
    if (light.read(uint2(tile)).a < 0.5) {
        discard_fragment();
    }
    float4 c = picture.sample(pictureSampler, in.uv);
    if (tone.options.y > 0.5) {
        c.rgb = c.a * (1.0 - pow(max(1.0 - c.rgb / max(c.a, 0.001), 0.0),
                                 tone.tone.rgb));
    } else {
        c.rgb *= tone.tone.rgb;
    }
    if (tone.options.x > 0.5) {
        c.rgb *= light.sample(lightSampler, at / float2(size)).rgb;
    }
    return float4(min(c.rgb, float3(c.a)), c.a) * tone.tone.a;
}
