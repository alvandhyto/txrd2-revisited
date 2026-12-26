#version 450
// Over the whole picture, as far away as can be: only the depth is written, so that what follows is drawn over all there is.
void main() { gl_Position = vec4(gl_VertexIndex == 1 ? 3.0 : -1.0, gl_VertexIndex == 2 ? 3.0 : -1.0, 1.0, 1.0); }
