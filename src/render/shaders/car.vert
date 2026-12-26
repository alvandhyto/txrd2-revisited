#version 450
// Dealer car, GPU path (dev/RENDER3D.md "GPU renderer"): turns the model like soft_raster.cpp's prepare_pass()
// and projects it with the same camera axes. One vertex carries its triangle's material (the scene is a
// triangle list, SceneTri).
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec3 in_diffuse;
layout(location = 4) in vec4 in_params; // gloss, env, tint, flags
layout(location = 5) in vec3 in_face;   // the triangle's normal by its winding (not normalised)

layout(set = 1, binding = 0) uniform Camera {
    vec4 eye;       // xyz; w = floor y
    vec4 axis_x;    // camera right (screen x), w = focal / half width
    vec4 axis_y;    // camera up, w = focal / half height
    vec4 axis_z;    // forward, w = mirror (1 = draw the floor image)
    vec4 turn;      // cos yaw, sin yaw, near, far
} cam;

layout(location = 0) out vec3 out_pos;    // turned (world) position
layout(location = 1) out vec3 out_normal; // turned normal (not normalised; zero for meshes without normals)
layout(location = 2) out vec2 out_uv;
layout(location = 3) out vec3 out_diffuse;
layout(location = 4) flat out vec4 out_params;
layout(location = 5) out float out_tint; // the see-through share, per vertex (the shadows' vertex alpha)
layout(location = 6) flat out vec3 out_face; // turned like the normal

const int kMaziora = 64; // in_params.w, gpu_car.cpp

void main()
{
    const float cs = cam.turn.x, sn = cam.turn.y;
    const bool mirror = cam.axis_z.w > 0.5;
    const float floor_y = cam.eye.w;
    vec3 p = vec3(in_pos.x * cs - in_pos.z * sn, mirror ? 2.0 * floor_y - in_pos.y : in_pos.y,
                  in_pos.x * sn + in_pos.z * cs);
    vec3 n = vec3(in_normal.x * cs - in_normal.z * sn, mirror ? -in_normal.y : in_normal.y,
                  in_normal.x * sn + in_normal.z * cs);
    vec3 d = p - cam.eye.xyz;
    float vx = dot(d, cam.axis_x.xyz), vy = dot(d, cam.axis_y.xyz), vz = dot(d, cam.axis_z.xyz);
    const float near = cam.turn.z, far = cam.turn.w;
    gl_Position = vec4(vx * cam.axis_x.w, vy * cam.axis_y.w, (vz - near) * far / (far - near), vz);
    out_pos = p;
    out_normal = n;
    out_uv = in_uv;
    out_diffuse = in_diffuse;
    if ((int(in_params.w + 0.5) & kMaziora) != 0) { // car_scene.hpp maziora_paint()
        const float nl = length(n);
        const vec3 m = nl > 1e-6 ? n / nl : vec3(0.0);
        const float facing = pow(max(0.0, -dot(m, cam.axis_z.xyz)), 5.0);
        const float x4 = pow(abs(dot(m, cam.axis_x.xyz)), 4.0), y4 = pow(abs(dot(m, cam.axis_y.xyz)), 4.0);
        out_diffuse *= 40.0 / 128.0 * vec3(1.0 - facing, facing + x4 + y4, 1.0 - x4 - y4);
    }
    out_params = in_params;
    out_tint = in_params.z;
    out_face = vec3(in_face.x * cs - in_face.z * sn, mirror ? -in_face.y : in_face.y, in_face.x * sn + in_face.z * cs);
}
