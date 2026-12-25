#version 450
// Added light: the picture × its colour, by their alphas; premultiplied, with alpha 0 (docs/formats/course.md §9.8).
layout(location = 0) in vec2 in_uv;
layout(location = 1) in vec4 in_light;

layout(set = 2, binding = 0) uniform sampler2D image;

layout(location = 0) out vec4 frag;

void main()
{
    const vec4 c = texture(image, in_uv) * in_light;
    frag = vec4(min(c.rgb, vec3(1.0)) * c.a, 0.0);
}
