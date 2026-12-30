#version 450
// The mean of a photo's views as a picture: exposure, vignette and filter.
layout(location = 0) in vec2 in_uv;
layout(set = 2, binding = 0) uniform sampler2D light; // added up; alpha counts the views
layout(set = 3, binding = 0) uniform Look {
    vec4 colours; // of the filter, w = how much colour there is
    vec4 mode;    // the light's gain, contrast, vignette 0-1, the picture's width by its height
} look;
layout(location = 0) out vec4 frag;

const float kBeyond = 0.15;

void main()
{
    const vec4 sum = texture(light, in_uv);
    vec3 l = sum.rgb / max(sum.a, 1.0) * look.mode.x;
    // Darker towards the corners, as a lens is; 1 in the corner itself, whatever the shape
    const vec2 off = (in_uv * 2.0 - 1.0) * vec2(look.mode.w, 1.0) / length(vec2(look.mode.w, 1.0));
    const float edge = smoothstep(0.25, 1.05, length(off));
    l *= 1.0 - 0.9 * look.mode.z * edge;
    vec3 c = pow(l * (1.0 + kBeyond) / (1.0 + l), vec3(1.0 / 2.2));
    c = mix(vec3(dot(c, vec3(0.299, 0.587, 0.114))), c, look.colours.w);
    c = (c * look.colours.rgb - 0.5) * look.mode.y + 0.5;
    // A little noise in place of steps in a smooth sky
    const float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
    frag = vec4(clamp(c + noise / 255.0, 0.0, 1.0), 1.0);
}
