#version 450
// One view of a photo as light, to be added to the others. A picture's white stands for much more light than its greys, so that lamps
// out of focus become bright rounds instead of grey ones. photo_finish.frag has the way back.
layout(location = 0) in vec2 in_uv;
layout(set = 2, binding = 0) uniform sampler2D view;
layout(location = 0) out vec4 frag;

const float kBeyond = 0.15;

void main()
{
    const vec3 c = pow(clamp(texture(view, in_uv).rgb, 0.0, 1.0), vec3(2.2));
    frag = vec4(c / (1.0 + kBeyond - c), 1.0);
}
