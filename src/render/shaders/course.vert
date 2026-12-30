#version 450
// A course's scenery and its sprites (docs/formats/course.md §6.2, §9; render/course_scene.hpp CourseVertex).
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_colour;
layout(location = 3) in vec3 in_a; // scenery: to the triangle's other corners; sprites: the corner's place, then 1 for a glow
layout(location = 4) in vec3 in_b;

layout(set = 1, binding = 0) uniform View {
    vec4 eye;     // xyz; w = 1: the vertices are placed from the camera (the sky)
    vec4 axis_x;  // camera right, w = focal length / half width
    vec4 axis_y;  // camera up, w = focal length / half height
    vec4 axis_z;  // forward, w = 1: triangles with a corner beyond the fog's end are left out
    vec4 range;   // near, far, fog start, fog end
    vec4 sprites; // cos and sin of the camera's heading; z = 1 for sprites; w = the camera's tilt, against which they stand upright
    vec4 beam_s;  // the headlights' picture lies flat over the road: s = dot(place, xyz) + w, t likewise
    vec4 beam_t;
} view;

layout(location = 0) out vec2 out_uv;
layout(location = 1) out vec4 out_colour;
layout(location = 3) out vec2 out_beam;
layout(location = 2) out float out_fog; // the share of the own colour, not held to 0-1 yet

vec3 seen(vec3 d) { return vec3(dot(d, view.axis_x.xyz), dot(d, view.axis_y.xyz), dot(d, view.axis_z.xyz)); }

void main()
{
    const float near = view.range.x, far = view.range.y, fog_start = view.range.z, fog_end = view.range.w;
    const vec3 d = view.eye.w > 0.5 ? in_pos : in_pos - view.eye.xyz;
    vec3 p = seen(d);
    out_uv = in_uv;
    out_beam = vec2(dot(in_pos, view.beam_s.xyz) + view.beam_s.w, dot(in_pos, view.beam_t.xyz) + view.beam_t.w);
    out_colour = in_colour;
    if (view.sprites.z > 0.5) {
        vec2 corner = in_a.xy;
        if (in_b.x > 0.5) { // a glow: 1 m nearer, turned by the heading
            p -= normalize(p);
            corner = vec2(corner.x * view.sprites.x - corner.y * view.sprites.y, corner.x * view.sprites.y + corner.y * view.sprites.x);
        }
        // the console's eight bits: beyond the end the value starts again from the top
        const float k = floor((fog_end - p.z) * 255.0 / (fog_end - fog_start));
        out_fog = (k > 255.0 ? 255.0 : mod(k, 256.0)) / 255.0;
        const float ct = cos(view.sprites.w), st = sin(view.sprites.w);
        p.xy += vec2(corner.x * ct + corner.y * st, corner.y * ct - corner.x * st);
    } else {
        out_fog = (fog_end - p.z) / (fog_end - fog_start);
        const float deepest = max(p.z, max(p.z + dot(in_a, view.axis_z.xyz), p.z + dot(in_b, view.axis_z.xyz)));
        if (view.axis_z.w > 0.5 && deepest > fog_end) {
            gl_Position = vec4(0.0, 0.0, 2.0, 1.0); // all three corners land here
            return;
        }
    }
    gl_Position = vec4(p.x * view.axis_x.w, p.y * view.axis_y.w, (p.z - near) * far / (far - near), p.z);
}
