#version 450

layout(location = 0) in vec2 uv;
layout(location = 1) in vec2 cell;

layout(set = 2, binding = 0) uniform sampler2D picture; // alpha multiplied
layout(set = 2, binding = 1) uniform sampler2D light;   // a pixel per tile

layout(set = 3, binding = 0) uniform Tone {
    vec4 tone;     // multiplies everything
    vec4 options;  // x: 1 to take the light of every tile, 0 for none
                   // y: 1 to get close to white, but never there
};

layout(location = 0) out vec4 result;

void main() {
    ivec2 size = textureSize(light, 0);
    vec2 at = cell - vec2(size) * floor(cell / vec2(size)); // may repeat
    ivec2 tile = min(ivec2(at), size - 1);
    if (texelFetch(light, tile, 0).a < 0.5) {
        discard; // the game has changed this tile: it draws it by itself
    }
    vec4 c = texture(picture, uv);
    if (options.y > 0.5) {
        c.rgb = c.a * (1.0 - pow(max(1.0 - c.rgb / max(c.a, 0.001), 0.0),
                                 tone.rgb));
    } else {
        c.rgb *= tone.rgb;
    }
    if (options.x > 0.5) {
        c.rgb *= texture(light, at / vec2(size)).rgb;
    }
    result = vec4(min(c.rgb, vec3(c.a)), c.a) * tone.a;
}
