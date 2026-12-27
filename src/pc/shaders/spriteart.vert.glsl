#version 450

layout(set = 1, binding = 0) uniform Quad {
    vec4 positionUv[4];
    vec4 tint[4];
};

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outTint;

void main() {
    vec4 corner = positionUv[gl_VertexIndex];
    gl_Position = vec4(corner.xy, 0.0, 1.0);
    outUv = corner.zw;
    outTint = tint[gl_VertexIndex];
}
