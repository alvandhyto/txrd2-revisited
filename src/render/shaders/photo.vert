#version 450
// Over the whole picture, for the steps of a photo (render/gpu_photo.hpp).
layout(location = 0) out vec2 out_uv;
void main()
{
    const vec2 p = vec2(gl_VertexIndex == 1 ? 3.0 : -1.0, gl_VertexIndex == 2 ? 3.0 : -1.0);
    out_uv = vec2(0.5 + 0.5 * p.x, 0.5 - 0.5 * p.y);
    gl_Position = vec4(p, 0.0, 1.0);
}
