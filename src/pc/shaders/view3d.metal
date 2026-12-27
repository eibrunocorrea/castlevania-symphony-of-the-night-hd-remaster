// The same as view3d.vert.glsl and view3d.frag.glsl: change them together
#include <metal_stdlib>
using namespace metal;

struct Vertex {
    float3 pos [[attribute(0)]];
    int2 uv [[attribute(1)]];
    float4 color [[attribute(2)]];
    uint2 tex [[attribute(3)]];
    uint4 window [[attribute(4)]];
    uint4 bounds [[attribute(5)]];
    float4 normal [[attribute(6)]];
};

struct Fragment {
    float4 position [[position]];
    float3 pos;
    float2 uv;
    float4 color;
    uint2 tex [[flat]];
    uint4 window [[flat]];
    uint4 bounds [[flat]];
    float4 normal [[flat]];
};

struct Light {
    float4 lampPos;
    float4 lampColor;
};

vertex Fragment view3d_vertex(
    Vertex in [[stage_in]], constant float4x4& camera [[buffer(0)]]) {
    Fragment out;
    out.position = camera * float4(in.pos, 1.0);
    out.pos = in.pos;
    out.uv = float2(in.uv);
    out.color = in.color;
    out.tex = in.tex;
    out.window = in.window;
    out.bounds = in.bounds;
    out.normal = in.normal;
    return out;
}

static uint toU16(float4 c) {
    uint4 i = uint4(c * float4(31.0, 31.0, 31.0, 1.0) + 0.5);
    return i.r | (i.g << 5) | (i.b << 10) | (i.a << 15);
}

static float4 texel(Fragment in, texture2d<float> vram) {
    uint2 at = uint2(
        clamp(floor(in.uv), float2(in.bounds.xy), float2(in.bounds.zw)));
    at = (at & in.window.xy) | in.window.zw;
    uint2 page = uint2((in.tex.x & 15) * 64, ((in.tex.x >> 4) & 1) * 256);
    uint depth = (in.tex.x >> 7) & 3;
    if (depth >= 2) {
        return vram.read(page + at);
    }
    uint shift = 2 - depth, bits = 4u << depth;
    uint word = toU16(vram.read(page + uint2(at.x >> shift, at.y)));
    uint nth = at.x & ((1u << shift) - 1);
    uint index = (word >> (nth * bits)) & ((1u << bits) - 1);
    return vram.read(uint2((in.tex.y & 63) * 16 + index, in.tex.y >> 6));
}

fragment float4 view3d_fragment(
    Fragment in [[stage_in]], constant Light& light [[buffer(0)]],
    texture2d<float> vram [[texture(0)]], sampler unused [[sampler(0)]]) {
    float4 t = float4(1.0);
    float3 c = floor(in.color.rgb * 255.0 + 0.5);
    if ((in.tex.x & 0x8000) == 0) {
        t = texel(in, vram);
        if (all(t == float4(0.0))) {
            discard_fragment();
        }
        c = min(floor(t.rgb * 31.0 + 0.5) * c / 16.0, float3(255.0));
    }
    if (in.normal.w > 0.0) {
        float3 l = light.lampPos.xyz - in.pos;
        float far = length(l);
        float near = max(1.0 - far / light.lampPos.w, 0.0);
        float facing = max(dot(in.normal.xyz, l / far), 0.0);
        c = c / 255.0 *
            (1.0 + light.lampColor.rgb * near * near * facing * in.normal.w);
    } else {
        c = floor(c / 8.0) / 31.0;
    }
    if (in.color.a < 0.75 && t.a > 0.5) {
        uint mode = (in.tex.x >> 5) & 3;
        return mode == 0   ? float4(c * 0.5, 0.5)
               : mode == 3 ? float4(c * 0.25, 0.0)
                           : float4(c, 0.0);
    }
    return float4(c, 1.0);
}
