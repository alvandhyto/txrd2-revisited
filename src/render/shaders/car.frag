#version 450
// Dealer car, GPU path: the per-pixel shading of soft_raster.cpp's raster_pass(), rule for rule (comments there
// carry the sources: GS dump measurements [C] and placeholders). Output is premultiplied RGBA.
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec3 in_diffuse; // per vertex: the mufflers carry their own colours
layout(location = 4) flat in vec4 in_params; // gloss, env, tint, flags
layout(location = 5) in float in_tint;        // tint, interpolated (per-vertex shadow alpha)
layout(location = 6) flat in vec3 in_face;    // the triangle's normal by its winding

layout(set = 2, binding = 0) uniform sampler2D image;       // the triangle's texture (white 1×1 if none)
layout(set = 2, binding = 1) uniform sampler2D environment; // the dealer's environment picture

layout(set = 3, binding = 0) uniform Shade {
    vec4 eye;      // xyz, w = floor y
    vec4 light1;   // xyz: towards the lights
    vec4 light2;
    vec4 light3;
    vec4 right;    // camera axes for the environment lookup (screen x right, y down, z forward)
    vec4 down;
    vec4 fwd;      // w = 1 when the environment picture is present
    vec4 mode;     // y = image present, z = image alpha test, w = strength of added light and of shadows
    vec4 ambient;  // rgb
    vec4 colour1;  // rgb: of the lights
    vec4 colour2;
    vec4 colour3;
    vec4 reflection; // on the road: how much of the picture, strength of the lights' highlights, their power
} u;

layout(location = 0) out vec4 frag;

const int kUnlit = 1, kAdditive = 2, kClear = 4, kGlass = 8, kCull = 16, kOver = 32;

// The lights' highlight at a place of the environment picture (docs/specs/race_camera.md §6). The game draws it as a dome
// seen from the front, which isn't quite round.
vec3 highlight(vec2 at) // from the picture's middle, 1 = its edge; y down
{
    const vec3 n = normalize(vec3(at, 1.0914 - 1.0794 * length(at))); // z towards the viewer
    const vec3 r = vec3(2.0 * n.z * n.xy, 2.0 * n.z * n.z - 1.0);
    const vec3 dirs[3] = vec3[3](u.light1.xyz, u.light2.xyz, u.light3.xyz);
    const vec3 colours[3] = vec3[3](u.colour1.rgb, u.colour2.rgb, u.colour3.rgb);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 3; ++i) {
        const vec3 l = vec3(dot(dirs[i], u.right.xyz), dot(dirs[i], u.down.xyz), -dot(dirs[i], u.fwd.xyz));
        if (dot(n, l) > 0.0) sum += colours[i] * pow(max(0.0, dot(r, l)), u.reflection.z);
    }
    return min(vec3(1.0), sum * u.reflection.y);
}

void main()
{
    const float gloss = in_params.x, env_share = in_params.y, tint = in_tint;
    const int flags = int(in_params.w + 0.5);
    const bool unlit = (flags & kUnlit) != 0, additive = (flags & kAdditive) != 0;
    const bool clear_glass = (flags & kClear) != 0, glass = (flags & kGlass) != 0;
    const bool has_image = u.mode.y > 0.5, alpha_test = u.mode.z > 0.5;
    const bool has_env = u.fwd.w > 0.5;

    vec4 base = vec4(1.0);
    float texel_alpha = 1.0;
    if (has_image) {
        base = texture(image, in_uv);
        texel_alpha = base.a;
        if (alpha_test && base.a <= 128.0 / 255.0) discard; // [C: GS TEST, alpha > 0x40]
        if (!alpha_test) base.a = 1.0;
    } else if (!unlit) {
        base.rgb = vec3(128.0 / 255.0); // untextured: the vertex colour as is, 1.0 = 128 [C]
    }
    const float nl = length(in_normal);
    const vec3 n = nl > 1e-6 ? in_normal / nl : vec3(0.0);
    const vec3 view = normalize(u.eye.xyz - in_pos);
    // the game culls faces turned away: by the triangle's winding (soft_raster.cpp prepare_pass)
    if ((flags & kCull) != 0 && dot(in_face, u.eye.xyz - in_pos) < 0.0) discard;
    const vec3 l1 = u.light1.xyz, l2 = u.light2.xyz;
    const vec3 lit = u.ambient.rgb + max(0.0, dot(n, l1)) * u.colour1.rgb + max(0.0, dot(n, l2)) * u.colour2.rgb +
                     max(0.0, dot(n, u.light3.xyz)) * u.colour3.rgb;
    const vec3 h = normalize(l1 + view);
    const float spec = pow(max(0.0, dot(n, h)), 64.0);
    const float vn = dot(view, n);
    const vec3 r = 2.0 * vn * n - view;
    const float sky = r.y > 0.0 ? 0.55 + 0.4 * r.y : 0.12 + 0.1 * (1.0 + r.y);
    const float f1 = 1.0 - max(0.0, vn), f2 = f1 * f1;
    const float fresnel = 0.06 + 0.94 * f2 * f2 * f1;

    // environment pass [C]: picture at 0.5 + 0.497 × the camera-space normal, ×(128 + 255 (1 + nz)²)/128
    vec3 envc = vec3(0.0);
    if (has_env && env_share != 0.0) {
        const float nx = dot(n, u.right.xyz), ny = dot(n, u.down.xyz), nz = dot(n, u.fwd.xyz);
        const vec2 at = clamp(vec2(0.5) + 0.497 * vec2(nx, ny), 0.002, 0.998);
        const float k = min(255.0, 128.0 + 255.0 * (1.0 + nz) * (1.0 + nz)) / 128.0;
        const float strength = env_share < 0.0 ? texel_alpha : env_share;
        vec3 around = texture(environment, at).rgb * u.reflection.x;
        if (u.reflection.y > 0.0) around = min(vec3(1.0), around + highlight(2.0 * at - 1.0));
        envc = min(vec3(1.0), around * k) * strength;
    }

    vec4 o;
    if (clear_glass && has_env) {
        o = vec4(envc, tint * u.mode.w); // blended: env + what's behind × (1 − tint)
    } else if (clear_glass) {
        const float rr = nl <= 1e-6 ? 0.06 : min(1.0, 0.25 * spec + (0.02 + 0.5 * fresnel) * sky);
        o = vec4(vec3(rr), 0.7);
    } else if (additive) {
        o = vec4(base.rgb * base.a * u.mode.w, 0.0); // added light: alpha 0 keeps what's behind
    } else if ((flags & kOver) != 0) {
        o = min(vec4(1.0), vec4(base.rgb, texel_alpha) * u.mode.w); // its colours are already times its alpha
    } else if (glass) {
        o = vec4(vec3(0.7 * 0.01), 0.7);
    } else {
        vec3 col = unlit ? base.rgb * in_diffuse : base.rgb * min(vec3(2.0), in_diffuse * lit);
        if (has_env && env_share != 0.0) {
            col = min(vec3(1.0), min(col, vec3(1.0)) + envc);
        } else {
            col += gloss * (0.25 * spec + (0.06 + 0.35 * fresnel) * sky);
        }
        o = vec4(min(col, vec3(1.0)), 1.0);
    }
    frag = o;
}
