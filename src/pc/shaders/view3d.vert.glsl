#version 450

layout(location = 0) in vec3 pos;     // PS1 pixels from what the camera looks at
layout(location = 1) in ivec2 uv;     // texels
layout(location = 2) in vec4 color;   // alpha under 0.75: semi transparent
layout(location = 3) in uvec2 texture_; // tpage (bit 15: none) and clut
layout(location = 4) in uvec4 window; // texel = (uv & xy) | zw
layout(location = 5) in uvec4 bounds; // first and last texel of the picture
layout(location = 6) in vec4 normal;  // w: how much the lamp does to it

layout(set = 1, binding = 0) uniform Camera { mat4 camera; };

layout(location = 0) out vec3 outPos;
layout(location = 1) out vec2 outUv;
layout(location = 2) out vec4 outColor;
layout(location = 3) flat out uvec2 outTexture;
layout(location = 4) flat out uvec4 outWindow;
layout(location = 5) flat out uvec4 outBounds;
layout(location = 6) flat out vec4 outNormal;

void main() {
    gl_Position = camera * vec4(pos, 1.0);
    outPos = pos;
    outUv = vec2(uv);
    outColor = color;
    outTexture = texture_;
    outWindow = window;
    outBounds = bounds;
    outNormal = normal;
}
