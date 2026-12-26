#version 450
// Softens what shadow_cast drew, the more the higher the thing is that throws it: sharp at the tyres, soft at the roof.
layout(location = 0) in vec2 in_uv;
layout(set = 2, binding = 0) uniform sampler2D shape; // with smaller copies
layout(set = 3, binding = 0) uniform Soften {
    vec4 size;  // of the picture: metres across and down, pixels to a metre, how many places are looked at
    vec4 sun;   // strength, softness at the road in metres, more of it for each metre of height, the most
    vec4 above; // the same
    vec4 most;  // x = the height that counts as 1, in metres
} s;
layout(location = 0) out vec4 frag;

// The mean over a round of that radius: how much is there, and how low.
vec2 mean(float radius, int places, bool sun)
{
    const float lod = max(0.0, log2(2.0 * radius * s.size.z / sqrt(float(places))));
    vec2 sum = vec2(0.0);
    float weights = 0.0;
    for (int i = 0; i < places; ++i) {
        const float share = (float(i) + 0.5) / float(places), turn = 2.39996323 * float(i);
        const float weight = 1.0 - 0.75 * share;
        const vec2 at = in_uv + radius * sqrt(share) * vec2(cos(turn), sin(turn)) / s.size.xy;
        const vec4 t = textureLod(shape, at, lod);
        sum += weight * (sun ? t.rg : t.ba);
        weights += weight;
    }
    return sum / weights;
}

float shade(vec4 look, bool sun)
{
    if (look.x <= 0.0) return 0.0;
    const int places = int(s.size.w + 0.5);
    // Most of the picture has nothing near it. One look at a copy so small that its pixels are wider than the round tells.
    const vec4 about = textureLod(shape, in_uv, ceil(log2(4.0 * look.w * s.size.z)));
    if ((sun ? about.r : about.b) <= 0.0) return 0.0;
    const vec2 near = mean(look.w, places / 2, sun);
    if (near.x < 0.002) return 0.0;
    const float height = (1.0 - near.y / near.x) * s.most.x;
    const float there = mean(min(look.y + look.z * height, look.w), places, sun).x;
    return look.x * (sun ? there : min(1.0, 1.6 * there)); // the original's from above is a little wider than the car, too
}

void main() { frag = vec4(0.0, 0.0, 0.0, 1.0 - (1.0 - shade(s.sun, true)) * (1.0 - shade(s.above, false))); }
