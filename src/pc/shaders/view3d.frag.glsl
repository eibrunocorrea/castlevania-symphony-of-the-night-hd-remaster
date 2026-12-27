#version 450

layout(location = 0) in vec3 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 color;
layout(location = 3) flat in uvec2 tex;
layout(location = 4) flat in uvec4 window;
layout(location = 5) flat in uvec4 bounds;
layout(location = 6) flat in vec4 normal;

layout(set = 2, binding = 0) uniform sampler2D vram;
layout(set = 3, binding = 0) uniform Light {
    vec4 lampPos;   // w: how far it gets
    vec4 lampColor;
};

layout(location = 0) out vec4 result;

uint toU16(vec4 c) {
    uvec4 i = uvec4(c * vec4(31.0, 31.0, 31.0, 1.0) + 0.5);
    return i.r | (i.g << 5u) | (i.b << 10u) | (i.a << 15u);
}

vec4 texel() {
    uvec2 at = uvec2(clamp(floor(uv), vec2(bounds.xy), vec2(bounds.zw)));
    at = (at & window.xy) | window.zw;
    ivec2 page = ivec2(int(tex.x & 15u) * 64, int((tex.x >> 4u) & 1u) * 256);
    uint depth = (tex.x >> 7u) & 3u;
    if (depth >= 2u) {
        return texelFetch(vram, page + ivec2(at), 0);
    }
    // 4 or 2 indices in every word, with 4 or 8 bits each
    uint shift = 2u - depth, bits = 4u << depth;
    uint word =
        toU16(texelFetch(vram, page + ivec2(int(at.x >> shift), int(at.y)), 0));
    uint nth = at.x & ((1u << shift) - 1u);
    uint index = (word >> (nth * bits)) & ((1u << bits) - 1u);
    ivec2 clut = ivec2(int(tex.y & 63u) * 16, int(tex.y >> 6u));
    return texelFetch(vram, clut + ivec2(int(index), 0), 0);
}

void main() {
    vec4 t = vec4(1.0);
    vec3 c = floor(color.rgb * 255.0 + 0.5);
    if ((tex.x & 0x8000u) == 0u) {
        t = texel();
        if (t == vec4(0.0)) {
            discard;
        }
        c = min(floor(t.rgb * 31.0 + 0.5) * c / 16.0, vec3(255.0));
    }
    if (normal.w > 0.0) {
        vec3 l = lampPos.xyz - pos;
        float far = length(l);
        float near = max(1.0 - far / lampPos.w, 0.0);
        float facing = max(dot(normal.xyz, l / far), 0.0);
        c = c / 255.0 * (1.0 + lampColor.rgb * near * near * facing * normal.w);
    } else {
        c = floor(c / 8.0) / 31.0; // what the PS1 shows
    }
    if (color.a < 0.75 && t.a > 0.5) {
        uint mode = (tex.x >> 5u) & 3u;
        result = mode == 0u   ? vec4(c * 0.5, 0.5)
                 : mode == 3u ? vec4(c * 0.25, 0.0)
                              : vec4(c, 0.0);
    } else {
        result = vec4(c, 1.0);
    }
}
