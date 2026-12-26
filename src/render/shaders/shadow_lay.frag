#version 450
layout(location = 0) in vec2 in_uv;
layout(set = 2, binding = 0) uniform sampler2D shadow;
layout(location = 0) out vec4 frag;
void main() { frag = vec4(0.0, 0.0, 0.0, texture(shadow, in_uv).a); }
