#version 450
// Two shadows in one picture, the larger value kept: red and green for the sun's, blue and alpha for the one from straight above. The
// first of each pair says that something is there, the second how low it is.
layout(location = 0) in float in_height;
layout(set = 3, binding = 0) uniform Which {
    vec4 sun; // x = 1: the sun's
} w;
layout(location = 0) out vec4 frag;
void main()
{
    const vec2 there = vec2(1.0, 1.0 - clamp(in_height, 0.0, 1.0));
    frag = w.sun.x > 0.5 ? vec4(there, 0.0, 0.0) : vec4(0.0, 0.0, there);
}
