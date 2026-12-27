#version 450

struct Quad {
    vec4 positionUv[4];
    vec4 tint[4];
};
layout(set = 1, binding = 0) uniform Quads {
    Quad quads[32]; // SPRITE_DRAW_QUADS, all with the same picture
};

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outTint;

void main() {
    vec4 corner = quads[gl_InstanceIndex].positionUv[gl_VertexIndex];
    gl_Position = vec4(corner.xy, 0.0, 1.0);
    outUv = corner.zw;
    outTint = quads[gl_InstanceIndex].tint[gl_VertexIndex];
}
