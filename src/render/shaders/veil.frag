#version 450
// The veil's picture, premultiplied: white, more solid toward the bottom (soft_raster.cpp showroom_band()).
layout(location = 0) in vec2 in_uv;
layout(set = 2, binding = 0) uniform sampler2D image;
layout(location = 0) out vec4 frag;
void main()
{
    const vec4 t = texture(image, in_uv);
    frag = vec4(t.rgb * t.a, t.a);
}
