#version 450
// The soft floor shadow under the dealer car (placeholder, soft_raster.cpp showroom_band()): a quad on the floor,
// in the car's turned frame; the fragment shader shapes the ellipse.
layout(location = 0) in vec2 in_corner; // −1..1 across the shadow's half-extents
layout(set = 1, binding = 0) uniform Camera {
    vec4 eye; vec4 axis_x; vec4 axis_y; vec4 axis_z; vec4 turn;
    vec4 half_extent; // x = along the car, y = across
} cam;
layout(location = 0) out vec2 out_local;
void main()
{
    const float cs = cam.turn.x, sn = cam.turn.y;
    const vec2 l = in_corner * cam.half_extent.xy;
    const vec3 p = vec3(l.x * cs - l.y * sn, cam.eye.w, l.x * sn + l.y * cs);
    const vec3 d = p - cam.eye.xyz;
    const float vz = dot(d, cam.axis_z.xyz);
    const float near = cam.turn.z, far = cam.turn.w;
    gl_Position = vec4(dot(d, cam.axis_x.xyz) * cam.axis_x.w, dot(d, cam.axis_y.xyz) * cam.axis_y.w,
                       (vz - near) * far / (far - near), vz);
    out_local = in_corner;
}
