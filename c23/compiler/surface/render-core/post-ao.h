// game/post/src/{world,bilateral,ao}.wgsl
struct PostCamera {
    vec3 ref_pt;
    vec3 fwd;
    float span;
    float ortho_h;
    bool is_persp;
};

POST_ATTRIBUTE vec4 post_world_meet(vec4 a, vec4 b, vec4 c) {
    return vec4(dot(a.yzw, cross(b.yzw, c.yzw)), -dot(a.xzw, cross(b.xzw, c.xzw)),
                dot(a.xyw, cross(b.xyw, c.xyw)), -dot(a.xyz, cross(b.xyz, c.xyz)));
}

POST_ATTRIBUTE vec3 post_world_divide(vec4 p, vec4 row) {
    vec4 q = dot(row, p) < 0.0f ? -p : p;
    return q.xyz / max(abs(q.w), 1e-6f * length(q.xyz)) * (q.w < 0.0f ? -1.0f : 1.0f);
}

POST_ATTRIBUTE vec3 post_world_at(mat4 m, vec2 uv, float z) {
    vec2 ndc = vec2(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f);
    vec4 p = post_world_meet(m[0] - ndc.x * m[3], m[1] - ndc.y * m[3], m[2] - z * m[3]);
    return post_world_divide(p, m[3]);
}

POST_ATTRIBUTE PostCamera post_world_camera(mat4 m) {
    vec3 p_near = post_world_divide(post_world_meet(m[0], m[1], m[2] - m[3]), m[3]);
    vec3 p_mid = post_world_divide(post_world_meet(m[0], m[1], m[2] - 0.5f * m[3]), m[3]);
    vec4 eye = post_world_meet(m[0], m[1], m[3]);
    PostCamera cam;
    cam.fwd = normalize(p_mid - p_near);
    cam.is_persp = abs(eye.w) > 1e-6f;
    cam.ref_pt = cam.is_persp ? eye.xyz / eye.w : p_mid;
    cam.span = 1.0f / max(length(m[2].xyz), 1e-6f);
    cam.ortho_h = 2.0f / max(length(m[1].xyz), 1e-6f);
    return cam;
}

POST_ATTRIBUTE float post_linear_z(vec3 pos, float depth, PostCamera cam) {
    if (depth <= 1e-5f)
        return 0.0f;
    if (cam.is_persp)
        return clamp(dot(pos - cam.ref_pt, cam.fwd), 0.001f, 65000.0f);
    return clamp((1.0f - depth) * cam.span + 1.0f, 1.0f, 65000.0f);
}

#if EXACT_ENTRY == 8 || EXACT_ENTRY == 11
POST_ATTRIBUTE vec4 post_apply(vec4 colour, float factor, uvec4 flags) {
    if (factor == 1.0f && flags.y == flags.z)
        return colour;
    vec3 c = flags.y != 0u ? post_srgb_to_linear(colour.rgb) : colour.rgb;
    c *= factor;
    return vec4(flags.z != 0u ? post_linear_to_srgb(c) : c, colour.a);
}
#endif

#if EXACT_ENTRY == 8 || EXACT_ENTRY == 9
#ifdef __METAL_VERSION__
#define AO_DEPTH_ARG depth2d<float, access::read> post_depth,
#define AO_DEPTH_VALUE post_depth,
#else
#define AO_DEPTH_ARG
#define AO_DEPTH_VALUE
#endif

POST_ATTRIBUTE vec2 ao_eval(AO_DEPTH_ARG ivec2 px, ivec2 full_size, vec4 settings, vec2 jitter_px, mat4 m) {
    float d0 = POST_DEPTH(px);
    if (d0 <= 1e-5f)
        return vec2(1.0f, 0.0f);
    PostCamera cam = post_world_camera(m);
    vec2 size = vec2(full_size);
    vec2 inv_size = vec2(1.0f) / max(size, vec2(1.0f));
    vec2 uv0 = (vec2(px) + 0.5f) * inv_size;
    vec3 pos = post_world_at(m, uv0, d0);
    float z_lin = post_linear_z(pos, d0, cam);
    float intensity = clamp(settings.x, 0.0f, 2.0f);
    float radius = max(settings.y, 0.02f);
    float bias = clamp(settings.z, 0.0f, 0.5f);
    int taps = clamp(int(settings.w), 4, 16);
    if (intensity <= 0.001f)
        return vec2(1.0f, z_lin);

    ivec2 limit = full_size - ivec2(1);
    vec3 view_vec = normalize(post_world_at(m, uv0, 1.0f) - post_world_at(m, uv0, 0.5f));
    ivec2 px_l = clamp(px - ivec2(1, 0), ivec2(0), limit);
    ivec2 px_r = clamp(px + ivec2(1, 0), ivec2(0), limit);
    ivec2 px_u = clamp(px - ivec2(0, 1), ivec2(0), limit);
    ivec2 px_d = clamp(px + ivec2(0, 1), ivec2(0), limit);
    float dl = POST_DEPTH(px_l);
    float dr = POST_DEPTH(px_r);
    float du = POST_DEPTH(px_u);
    float dd = POST_DEPTH(px_d);
    vec3 pl = post_world_at(m, (vec2(px_l) + 0.5f) * inv_size, dl);
    vec3 pr = post_world_at(m, (vec2(px_r) + 0.5f) * inv_size, dr);
    vec3 pu = post_world_at(m, (vec2(px_u) + 0.5f) * inv_size, du);
    vec3 pd = post_world_at(m, (vec2(px_d) + 0.5f) * inv_size, dd);
    bool use_r = dr > 1e-5f && (dl <= 1e-5f || abs(dr - d0) < abs(dl - d0));
    bool use_d = dd > 1e-5f && (du <= 1e-5f || abs(dd - d0) < abs(du - d0));
    vec3 dx = use_r ? pr - pos : pos - pl;
    vec3 dy = use_d ? pd - pos : pos - pu;
    vec3 raw_n = cross(dy, dx);
    if (dot(raw_n, raw_n) < 1e-12f)
        return vec2(1.0f, z_lin);
    vec3 n = normalize(raw_n);
    if (dot(n, view_vec) < 0.0f)
        n = -n;

    vec3 step_x = post_world_at(m, uv0 + vec2(inv_size.x, 0.0f), d0) - pos;
    vec3 step_y = post_world_at(m, uv0 + vec2(0.0f, inv_size.y), d0) - pos;
    float lx = max(length(step_x), 1e-5f);
    float ly = max(length(step_y), 1e-5f);
    vec3 cam_right = step_x / lx;
    vec3 cam_down = step_y / ly;
    float raw_radius = radius / (0.5f * (lx + ly));
    float px_fade = smoothstep(0.8f, 2.8f, raw_radius);
    if (px_fade <= 0.001f)
        return vec2(1.0f, z_lin);
    float screen_r = clamp(raw_radius, 2.0f, min(size.x, size.y) * 0.10f);
    int slices = clamp(taps / 3, 2, 5);
    float jitter = fract(52.9829189f * fract(dot(jitter_px, vec2(0.06711056f, 0.00583715f))));
    float vis_sum = 0.0f;
    for (int s = 0; s < slices; ++s) {
        float phi = (jitter + float(s) / float(slices)) * 3.14159265f;
        vec2 ds = vec2(cos(phi), sin(phi));
        vec3 ts = normalize(cam_right * ds.x + cam_down * ds.y);
        vec3 raw_b = cross(view_vec, ts);
        if (dot(raw_b, raw_b) <= 1e-12f) {
            vis_sum += 1.0f;
            continue;
        }
        vec3 bs = normalize(raw_b);
        vec3 us = cross(bs, view_vec);
        float c_neg = -1.0f;
        float c_pos = -1.0f;
        for (int side_i = 0; side_i < 2; ++side_i) {
            float side = side_i == 0 ? -1.0f : 1.0f;
            float best = -1.0f;
            for (int k = 1; k <= 4; ++k) {
                float t = (float(k) - 0.5f) / 4.0f;
                float r_px = max(screen_r * (t * t), 1.0f);
                ivec2 spx = clamp(ivec2(floor(vec2(px) + 0.5f + ds * (side * r_px))), ivec2(0), limit);
                float sd = POST_DEPTH(spx);
                if (sd <= 1e-5f)
                    continue;
                vec3 delta = post_world_at(m, (vec2(spx) + 0.5f) * inv_size, sd) - pos;
                float dist = length(delta);
                if (dist > 1e-4f) {
                    float h = dot(delta, view_vec) / dist - bias;
                    float w = clamp((2.0f * radius - dist) / radius, 0.0f, 1.0f);
                    best = max(best, mix(-1.0f, h, w));
                }
            }
            if (side_i == 0)
                c_neg = best;
            else
                c_pos = best;
        }
        vec3 np = n - bs * dot(n, bs);
        float n_len = length(np);
        if (n_len > 1e-5f) {
            vec3 nu = np / n_len;
            float gamma = acos(clamp(dot(nu, view_vec), -1.0f, 1.0f)) * (dot(nu, us) < 0.0f ? -1.0f : 1.0f);
            float h1 = clamp(-acos(clamp(c_neg, -1.0f, 1.0f)), gamma - 1.57079633f, gamma + 1.57079633f);
            float h2 = clamp(acos(clamp(c_pos, -1.0f, 1.0f)), gamma - 1.57079633f, gamma + 1.57079633f);
            float term1 = -cos(2.0f * h1 - gamma) + cos(gamma) + 2.0f * h1 * sin(gamma);
            float term2 = -cos(2.0f * h2 - gamma) + cos(gamma) + 2.0f * h2 * sin(gamma);
            vis_sum += 0.25f * n_len * (term1 + term2);
        } else {
            vis_sum += 1.0f;
        }
    }
    float vis = clamp(vis_sum / float(slices), 0.0f, 1.0f);
    return vec2(clamp(mix(1.0f, pow(vis, intensity), px_fade), 0.12f, 1.0f), z_lin);
}

POST_BODY {
    POST_PAYLOAD;
    ivec2 full_size = POST_SIZE(post_depth);
    ivec2 jitter_pixel = ivec2(POST_POSITION);
#if EXACT_ENTRY == 8
    ivec2 px = clamp(jitter_pixel, ivec2(0), full_size - ivec2(1));
    jitter_pixel = px;
#else
    ivec2 px = clamp(jitter_pixel * 2 + ivec2(1), ivec2(0), full_size - ivec2(1));
#endif
    vec4 settings = vec4(PARAM(0u).x, PARAM(1u).x, PARAM(2u).x, PARAM(3u).x);
    vec2 res = ao_eval(AO_DEPTH_VALUE px, full_size, settings, vec2(jitter_pixel), transpose(globals.view_proj));
#if EXACT_ENTRY == 8
    return post_apply(POST_LOAD(post_colour, px), res.x, POST_DATA.stepped);
#else
    return vec4(res.x, floor(res.y), fract(res.y), 1.0f);
#endif
}

#else
POST_ATTRIBUTE float post_sigma(float z, PostCamera cam) {
    return max(cam.is_persp ? z : cam.ortho_h, 0.5f) * 0.04f;
}

POST_ATTRIBUTE float post_depth_weight(float z, float centre, float sigma) {
    return z <= 0.0f ? 0.0f : exp(-abs(z - centre) / sigma);
}

#if EXACT_ENTRY == 10
POST_BODY {
    ivec2 limit = POST_SIZE(post_colour) - ivec2(1);
    ivec2 hpx = clamp(ivec2(POST_POSITION), ivec2(0), limit);
    vec4 centre = POST_LOAD(post_colour, hpx);
    float z0 = centre.g + centre.b;
    if (z0 <= 0.0f)
        return vec4(1.0f, 0.0f, 0.0f, 1.0f);
    float sigma = post_sigma(z0, post_world_camera(transpose(globals.view_proj)));
    float sum = 0.0f;
    float weights = 0.0f;
    for (int dx = -2; dx <= 2; ++dx) {
        ivec2 sp = clamp(hpx + ivec2(dx, 0), ivec2(0), limit);
        vec4 s = POST_LOAD(post_colour, sp);
        float weight = dx == 0 ? 0.34f : (abs(dx) == 1 ? 0.21f : 0.12f);
        float w = weight * post_depth_weight(s.g + s.b, z0, sigma);
        sum += s.r * w;
        weights += w;
    }
    return vec4(weights > 1e-5f ? sum / weights : centre.r, centre.g, centre.b, 1.0f);
}
#else
POST_BODY {
    POST_PAYLOAD;
    ivec2 full_size = POST_SIZE(post_depth);
    ivec2 px = clamp(ivec2(POST_POSITION), ivec2(0), full_size - ivec2(1));
    vec4 colour = POST_LOAD(post_colour, px);
    float intensity = clamp(PARAM(0u).x, 0.0f, 2.0f);
    float d0 = POST_DEPTH(px);
    if (intensity <= 0.001f || d0 <= 1e-5f)
        return post_apply(colour, 1.0f, POST_DATA.stepped);
    mat4 m = transpose(globals.view_proj);
    PostCamera cam = post_world_camera(m);
    vec2 inv_size = vec2(1.0f) / max(vec2(full_size), vec2(1.0f));
    vec2 uv0 = (vec2(px) + 0.5f) * inv_size;
    float z0 = post_linear_z(post_world_at(m, uv0, d0), d0, cam);
    float sigma = post_sigma(z0, cam);
    ivec2 limit = POST_SIZE(post_extra) - ivec2(1);
    vec2 hf = (vec2(px) - vec2(1.0f)) * 0.5f;
    ivec2 h0 = ivec2(floor(hf));
    float fx = clamp(hf.x - float(h0.x), 0.0f, 1.0f);
    float sum = 0.0f;
    float weights = 0.0f;
    for (int ox = 0; ox <= 1; ++ox) {
        float wx = ox == 1 ? fx : 1.0f - fx;
        int hx = clamp(h0.x + ox, 0, limit.x);
        for (int oy = -2; oy <= 3; ++oy) {
            int gy = h0.y + oy;
            int hy = clamp(gy, 0, limit.y);
            float dy = float(gy) - hf.y;
            vec4 s = POST_LOAD(post_extra, ivec2(hx, hy));
            float w = wx * exp(-0.35f * dy * dy) * post_depth_weight(s.g + s.b, z0, sigma);
            sum += s.r * w;
            weights += w;
        }
    }
    return post_apply(colour, weights > 1e-4f ? sum / weights : 1.0f, POST_DATA.stepped);
}
#endif
#endif
