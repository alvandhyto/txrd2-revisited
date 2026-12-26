#version 450
// A course's surfaces as the GS makes them: texture x colour (128 = 1), the alpha test, fog, then the blend. The result is
// premultiplied; added and subtracted light has alpha 0.
// Built twice: with CUT_OUT for what the alpha test may leave out. A phone's graphics chip only skips what is hidden behind
// other things if their shader can't leave out pixels.
layout(location = 0) in vec2 in_uv;
layout(location = 1) in vec4 in_colour;
layout(location = 2) in float in_fog;
layout(location = 3) in vec2 in_beam;

layout(set = 2, binding = 0) uniform sampler2D image;
layout(set = 2, binding = 1) uniform sampler2D beam; // of the headlights: full alpha doubles the light

layout(set = 3, binding = 0) uniform Look {
    vec4 fog;  // its colour
    vec4 mode; // y: 0 opaque, 1 mixed by alpha, 2 added or subtracted; z = 1: lit by headlights
} look;

layout(location = 0) out vec4 frag;

void main()
{
    vec4 c = texture(image, in_uv) * in_colour * (255.0 / 128.0);
#ifdef CUT_OUT
    if (c.a <= 0.5) discard;
#endif
    c.rgb = mix(look.fog.rgb, min(c.rgb, vec3(1.0)), clamp(in_fog, 0.0, 1.0));
    if (look.mode.z > 0.5 && in_beam.y > 0.0 && in_beam.y < 1.0)
        c.rgb = min(c.rgb * (1.0 + texture(beam, in_beam).a * (255.0 / 256.0)), vec3(1.0));
    if (look.mode.y < 0.5) frag = vec4(c.rgb, 1.0);
    else if (look.mode.y < 1.5) frag = vec4(c.rgb * c.a, c.a);
    else frag = vec4(c.rgb * c.a, 0.0);
}
