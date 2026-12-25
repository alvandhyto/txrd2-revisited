#version 450
// The sun and its light in the lens (docs/formats/course.md §9.8): one picture on the screen, as two triangles.
layout(set = 0, binding = 0) uniform sampler2D sight; // 16 × 16 pixels around the sun: 1 where nothing hides it

layout(set = 1, binding = 0) uniform Sprite {
    vec4 place;  // of its pivot on the picture, pixels of 640 × 448; the pivot in the sprite, 0-1
    vec4 across; // its width and its height as they lie on the picture, pixels
    vec4 light;  // its colour and strength, 1 = full
    vec4 window; // which pixels of `sight` lie on the picture: from, and to but not with
    vec4 share;  // 1: its size, and its strength, go with the visible share of the sun
} s;

layout(location = 0) out vec2 out_uv;
layout(location = 1) out vec4 out_light;

float visible_share()
{
    float sum = 0.0;
    for (int y = int(s.window.y); y < int(s.window.w); ++y)
        for (int x = int(s.window.x); x < int(s.window.z); ++x) sum += texelFetch(sight, ivec2(x, y), 0).r;
    return sum / 256.0;
}

void main()
{
    const float visible = s.share.x + s.share.y > 0.0 ? visible_share() : 1.0;
    const vec2 corners[6] = vec2[6](vec2(0, 0), vec2(1, 0), vec2(0, 1), vec2(0, 1), vec2(1, 0), vec2(1, 1));
    out_uv = corners[gl_VertexIndex];
    out_light = vec4(s.light.rgb, s.light.a * (s.share.y > 0.5 ? visible : 1.0));
    const vec2 at = (out_uv - s.place.zw) * (s.share.x > 0.5 ? visible : 1.0);
    const vec2 p = s.place.xy + at.x * s.across.xy + at.y * s.across.zw;
    gl_Position = vec4(p.x / 320.0 - 1.0, 1.0 - p.y / 224.0, 1.0, 1.0); // as far away as can be
}
