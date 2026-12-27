#version 450

layout(set = 1, binding = 0) uniform Place {
    vec4 corners[4]; // x and y, -1 to 1 with Y up, and how far it is
    vec4 uv;         // left, top, right, bottom in the picture
    vec4 cell;       // and in tiles of the layer
};

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec2 outCell;

void main() {
    vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    vec3 at = corners[gl_VertexIndex].xyz;
    gl_Position = vec4(at.xy * at.z, 0.0, at.z);
    outUv = mix(uv.xy, uv.zw, corner);
    outCell = mix(cell.xy, cell.zw, corner);
}
