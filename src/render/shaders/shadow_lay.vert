#version 450
// The softened shadow on the road, through a CourseCamera.
layout(location = 0) in vec2 in_corner; // −1..1 across the picture
layout(set = 1, binding = 0) uniform Lay {
    vec4 eye;
    vec4 axis_x; // camera right, w = focal length
    vec4 axis_y; // up, the same
    vec4 axis_z; // forward
    vec4 range;  // near, far
    vec4 corner; // of the picture in the world
    vec4 across; // from there to its other sides
    vec4 down;
} l;
layout(location = 0) out vec2 out_uv;
void main()
{
    out_uv = 0.5 + 0.5 * in_corner;
    const vec3 d = l.corner.xyz + out_uv.x * l.across.xyz + out_uv.y * l.down.xyz - l.eye.xyz;
    const float vz = dot(d, l.axis_z.xyz), near = l.range.x, far = l.range.y;
    gl_Position = vec4(dot(d, l.axis_x.xyz) * l.axis_x.w, dot(d, l.axis_y.xyz) * l.axis_y.w, (vz - near) * far / (far - near), vz);
}
