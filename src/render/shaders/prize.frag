#version 450
// A prize's surfaces: picture x colour, the alpha test, then the blend. The result is premultiplied; a reflection is added light
// and has alpha 0.
layout(location = 0) in vec2 in_uv;
layout(location = 1) in vec4 in_colour;

layout(set = 2, binding = 0) uniform sampler2D image; // the console's own alpha: 128 = full

layout(set = 3, binding = 0) uniform Look {
    vec4 mode; // x: 0 opaque, 1 mixed by alpha, 2 added; y: only what has more alpha than this is drawn; z = 1: there is a picture
} look;

layout(location = 0) out vec4 frag;

void main()
{
    vec4 c = in_colour;
    if (look.mode.z > 0.5) {
        const vec4 texel = texture(image, in_uv);
        c *= vec4(texel.rgb, texel.a * (255.0 / 128.0));
    }
    if (c.a <= look.mode.y) discard;
    c = vec4(min(c.rgb, vec3(1.0)), min(c.a, 1.0));
    if (look.mode.x < 0.5) frag = vec4(c.rgb, 1.0);
    else if (look.mode.x < 1.5) frag = vec4(c.rgb * c.a, c.a);
    else frag = vec4(c.rgb * c.a, 0.0);
}
