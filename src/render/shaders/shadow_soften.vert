#version 450
layout(location = 0) in vec2 in_corner; // −1..1 across the picture
layout(location = 0) out vec2 out_uv;
void main()
{
    out_uv = 0.5 + 0.5 * in_corner;
    gl_Position = vec4(in_corner.x, -in_corner.y, 0.0, 1.0);
}
