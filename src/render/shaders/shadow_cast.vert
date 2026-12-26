#version 450
// A car's own shape as its shadow is cast (dev/RENDER3D.md "The shadow of the car's own shape"): every corner goes along the light onto
// the road, into a picture of that piece of the road.
layout(location = 0) in vec3 in_pos;
layout(set = 1, binding = 0) uniform Cast {
    vec4 across; // the place in the picture, 0..1: of each corner (xyz, 1)
    vec4 down;
    vec4 height; // over the road, 1 = the most that counts
} c;
layout(location = 0) out float out_height;
void main()
{
    const vec4 p = vec4(in_pos, 1.0);
    gl_Position = vec4(2.0 * dot(c.across, p) - 1.0, 1.0 - 2.0 * dot(c.down, p), 0.5, 1.0);
    out_height = dot(c.height, p);
}
