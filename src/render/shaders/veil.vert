#version 450
// The veil over the floor image (dev/RENDER3D.md "Floor image"): a band across the whole screen.
layout(location = 0) in vec2 in_corner; // −1..1 across the band
layout(set = 1, binding = 0) uniform Band {
    vec4 rows; // the band's top and bottom, as shares of the screen's height
} b;
layout(location = 0) out vec2 out_uv;
void main()
{
    out_uv = 0.5 + 0.5 * in_corner;
    gl_Position = vec4(in_corner.x, 1.0 - 2.0 * mix(b.rows.x, b.rows.y, out_uv.y), 0.0, 1.0);
}
