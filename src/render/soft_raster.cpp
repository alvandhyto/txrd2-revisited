#include "render/soft_raster.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <thread>

namespace txrd2r {

void RasterTarget::resize(u32 w, u32 h, u32 ss)
{
    width = w;
    height = h;
    samples = std::max(1u, ss);
    rgba.assign(static_cast<std::size_t>(w) * h * 4, 0);
    const std::size_t n = static_cast<std::size_t>(w) * samples * h * samples;
    work.assign(n * 4, 0.0f);
    depth.assign(n, 0.0f);
    drawn = previous = Rect{};
}

void RasterTarget::Rect::add(const Rect& o)
{
    if (o.empty()) return;
    if (empty()) {
        *this = o;
        return;
    }
    x0 = std::min(x0, o.x0);
    y0 = std::min(y0, o.y0);
    x1 = std::max(x1, o.x1);
    y1 = std::max(y1, o.y1);
}

void RasterTarget::clear()
{
    // only what was drawn since the last clear is dirty (depth stores 1/z: 0 = infinitely far)
    const std::size_t ww = static_cast<std::size_t>(width) * samples;
    for (int y = drawn.y0; y < drawn.y1; ++y) {
        const std::size_t row = static_cast<std::size_t>(y) * ww;
        std::fill(work.begin() + static_cast<std::ptrdiff_t>((row + static_cast<std::size_t>(drawn.x0)) * 4),
                  work.begin() + static_cast<std::ptrdiff_t>((row + static_cast<std::size_t>(drawn.x1)) * 4), 0.0f);
        std::fill(depth.begin() + static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(drawn.x0)),
                  depth.begin() + static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(drawn.x1)), 0.0f);
    }
    previous = drawn;
    drawn = Rect{};
}

void RasterTarget::resolve()
{
    const u32 s = samples, ww = width * s;
    const float inv = 1.0f / static_cast<float>(s * s);
    // what changed: this frame's drawing plus last frame's (now cleared) area, in output pixels
    Rect r = drawn;
    r.add(previous);
    const u32 rx0 = static_cast<u32>(std::max(0, r.x0)) / s, ry0 = static_cast<u32>(std::max(0, r.y0)) / s;
    const u32 rx1 = std::min(width, (static_cast<u32>(std::max(0, r.x1)) + s - 1) / s);
    const u32 ry1 = std::min(height, (static_cast<u32>(std::max(0, r.y1)) + s - 1) / s);
    for (u32 y = ry0; y < ry1; ++y)
        for (u32 x = rx0; x < rx1; ++x) {
            float acc[4]{};
            for (u32 sy = 0; sy < s; ++sy)
                for (u32 sx = 0; sx < s; ++sx) {
                    const float* p = &work[((static_cast<std::size_t>(y) * s + sy) * ww + x * s + sx) * 4];
                    for (int c = 0; c < 4; ++c) acc[c] += p[c];
                }
            u8* o = &rgba[(static_cast<std::size_t>(y) * width + x) * 4];
            const float a = acc[3] * inv;
            for (int c = 0; c < 3; ++c) {
                // premultiplied: glass and lamps add their light even where nothing solid is behind them (the far
                // side's windows, seen through the windscreen), as the GS adds it to the backdrop; un-premultiplied,
                // a pixel with no coverage dropped it
                o[c] = static_cast<u8>(std::lround(255.0f * std::clamp(acc[c] * inv, 0.0f, 1.0f)));
            }
            o[3] = static_cast<u8>(std::lround(255.0f * std::clamp(a, 0.0f, 1.0f)));
        }
}

Camera3D camera_for(const CarScene& scene)
{
    Camera3D c;
    float centre[3];
    for (int j = 0; j < 3; ++j) centre[j] = 0.5f * (scene.bbox_min[j] + scene.bbox_max[j]);
    // Fit the sphere around the car (it turns) into the view, with a margin.
    float r2 = 0;
    for (int j = 0; j < 3; ++j) r2 += 0.25f * (scene.bbox_max[j] - scene.bbox_min[j]) * (scene.bbox_max[j] - scene.bbox_min[j]);
    const float radius = std::max(std::sqrt(r2), 0.5f);
    const float dir[3] = {0.55f, 0.33f, -0.77f}; // front-left, a little above (unit length within 1 %)
    c.fov_y_deg = 32.0f;
    const float dist = 1.05f * radius / std::sin(c.fov_y_deg * 0.5f * 3.14159265f / 180.0f);
    for (int j = 0; j < 3; ++j) {
        c.target[j] = centre[j];
        c.eye[j] = centre[j] + dir[j] * dist;
    }
    return c;
}

namespace {
struct V3 {
    float x, y, z;
};
V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 norm(V3 a)
{
    const float l = std::sqrt(dot(a, a));
    return l > 0 ? V3{a.x / l, a.y / l, a.z / l} : a;
}
// Colours are lit as the PS2 did, in display space (no gamma conversion).
float srgb_to_linear(u8 v) { return static_cast<float>(v) / 255.0f; }

// Bilinear texel fetch inside the image rectangle `rect` (wrapping within it), linear colour and alpha.
void sample(const SceneImage& img, const float rect[4], float u, float v, float out[4])
{
    const float fw = static_cast<float>(img.width) * rect[2], fh = static_cast<float>(img.height) * rect[3];
    const float x0f = static_cast<float>(img.width) * rect[0], y0f = static_cast<float>(img.height) * rect[1];
    const float px = (u - std::floor(u)) * fw - 0.5f, py = (v - std::floor(v)) * fh - 0.5f;
    const float fx = std::floor(px), fy = std::floor(py);
    const float ax = px - fx, ay = py - fy;
    const int iw = std::max(1, static_cast<int>(fw)), ih = std::max(1, static_cast<int>(fh));
    for (int c = 0; c < 4; ++c) out[c] = 0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            int tx = (static_cast<int>(fx) + i) % iw, ty = (static_cast<int>(fy) + j) % ih;
            if (tx < 0) tx += iw;
            if (ty < 0) ty += ih;
            const std::size_t at = (static_cast<std::size_t>(ty + static_cast<int>(y0f)) * img.width +
                                    static_cast<std::size_t>(tx + static_cast<int>(x0f))) * 4;
            const float w = (i ? ax : 1 - ax) * (j ? ay : 1 - ay);
            for (int c = 0; c < 3; ++c) out[c] += w * srgb_to_linear(img.rgba[at + static_cast<std::size_t>(c)]);
            out[3] += w * static_cast<float>(img.rgba[at + 3]) / 255.0f;
        }
}
} // namespace

namespace {
// One pass's triangles, turned, projected and put in drawing order once per frame (shared by all bands).
struct ProjTri {
    float sx[3], sy[3], iz[3], area;
    V3 wp[3], wn[3];
    u32 index;
    int pass;
};
constexpr int kStripe = 16; // rows (in samples) per band handed to a thread
struct Prepared {
    std::vector<ProjTri> tris;
    std::vector<std::vector<u32>> stripes; // per stripe of kStripe rows: the triangles touching it, in order
};

Prepared prepare_pass(const CarScene& scene, const Camera3D& cam, float yaw, const RasterTarget& tg, bool mirror,
                      float floor_y)
{
    Prepared out;
    const u32 W = tg.width * tg.samples, H = tg.height * tg.samples;
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    const V3 eye{cam.eye[0], cam.eye[1], cam.eye[2]};
    const V3 fz = norm(sub(V3{cam.target[0], cam.target[1], cam.target[2]}, eye));
    // [C: the GS dumps' camera, a proper rotation with screen x right, y down] right = fwd × up; up × fwd (as we had)
    // is the left, which drew every car mirrored (side lettering read backwards)
    const V3 fx = norm(cross(fz, V3{0, 1, 0}));
    const V3 fy = cross(fx, fz);
    const float focal = 0.5f * static_cast<float>(H) / std::tan(cam.fov_y_deg * 3.14159265f / 360.0f);
    const float hw = (0.5f + cam.centre_x) * static_cast<float>(W), hh = 0.5f * static_cast<float>(H);
    constexpr float kNear = 0.05f;
    // Solid triangles nearest first, so the depth test turns away hidden surfaces before they are shaded (the order
    // doesn't change the picture: solid surfaces don't blend). Lamps, then glass, keep the scene's order.
    std::vector<std::pair<float, u32>> order;
    order.reserve(scene.tris.size());
    for (u32 i = 0; i < scene.tris.size(); ++i) {
        const auto& t = scene.tris[i];
        if (mirror && t.no_mirror) continue; // the floor shadow isn't reflected
        const float mx = (t.pos[0][0] + t.pos[1][0] + t.pos[2][0]) / 3, mz = (t.pos[0][2] + t.pos[1][2] + t.pos[2][2]) / 3;
        const float my = (t.pos[0][1] + t.pos[1][1] + t.pos[2][1]) / 3;
        const V3 c{mx * cs - mz * sn, mirror ? 2 * floor_y - my : my, mx * sn + mz * cs};
        const int pass = t.glass ? 2 : t.additive ? 1 : 0;
        order.emplace_back(pass ? 1e9f * static_cast<float>(pass) + static_cast<float>(i) : dot(sub(c, eye), fz), i);
    }
    std::sort(order.begin(), order.end());
    out.tris.reserve(order.size());
    for (const auto& oi : order) {
        const auto& t = scene.tris[oi.second];
        ProjTri pt{};
        pt.index = oi.second;
        pt.pass = t.glass ? 2 : t.additive ? 1 : 0;
        bool behind = false;
        for (int i = 0; i < 3; ++i) {
            const float px = t.pos[i][0], pz = t.pos[i][2];
            const float py = mirror ? 2 * floor_y - t.pos[i][1] : t.pos[i][1];
            const float ny = mirror ? -t.normal[i][1] : t.normal[i][1];
            pt.wp[i] = V3{px * cs - pz * sn, py, px * sn + pz * cs};
            pt.wn[i] = V3{t.normal[i][0] * cs - t.normal[i][2] * sn, ny, t.normal[i][0] * sn + t.normal[i][2] * cs};
            const V3 d = sub(pt.wp[i], eye);
            const float vz = dot(d, fz);
            if (vz < kNear) behind = true;
            pt.iz[i] = 1.0f / vz;
            pt.sx[i] = hw + focal * dot(d, fx) * pt.iz[i];
            pt.sy[i] = hh - focal * cam.y_scale * dot(d, fy) * pt.iz[i];
        }
        if (behind) continue; // [placeholder] no near-plane clipping: the viewer camera never gets that close
        if (t.cull) { // turned away by its winding (car_scene.hpp SceneTri::cull / face)
            const V3 f{t.face[0] * cs - t.face[2] * sn, mirror ? -t.face[1] : t.face[1], t.face[0] * sn + t.face[2] * cs};
            if (dot(f, sub(eye, pt.wp[0])) < 0.0f) continue;
        }
        pt.area = (pt.sx[1] - pt.sx[0]) * (pt.sy[2] - pt.sy[0]) - (pt.sx[2] - pt.sx[0]) * (pt.sy[1] - pt.sy[0]);
        if (std::fabs(pt.area) < 1e-6f) continue;
        out.tris.push_back(pt);
    }
    out.stripes.assign((H + kStripe - 1) / kStripe, {});
    for (u32 k = 0; k < out.tris.size(); ++k) {
        const auto& pt = out.tris[k];
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min({pt.sy[0], pt.sy[1], pt.sy[2]}))));
        const int y1 = std::min(static_cast<int>(H) - 1, static_cast<int>(std::ceil(std::max({pt.sy[0], pt.sy[1], pt.sy[2]}))));
        for (int st = y0 / kStripe; st <= y1 / kStripe && y0 <= y1; ++st) out.stripes[static_cast<std::size_t>(st)].push_back(k);
    }
    return out;
}

// Draws the rows [band0, band1) only, so bands can run on separate threads (each touches only its own pixels).
void raster_pass(const CarScene& scene, const Camera3D& cam, const Prepared& prep, RasterTarget& tg, bool mirror,
                 int band0, int band1, RasterTarget::Rect& touched)
{
    const u32 W = tg.width * tg.samples;
    // The car turns about its model origin (the viewer turns the model's matrix; car_model.md §8) [I]: done in
    // prepare_pass().
    const V3 eye{cam.eye[0], cam.eye[1], cam.eye[2]};
    // [placeholder] lighting: one key light from above front-left, a soft fill, a sky/ground environment for the
    // glossy surfaces. The game's own lights are not traced (dev/RENDER3D.md).
    // The front-end car viewer's lights (0x365240 → 0x156260, table 0x3CC010; car_model.md §8): ambient 0.53 and two
    // directional lights of 0.5 travelling along (−20, −100, −60) and (30, −90, 20); a third is black. Fixed in the
    // world: the car turns under them. The muffler's viewer has the same directions, other strengths (car_scene.hpp).
    // In the floor image they are mirrored with the car [C: GS dump, the vertex colours of both], so it is lit alike.
    const float up = mirror ? -1.0f : 1.0f;
    const V3 light = norm(V3{20.0f, up * 100.0f, 60.0f});
    const V3 light2 = norm(V3{-30.0f, up * 90.0f, -20.0f});
    const float kAmbient = scene.light_ambient, kLightColour = scene.light_colour;
    // The camera's axes (screen x right, y down, z into the screen): the environment pass addresses its picture by
    // the camera-space normal (dev/RENDER3D.md §7).
    const V3 cam_fwd = norm(V3{cam.target[0] - eye.x, cam.target[1] - eye.y, cam.target[2] - eye.z});
    // the same axes prepare_pass() projects with: screen x along fwd × up (right), screen y down = fwd × right
    const V3 cam_right = norm(V3{-cam_fwd.z, 0.0f, cam_fwd.x});
    const V3 cam_down{cam_fwd.y * cam_right.z - cam_fwd.z * cam_right.y, cam_fwd.z * cam_right.x - cam_fwd.x * cam_right.z,
                      cam_fwd.x * cam_right.y - cam_fwd.y * cam_right.x};
    const SceneImage* envimg = scene.environment.rgba.empty() ? nullptr : &scene.environment;

    // the triangles of the stripes this band covers (a band is one stripe, or the whole target)
    thread_local std::vector<u32> list;
    list.clear();
    for (int st = band0 / kStripe; st <= (band1 - 1) / kStripe && st < static_cast<int>(prep.stripes.size()); ++st) {
        const auto& v = prep.stripes[static_cast<std::size_t>(st)];
        if (band1 - band0 <= kStripe) {
            list = v;
            break;
        }
        list.insert(list.end(), v.begin(), v.end());
    }
    if (band1 - band0 > kStripe) {
        std::sort(list.begin(), list.end()); // drawing order = index order in tris
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }
    for (const u32 k : list) {
        const auto& pt = prep.tris[k];
        const auto& t = scene.tris[pt.index];
        const int pass = pt.pass;
        const float* sx = pt.sx;
        const float* sy = pt.sy;
        const float* iz = pt.iz;
        const V3* wp = pt.wp;
        const V3* wn = pt.wn;
        const float area = pt.area;
        const SceneImage* img = t.image >= 0 ? &scene.images[static_cast<std::size_t>(t.image)] : nullptr;
        if (img && img->rgba.empty()) img = nullptr;

        float vcolour[3][3];
        std::copy(&t.vcolour[0][0], &t.vcolour[0][0] + 9, &vcolour[0][0]);
        if (t.maziora)
            for (int i = 0; i < 3; ++i) {
                maziora_paint(dot(wn[i], cam_right), dot(wn[i], cam_down), dot(wn[i], cam_fwd), vcolour[i]);
                for (int c = 0; c < 3; ++c) vcolour[i][c] *= t.diffuse[c];
            }
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min({sx[0], sx[1], sx[2]}))));
        const int x1 = std::min(static_cast<int>(W) - 1, static_cast<int>(std::ceil(std::max({sx[0], sx[1], sx[2]}))));
        const int y0 = std::max(band0, static_cast<int>(std::floor(std::min({sy[0], sy[1], sy[2]}))));
        const int y1 = std::min(band1 - 1, static_cast<int>(std::ceil(std::max({sy[0], sy[1], sy[2]}))));
        if (y0 > y1 || x0 > x1) continue;
        touched.add(RasterTarget::Rect{x0, y0, x1 + 1, y1 + 1});
        const float inv_area = 1.0f / area;
        struct Shade {
            int row = -1;
            bool reject = false;
            float base[4], lit, spec, sky, fresnel, env[3], tint, vcolour[3];
        };
        const int S = static_cast<int>(tg.samples);
        thread_local std::vector<Shade> cache;
        cache.assign(static_cast<std::size_t>(x1 / S - x0 / S + 2), Shade{});
        const int cx0 = x0 / S;
        for (int y = y0; y <= y1; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5f;
                const float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) * inv_area;
                const float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) * inv_area;
                const float w2 = 1.0f - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                const float z = w0 * iz[0] + w1 * iz[1] + w2 * iz[2];
                const std::size_t pi = static_cast<std::size_t>(y) * W + static_cast<std::size_t>(x);
                // lamps and glass sit on (or just inside) the body: let them through a hair behind it
                // a sticker layer lies exactly on its own triangle, drawn just before it
                if (pass == 0 ? (t.overlay ? z < tg.depth[pi] : z <= tg.depth[pi]) : z < tg.depth[pi] * 0.999f) continue;
                // Shaded once per output pixel per triangle (MSAA-style): the 2×2 samples of a pixel that the
                // triangle covers share one shading result; coverage and depth stay per sample.
                Shade& sh = cache[static_cast<std::size_t>(x / S - cx0)];
                if (sh.row != y / S) {
                    sh.row = y / S;
                    // perspective-correct weights
                    const float inv = 1.0f / z;
                    const float p0 = w0 * iz[0] * inv, p1 = w1 * iz[1] * inv, p2 = w2 * iz[2] * inv;
                    sh.reject = false;
                    for (int c = 0; c < 3; ++c)
                        sh.vcolour[c] = p0 * vcolour[0][c] + p1 * vcolour[1][c] + p2 * vcolour[2][c];
                    sh.tint = t.valpha[0] >= 0 ? p0 * t.valpha[0] + p1 * t.valpha[1] + p2 * t.valpha[2] : t.tint;
                    float* base = sh.base;
                    base[0] = base[1] = base[2] = base[3] = 1;
                    // [C: GS dump 2026-12-14] an untextured lit triangle outputs its vertex colour as it is, on the scale
                    // where lighting 1.0 = 128: half of what a full-bright texel gives under the same light (texel ×
                    // colour / 128). Drawing them as a white texel doubled the spokes, trim and cabin.
                    if (!img && !t.unlit) base[0] = base[1] = base[2] = 128.0f / 255.0f;
                    float texel_alpha = 1;
                    if (img) {
                        const float u = p0 * t.uv[0][0] + p1 * t.uv[1][0] + p2 * t.uv[2][0];
                        const float v = p0 * t.uv[0][1] + p1 * t.uv[1][1] + p2 * t.uv[2][1];
                        sample(*img, t.rect, u, v, base);
                        texel_alpha = base[3];
                        const bool test = img->alpha_test && t.alpha_test;
                        sh.reject = test && base[3] <= 128.0f / 255.0f; // [C: GS TEST, alpha > 0x40]
                        if (!test) base[3] = 1;
                    }
                    V3 n = norm(V3{p0 * wn[0].x + p1 * wn[1].x + p2 * wn[2].x, p0 * wn[0].y + p1 * wn[1].y + p2 * wn[2].y,
                                   p0 * wn[0].z + p1 * wn[1].z + p2 * wn[2].z});
                    const V3 pos{p0 * wp[0].x + p1 * wp[1].x + p2 * wp[2].x, p0 * wp[0].y + p1 * wp[1].y + p2 * wp[2].y,
                                 p0 * wp[0].z + p1 * wp[1].z + p2 * wp[2].z};
                    const V3 view = norm(sub(eye, pos));
                    // lit by its own normal, like the PS2's vertex lighting: faces seen from behind (floor pan, inner arches)
                        // get only the ambient (flipping them toward the viewer lit the underside white) [I]
                        if (std::getenv("TXRD2R_TWO_SIDED") && dot(n, view) < 0) n = V3{-n.x, -n.y, -n.z};
                    // directional part only: the ambient light goes through the material's ambient row
                    const float lit = t.unlit ? 1.0f
                                              : kLightColour * (std::max(0.0f, dot(n, light)) + std::max(0.0f, dot(n, light2)));
                    const V3 h = norm(V3{light.x + view.x, light.y + view.y, light.z + view.z});
                    float spec = std::max(0.0f, dot(n, h)); // ^64 by squaring (was ^60: same look, far cheaper)
                    spec *= spec; spec *= spec; spec *= spec; spec *= spec; spec *= spec; spec *= spec;
                    // reflection direction → stand-in sky (bright above the horizon, darker ground)
                    const float vn = dot(view, n);
                    const V3 r{2 * vn * n.x - view.x, 2 * vn * n.y - view.y, 2 * vn * n.z - view.z};
                    const float sky = r.y > 0 ? 0.55f + 0.4f * r.y : 0.12f + 0.1f * (1 + r.y);
                    const float f1 = 1.0f - std::max(0.0f, vn), f2 = f1 * f1;
                    const float fresnel = 0.06f + 0.94f * f2 * f2 * f1;
                    sh.lit = lit;
                    sh.spec = spec;
                    sh.sky = sky;
                    sh.fresnel = fresnel;
                    // [C: GS dump of the NEW dealer, dev/RENDER3D.md §7] the environment pass, added over the lit
                    // surface: picture at (0.5 + 0.497 nx, 0.5 + 0.497 ny) of the camera-space normal; its colour
                    // ×(128 + 255 (1 + nz)²)/128, capped at 255 (faces turned away reflect up to twice as much); then
                    // × the strength (the texel's alpha on the body). The floor mirror image uses the picture upside
                    // down, as the game does.
                    sh.env[0] = sh.env[1] = sh.env[2] = 0;
                    if (envimg && t.env != 0) {
                        const float nx = dot(n, cam_right), ny = dot(n, cam_down), nz = dot(n, cam_fwd);
                        const float u = std::clamp(0.5f + 0.497f * nx, 0.002f, 0.998f); // GS CLAMP addressing
                        float v = std::clamp(0.5f + 0.497f * ny, 0.002f, 0.998f);
                        if (mirror) v = 1.0f - v;
                        const float k = std::min(255.0f, 128.0f + 255.0f * (1 + nz) * (1 + nz)) / 128.0f;
                        const float strength = t.env < 0 ? texel_alpha : t.env;
                        float e[4];
                        const float full[4] = {0, 0, 1, 1};
                        sample(*envimg, full, u, v, e);
                        for (int c = 0; c < 3; ++c) sh.env[c] = std::min(1.0f, e[c] * k) * strength;
                        if (std::getenv("TXRD2R_PROBE_ENV")) // research
                            std::fprintf(stderr, "env n %.2f %.2f %.2f uv %.3f %.3f e %.2f k %.2f strength %.2f\n", nx, ny, nz, u, v, e[0], k, strength);
                    }

                }
                if (sh.reject) continue;
                const float* base = sh.base;
                const float lit = sh.lit, spec = sh.spec, sky = sh.sky, fresnel = sh.fresnel;
                float* out = &tg.work[pi * 4];
                if (t.clear && envimg) {
                    // [C: dump] a black layer at the glass's tint share, then its environment pass
                    const float tint = sh.tint;
                    for (int c = 0; c < 3; ++c) out[c] = std::min(1.0f, out[c] * (1.0f - tint) + sh.env[c]);
                    out[3] = tint + out[3] * (1.0f - tint);
                    continue;
                }
                if (t.clear) {
                    // clear glass: black body colour, so only the reflection is added (placeholder sky + highlight)
                    // no normals on the mesh: a faint even sheen instead of an angle-dependent reflection [placeholder]
                    const bool flat = wn[0].x == 0 && wn[0].y == 0 && wn[0].z == 0;
                    const float r = flat ? 0.06f : std::min(1.0f, 0.25f * spec + (0.02f + 0.5f * fresnel) * sky);
                    // tinted: the cabin behind shows at about a third (the screenshots' windows are near black with
                    // the seats faintly visible) [I: fitted by eye]; TXRD2R_GLASS overrides the transmission
                    const float tr = std::getenv("TXRD2R_GLASS") ? std::strtof(std::getenv("TXRD2R_GLASS"), nullptr) : 0.3f;
                    for (int c = 0; c < 3; ++c) out[c] = std::min(1.0f, out[c] * tr + r);
                    continue;
                }
                if (t.additive) {
                    for (int c = 0; c < 3; ++c) out[c] = std::min(1.0f, out[c] + base[c] * base[3]);
                    continue;
                }
                if (t.glass) {
                    // These meshes carry positions only (no normals, no colours; car_model.md §4): drawn as a
                    // see-through dark tint, without a reflection that would need a normal [I].
                    // 2026-12-13: these are the dark tinted windows (the screenshots' glass is near black): 0.7
                    constexpr float a = 0.7f;
                    for (int c = 0; c < 3; ++c) out[c] = out[c] * (1.0f - a) + a * 0.01f;
                    out[3] = std::max(out[3], a);
                    continue; // no depth write: what's behind stays visible
                }
                for (int c = 0; c < 3; ++c) {
                    const float amb = srgb_to_linear(static_cast<u8>(std::min(255.0f, t.ambient[c] * 255.0f)));
                    const float dif = vcolour[0][0] >= 0
                                          ? sh.vcolour[c]
                                          : srgb_to_linear(static_cast<u8>(std::min(255.0f, t.diffuse[c] * 255.0f)));
                    // [I] PS2-style vertex lighting: material colour rows × the lights; texels modulate it (×2 range,
                    // 0x80 = 1.0, so lit colours can brighten the texture).
                    // [I, fitted to the real-game screenshots 2026-12-13] the viewer's ambient (0.53) and the two
                    // directional lights (0.5 each) scale the material's main colour row (+0x20); the first row (+0x10)
                    // adds on top as a floor. Sides of a car come out near 0.8 × paint, tops saturate, as in the game.
                    // the vertex colour: ambient 0.53 and the two lights scale the colour row (paint included), on
                    // the PS2 scale where 0x80 = 1.0 and the most is 0xFF ≈ 2.0 [I: fits the screenshots — white
                    // sides ≈ 0.78, the RX-7's blue sides ≈ (0, 72, 179), tops saturate]
                    (void)amb;
                    float col = t.unlit ? base[c] * dif : base[c] * std::min(2.0f, dif * (kAmbient + lit));
                    // [placeholder] stand-in for the reflection layer (the game's run-time environment picture)
                    // [placeholder] the reflection: a faint even part (≈ 9/255 on the RX-7's door in the screenshot)
                    // plus a fresnel part
                    if (envimg && t.env != 0) {
                        out[c] = std::min(1.0f, std::min(col, 1.0f) + sh.env[c]);
                        continue;
                    }
                    col += t.gloss * (0.25f * spec + (0.06f + 0.35f * fresnel) * sky);
                    out[c] = std::min(col, 1.0f);
                }
                if (const char* pr = std::getenv("TXRD2R_PROBE")) { // research: TXRD2R_PROBE=x,y (output pixels)
                    int qx = -1, qy = -1;
                    std::sscanf(pr, "%d,%d", &qx, &qy);
                    if (!mirror && x / S == qx && y / S == qy && x % S == 0 && y % S == 0) {
                        std::fprintf(stderr, "probe tri %u pass %d tex %d base %.2f %.2f %.2f amb %.2f dif %.2f lit %.2f gloss %.2f spec %.2f sky %.2f fres %.2f -> %.2f %.2f %.2f\n",
                                     pt.index, pass, t.image, base[0], base[1], base[2], t.ambient[2], t.diffuse[2], lit,
                                     t.gloss, spec, sky, fresnel, out[0], out[1], out[2]);
                        std::fprintf(stderr, "probe tri %u verts (%.3f %.3f %.3f) (%.3f %.3f %.3f) (%.3f %.3f %.3f)\n", pt.index,
                                     t.pos[0][0], t.pos[0][1], t.pos[0][2], t.pos[1][0], t.pos[1][1], t.pos[1][2], t.pos[2][0],
                                     t.pos[2][1], t.pos[2][2]);
                    }
                }
                out[3] = 1.0f;
                tg.depth[pi] = z;
            }
        }
    }
}

} // namespace

void raster_car_scene(const CarScene& scene, const Camera3D& cam, float yaw, RasterTarget& tg)
{
    if (tg.width == 0 || tg.height == 0) return;
    RasterTarget::Rect touched;
    const Prepared prep = prepare_pass(scene, cam, yaw, tg, false, 0);
    raster_pass(scene, cam, prep, tg, false, 0, static_cast<int>(tg.height * tg.samples), touched);
    tg.drawn.add(touched);
}

namespace {
void showroom_band(const CarScene& scene, const Camera3D& cam, float yaw, const Prepared& reflected,
                   const Prepared& upright, RasterTarget& tg, int band0, int band1, RasterTarget::Rect& touched)
{
    const float floor_y = scene.floor_y();
    raster_pass(scene, cam, reflected, tg, true, band0, band1, touched);
    {
        // the reflection's depth is forgotten before the car itself is drawn (only where the reflection drew)
        const std::size_t ww = static_cast<std::size_t>(tg.width) * tg.samples;
        for (int y = std::max(band0, touched.y0); y < std::min(band1, touched.y1); ++y)
            std::fill(tg.depth.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * ww +
                                                                     static_cast<std::size_t>(touched.x0)),
                      tg.depth.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * ww +
                                                                     static_cast<std::size_t>(touched.x1)),
                      0.0f);
    }

    // the floor's veil: white over everything drawn so far, more solid toward the bottom (dev/RENDER3D.md "Floor image")
    if (const SceneImage& veil = scene.floor_veil; !veil.rgba.empty()) {
        const float full[4] = {0, 0, 1, 1};
        const int ww = static_cast<int>(tg.width * tg.samples);
        const float hh = static_cast<float>(tg.height * tg.samples);
        const int top = std::max(band0, static_cast<int>(std::lround(kFloorVeilTop * hh)));
        const int bottom = std::min(band1, static_cast<int>(std::lround(kFloorVeilBottom * hh)));
        if (top < bottom) touched.add(RasterTarget::Rect{0, top, ww, bottom});
        const float half = 0.5f / static_cast<float>(veil.height); // the GS clamps at the picture's edge
        for (int y = top; y < bottom; ++y) {
            const float share = (static_cast<float>(y) + 0.5f) / hh;
            const float v = std::clamp((share - kFloorVeilTop) / (kFloorVeilBottom - kFloorVeilTop), half, 1.0f - half);
            float* out = &tg.work[static_cast<std::size_t>(y) * static_cast<std::size_t>(ww) * 4];
            for (int x = 0; x < ww; ++x, out += 4) {
                float t[4];
                sample(veil, full, (static_cast<float>(x) + 0.5f) / static_cast<float>(ww), v, t);
                for (int c = 0; c < 3; ++c) out[c] = out[c] * (1.0f - t[3]) + t[c] * t[3];
                out[3] = out[3] * (1.0f - t[3]) + t[3];
            }
        }
    }

    // soft shadow: darken the floor under the car's footprint (rays from the eye to the floor plane)
    const u32 W = tg.width * tg.samples, H = tg.height * tg.samples;
    const V3 eye{cam.eye[0], cam.eye[1], cam.eye[2]};
    const V3 fz = norm(sub(V3{cam.target[0], cam.target[1], cam.target[2]}, eye));
    // [C: the GS dumps' camera, a proper rotation with screen x right, y down] right = fwd × up; up × fwd (as we had)
    // is the left, which drew every car mirrored (side lettering read backwards)
    const V3 fx = norm(cross(fz, V3{0, 1, 0}));
    const V3 fy = cross(fx, fz);
    const float focal = 0.5f * static_cast<float>(H) / std::tan(cam.fov_y_deg * 3.14159265f / 360.0f);
    const float cx = 0.0f, cz = 0.0f; // turned about the model origin, like the car
    const float hx = 0.5f * (scene.bbox_max[0] - scene.bbox_min[0]) * 1.08f;
    const float hz = 0.5f * (scene.bbox_max[2] - scene.bbox_min[2]) * 1.15f;
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    // the shadow's screen rectangle: its four floor corners, turned with the car and projected
    RasterTarget::Rect sh;
    for (int k = 0; k < 4; ++k) {
        const float lx = (k & 1) ? hx : -hx, lz = (k & 2) ? hz : -hz;
        const V3 w{lx * cs - lz * sn, floor_y, lx * sn + lz * cs};
        const V3 d = sub(w, eye);
        const float vz = dot(d, fz);
        if (vz < 0.05f) continue;
        const int sx = static_cast<int>((0.5f + cam.centre_x) * static_cast<float>(W) + focal * dot(d, fx) / vz);
        const int sy = static_cast<int>(0.5f * static_cast<float>(H) - focal * cam.y_scale * dot(d, fy) / vz);
        sh.add(RasterTarget::Rect{sx - 2, sy - 2, sx + 3, sy + 3});
    }
    if (scene.has_floor_shadow) sh = RasterTarget::Rect{}; // the game's own shadow mesh is drawn with the car
    sh.x0 = std::max(sh.x0, 0);
    sh.x1 = std::min(sh.x1, static_cast<int>(W));
    sh.y0 = std::max(sh.y0, band0);
    sh.y1 = std::min(sh.y1, band1);
    touched.add(sh);
    for (u32 y = static_cast<u32>(std::max(sh.y0, 0)); y < static_cast<u32>(std::max(sh.y1, 0)); ++y)
        for (u32 x = static_cast<u32>(sh.x0); x < static_cast<u32>(std::max(sh.x1, sh.x0)); ++x) {
            const float px = (static_cast<float>(x) + 0.5f - (0.5f + cam.centre_x) * static_cast<float>(W)) / focal;
            const float py = -(static_cast<float>(y) + 0.5f - 0.5f * static_cast<float>(H)) / (focal * cam.y_scale);
            const V3 dir{fz.x + px * fx.x + py * fy.x, fz.y + px * fx.y + py * fy.y, fz.z + px * fx.z + py * fy.z};
            if (dir.y >= -1e-4f) continue;
            const float t = (floor_y - eye.y) / dir.y;
            const float wx = eye.x + t * dir.x - cx, wz = eye.z + t * dir.z - cz;
            // into the car's frame (the car is turned by yaw about its centre)
            const float lx = wx * cs + wz * sn, lz = -wx * sn + wz * cs;
            const float e = std::sqrt((lx / hx) * (lx / hx) + (lz / hz) * (lz / hz));
            if (e >= 1.0f) continue;
            const float a = 0.55f * (1.0f - e * e) * (1.0f - e * e);
            float* out = &tg.work[(static_cast<std::size_t>(y) * W + x) * 4];
            for (int c = 0; c < 3; ++c) out[c] *= (1.0f - a);
            out[3] = out[3] + a * (1.0f - out[3]);
        }
    raster_pass(scene, cam, upright, tg, false, band0, band1, touched);
}
} // namespace

void raster_car_showroom(const CarScene& scene, const Camera3D& cam, float yaw, RasterTarget& tg)
{
    if (tg.width == 0 || tg.height == 0) return;
    // Turned and sorted once; then the rows go out in thin stripes over the CPU's cores (stripes, not one block per
    // core: the car fills the middle rows, so blocks would leave most cores idle). The software path has to keep up
    // with 60 frames a second.
    const float floor_y = scene.floor_y();
    const Prepared reflected = prepare_pass(scene, cam, yaw, tg, true, floor_y);
    const Prepared upright = prepare_pass(scene, cam, yaw, tg, false, floor_y);
    const int H = static_cast<int>(tg.height * tg.samples);
    const int n = std::getenv("TXRD2R_THREADS") ? std::max(1, std::atoi(std::getenv("TXRD2R_THREADS")))
                                                : std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, 16);
    std::vector<RasterTarget::Rect> touched(static_cast<std::size_t>(n));
    auto worker = [&](int i) {
        for (int y = i * kStripe; y < H; y += n * kStripe)
            showroom_band(scene, cam, yaw, reflected, upright, tg, y, std::min(H, y + kStripe),
                          touched[static_cast<std::size_t>(i)]);
    };
    std::vector<std::thread> pool;
    for (int i = 1; i < n; ++i) pool.emplace_back(worker, i);
    worker(0);
    for (auto& t : pool) t.join();
    for (const auto& r : touched) tg.drawn.add(r);
}



Camera3D showroom_camera(const CarScene& scene, float aspect)
{
    // [C: the viewer's table 0x3CBFC0, confirmed by seven GS dumps of the garage, 2026-12-21] eye (0, 1.65, 10) and target
    // (0, 0.53, 0) above the floor the car stands on, 33 degrees across, and the vertical focal length 0.9125 of the
    // horizontal one in the 640x448 picture (985.7 against 1,080.2 px). The car's wheel centres are one tyre radius
    // above that floor, so in model space the camera's height depends on the car. TXRD2R_EY / TY / FOV override for
    // research.
    const float ground = scene.ground_y.value_or(scene.bbox_min[1]);
    Camera3D c;
    c.eye[0] = 0.0f;
    c.eye[1] = std::getenv("TXRD2R_EY") ? std::strtof(std::getenv("TXRD2R_EY"), nullptr) : ground + 1.65f;
    c.eye[2] = 10.0f;
    c.target[0] = 0.0f;
    c.target[1] = std::getenv("TXRD2R_TY") ? std::strtof(std::getenv("TXRD2R_TY"), nullptr) : ground + 0.53f;
    c.target[2] = 0.0f;
    c.y_scale = 0.9125f * 480.0f / 448.0f; // 448 lines fill the height of a 4:3 screen (480 square pixels at 640 across)
    const float fov = std::getenv("TXRD2R_FOV") ? std::strtof(std::getenv("TXRD2R_FOV"), nullptr) : 33.0f;
    const float half_x = std::tan(fov * 0.5f * 3.14159265f / 180.0f);
    c.fov_y_deg = 2.0f * std::atan(half_x / std::max(aspect, 0.1f)) * 180.0f / 3.14159265f;
    return c;
}

namespace {
// 0x154560: the eye turned about the target by the pitch, then the yaw; both moved by the offset; then the eye goes
// forward. `across`: the horizontal angle in degrees; `right`: how far right of the middle the view's centre lies, of 640.
Camera3D orbit_camera(const float eye[3], const float target[3], const CarViewPose& o, float offset_x, float offset_y,
                      float across, float right, float aspect)
{
    const float dy = eye[1] - target[1], dz = eye[2] - target[2];
    const float y = dy * std::cos(o.pitch) + dz * std::sin(o.pitch), z = dz * std::cos(o.pitch) - dy * std::sin(o.pitch);
    const V3 back{-z * std::sin(o.yaw), y, z * std::cos(o.yaw)};
    const V3 f = norm(V3{-back.x, -back.y, -back.z});
    Camera3D c;
    const float at[3] = {target[0] + offset_x, target[1] + offset_y, target[2]};
    const float b[3] = {back.x, back.y, back.z}, fwd[3] = {f.x, f.y, f.z};
    for (int j = 0; j < 3; ++j) {
        c.eye[j] = at[j] + b[j] + o.forward * fwd[j];
        c.target[j] = at[j];
    }
    c.y_scale = 0.9125f * 480.0f / 448.0f; // as showroom_camera
    c.centre_x = right / 640.0f;
    const float half_x = std::tan(across * 0.5f * 3.14159265f / 180.0f);
    c.fov_y_deg = 2.0f * std::atan(half_x / std::max(aspect, 0.1f)) * 180.0f / 3.14159265f;
    return c;
}
} // namespace

Camera3D muffler_camera(bool transverse, float aspect)
{
    // [C: the viewer's tables 0x3CC460 (eye, target, 35 degrees across, 120 px right), 0x3CC4C0 (the orbit) and
    // 0x3CC500 (the offset); all 1,196 vertices of a GS dump of the picker within 0.07 px]
    constexpr float kEye[3] = {0.0f, 0.6f, 2.9f}, kTarget[3] = {0.0f, -0.05f, 0.0f};
    return transverse ? orbit_camera(kEye, kTarget, {0.1f, 0.7f, 0.2f}, 0.0f, 0.0f, 35.0f, 120.0f, aspect)
                      : orbit_camera(kEye, kTarget, {0.1f, 1.0f, 1.1f}, -0.25f, -0.05f, 35.0f, 120.0f, aspect);
}

Camera3D part_view_camera(const CarScene& scene, const CarViewPose& pose, bool beside, float aspect)
{
    // [C: table 0x3CC150, heights above the floor; GS dumps of the BONNET, TRUNKLID, CANARD and RALLY KIT pictures,
    // the car's vertices within 0.06 px]
    const float ground = scene.floor_y();
    const float eye[3] = {0.0f, ground + 1.65f, 10.0f};
    const float target[3] = {0.0f, ground + (beside ? 0.45f : 0.53f), 0.0f};
    return orbit_camera(eye, target, pose, pose.x, pose.y, beside ? 40.0f : 33.0f, beside ? 120.0f : 0.0f, aspect);
}

} // namespace txrd2r
