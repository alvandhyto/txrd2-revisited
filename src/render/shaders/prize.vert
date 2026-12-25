#version 450
// A prize (docs/formats/prize_model.md §3), lit corner by corner as the console's vector unit does it.
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;

layout(set = 1, binding = 0) uniform View {
    vec4 eye;       // xyz
    vec4 axis_x;    // camera right, w = focal length / half width
    vec4 axis_y;    // camera up, w = focal length / half height
    vec4 axis_z;    // forward
    vec4 turn;      // cos and sin of the prize's turn, near, far
    vec4 light[3];  // towards the lights
    vec4 colour[3]; // of the lights
    vec4 ambient;
    vec4 row0;      // the surface's colour in the ambient light
    vec4 row1;      // in the lights, and its opacity
    vec4 mode;      // x: 0 lit, 1 wrapped in its picture, 2 the reflection; y = its strength; z = 1: there is a picture
} view;

layout(location = 0) out vec2 out_uv;
layout(location = 1) out vec4 out_colour;

vec3 turned(vec3 v)
{
    const float c = view.turn.x, s = view.turn.y;
    return vec3(v.x * c + v.z * s, v.y, v.z * c - v.x * s);
}

void main()
{
    const vec3 d = turned(in_pos) - view.eye.xyz;
    const vec3 n = turned(in_normal);
    const float z = dot(d, view.axis_z.xyz), near = view.turn.z, far = view.turn.w;
    gl_Position = vec4(dot(d, view.axis_x.xyz) * view.axis_x.w, dot(d, view.axis_y.xyz) * view.axis_y.w, (z - near) * far / (far - near), z);

    vec3 c = view.row1.rgb;
    out_uv = in_uv;
    out_colour.a = min(view.row1.a, 1.0);
    if (view.mode.x > 0.5) out_uv = vec2(0.5) + 0.497 * vec2(dot(n, view.axis_x.xyz), -dot(n, view.axis_y.xyz));
    if (view.mode.x < 0.5) {
        vec3 light = view.ambient.rgb * view.row0.rgb;
        for (int i = 0; i < 3; ++i) light += max(0.0, dot(n, view.light[i].xyz)) * view.colour[i].rgb;
        c *= light;
    } else if (view.mode.x > 1.5) {
        const float away = 1.0 + dot(n, view.axis_z.xyz);
        c = vec3(1.0 + 2.0 * away * away);
        out_colour.a = view.mode.y;
    }
    out_colour.rgb = min(c, vec3(view.mode.z > 0.5 ? 255.0 / 128.0 : 1.0));
}
