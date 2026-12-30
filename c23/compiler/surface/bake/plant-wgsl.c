// game/3d/src/{text,producer,cascade,panes,model_draw,lamps,effects}.rs
// game/post/src/{lib,steps}.rs
#include "plant.h"
#include "../plant-life/shader-words.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *plant_file(const char *root, const char *relative) {
    char *path;
    if (asprintf(&path, "%s/game/%s", root, relative) < 0)
        stop("Cannot allocate shader source path");
    struct writer bytes = read_file(path);
    free(path);
    if (memchr(bytes.data, 0, bytes.size))
        stop("Unexpected null byte in shader source");
    return (char *)bytes.data;
}

static void append(struct writer *out, const char *s) {
    raw(out, s, strlen(s));
}

static char *assembled(struct writer out, bool with_time) {
    byte(&out, 0);
    char *source = game_assemble_wgsl((const char *)out.data, with_time);
    free(out.data);
    if (!source)
        stop("Cannot allocate Plant Life WGSL");
    return source;
}

// 3d::text::keep drops line comments, spaces around code and empty lines.
static void kept(struct writer *out, const char *root, const char *path) {
    char *source = plant_file(root, path);
    for (const char *begin = source; *begin;) {
        const char *next = strchr(begin, '\n');
        const char *end = next ? next : begin + strlen(begin);
        for (const char *p = begin; p + 1 < end; ++p) {
            if (p[0] == '/' && p[1] == '/') {
                end = p;
                break;
            }
        }
        while (begin < end && *begin == ' ')
            ++begin;
        while (begin < end && (end[-1] == ' ' || end[-1] == '\r'))
            --end;
        if (begin < end) {
            raw(out, begin, end - begin);
            byte(out, '\n');
        }
        if (!next)
            break;
        begin = next + 1;
    }
    free(source);
}

char *plant_particles(const char *root) {
    struct writer out = {};
    kept(&out, root, "3d/src/particles.wgsl");
    return assembled(out, true);
}

static void patch(struct writer *out, const char *anchor, const char *value, bool first) {
    struct writer changed = {};
    byte(out, 0);
    const char *start = (const char *)out->data;
    const char *match = strstr(start, anchor);
    if (!match)
        stop("Missing Plant Life WGSL anchor");
    do {
        raw(&changed, start, match - start);
        append(&changed, value);
        start = match + strlen(anchor);
    } while (!first && (match = strstr(start, anchor)));
    append(&changed, start);
    free(out->data);
    *out = changed;
}

static void replace(struct writer *out, const char *anchor, const char *value) {
    patch(out, anchor, value, false);
}

static void shadows_and_panes(struct writer *out, const char *root) {
    append(out, "@group(2) @binding(0) var lit_sun0: texture_depth_2d;\n"
                "@group(2) @binding(1) var lit_sun1: texture_depth_2d;\n"
                "@group(1) @binding(1) var lit_compare: sampler_comparison;\n"
                "fn lit_compared(i: u32, uv: vec2f, z: f32) -> f32 {\nswitch i {\n"
                "case 0u: { return textureSampleCompareLevel(lit_sun0, lit_compare, uv, z); }\n"
                "case 1u: { return textureSampleCompareLevel(lit_sun1, lit_compare, uv, z); }\n"
                "default: { return 1.0; }\n}\n}\nconst LIT_CASCADES: u32 = 2u;\n");
    kept(out, root, "3d/src/shadow.wgsl");
    kept(out, root, "3d/src/pane.wgsl");
    append(out, "@fragment\nfn lit_blended_sun(in: LitOut, @builtin(front_facing) front: bool) "
                "-> @location(0) vec4f {\nreturn lit_pane(in, lit_shade(in, front, lit_shadow(in, front)));\n}\n");
    kept(out, root, "3d/src/dither_depth.wgsl");
    replace(out, "FX_OVER", "in.over");
}

static void models_and_lamps(struct writer *out, const char *root) {
    byte(out, 0);
    const char *begin = strstr((char *)out->data, "@vertex\nfn lit_vertex");
    const char *end = begin ? strstr(begin, "\nfn lit_det") : nullptr;
    if (!end)
        stop("Missing lit vertex body");
    --out->size;
    struct writer vertex = {};
    raw(&vertex, begin, end - begin);
    replace(&vertex, "lit_vertex", "model_vertex");
    replace(&vertex, "@builtin(instance_index)", "@location(3) uv: vec2f, @builtin(instance_index)");
    replace(&vertex, "out.material = record.payload;",
            "out.material = record.word0;\n"
            "    out.over = select(0u, record.payload, (record.word1 & 0x80000000u) != 0u);\n    out.uv = uv;");
    replace(out, "@location(3) @interpolate(flat) material: u32,",
            "@location(3) @interpolate(flat) material: u32,\n"
            "    @location(4) uv: vec2f,\n    @location(5) @interpolate(flat) over: u32,");
    replace(out, "let m = lit_payloads[in.material].v;", "let m = model_surface(in);");
    replace(out, "let base = m[0].rgb * in.colour.rgb;", "let base = m[0].rgb * in.colour.rgb * model_picture(in).rgb;");
    replace(out, "let n = lit_normal(in, front);", "let n = model_normal(in, front, m[5].x, m[6].x);");
    replace(out, "c += ambient * l[4].w;", "c += ambient * l[4].w * m[5].w;");
    replace(out, "lit_payloads[in.material].v[0].a", "model_material(in)[0].a * model_picture(in).a");
    raw(out, vertex.data, vertex.size);
    replace(&vertex, "model_vertex", "model_missing_vertex");
    replace(&vertex, "out.material = record.word0;", "out.material = 1u;");
    replace(&vertex, "out.over = select(0u, record.payload, (record.word1 & 0x80000000u) != 0u);", "out.over = 0u;");
    raw(out, vertex.data, vertex.size);
    free(vertex.data);
    kept(out, root, "3d/src/model.wgsl");
    kept(out, root, "3d/src/model_sampling.wgsl");
    kept(out, root, "3d/src/clusters.wgsl");
    replace(out, "var c = m[1].rgb;", "var c = m[1].rgb + lit_local(in, n, v, base, metallic, alpha);");
}

static void effects(struct writer *out, const char *root) {
    append(out, "\nconst LIT_ATMO: u32 = 236u;\n");
    kept(out, root, "3d/src/effects.wgsl");
    const char *world = "out.world = exact_world(pose, at);\nout.position = exact_clip(out.world);";
    patch(out, world, "out.world = fx_solid_world(pose, at, record.payload);\nout.position = exact_clip(out.world);", true);
    patch(out, world, "let fx_over = select(0u, record.payload, (record.word1 & 0x80000000u) != 0u);\n"
                      "out.world = fx_model_world(pose, at, fx_over);\n"
                      "out.position = select(exact_clip(out.world), vec4f(0.0, 0.0, 0.0, 1.0), fx_model_culled(pose, fx_over));", true);
    replace(out, "let base = m[0].rgb", "var base = m[0].rgb");
    replace(out, "let metallic = m[1].w;", "var metallic = m[1].w;");
    replace(out, "let rough = clamp(m[2].x, 0.045, 1.0);", "var rough = clamp(m[2].x, 0.045, 1.0);");
    replace(out, "let alpha = rough * rough;", "");
    replace(out, "let n = model_normal(in, front, m[5].x, m[6].x);",
            "let fx_n_geom = model_normal(in, front, m[5].x, m[6].x);\n"
            "    if (fx_dither_discard(in)) { discard; }\n"
            "    let fx_s = fx_eval_surface(in.world, fx_n_geom, m[2].w, m[6], m[7], base, m[1].rgb, metallic, rough, in.over);\n"
            "    base = fx_s.base;\n    metallic = fx_s.metallic;\n    rough = clamp(fx_s.roughness, 0.045, 1.0);\n"
            "    let alpha = rough * rough;\n    let n = fx_s.normal;");
    replace(out, "let ab = lit_env(rough, nv);",
            "let ab = lit_env(rough, nv);\n    let fx_glossy = glossy + fx_sky_clouds(r) * (1.0 - rough);");
    replace(out, "let ambient = diffuse + glossy * (f0 * ab.x + ab.y);",
            "let ambient = diffuse + fx_glossy * (f0 * ab.x + ab.y);");
    replace(out, "c = mix(c, l[5].rgb, 1.0 - exp(-optical));",
            "c += (fx_s.emissive - m[1].rgb) + fx_clearcoat_and_rim(n, v, nv, sun, fx_s.clearcoat, fx_s.rim);\n"
            "c = mix(c, l[5].rgb, fx_fog_factor(optical, far));");
    replace(out, "var c = lit_sky(d);", "var c = lit_sky(d) + fx_sky_dusk(d) + fx_sky_clouds(d);");
}

char *plant_solids(const char *root) {
    struct writer out = {};
    kept(&out, root, "3d/src/lit.wgsl");
    shadows_and_panes(&out, root);
    models_and_lamps(&out, root);
    effects(&out, root);
    return assembled(out, true);
}

static void post_stage(struct writer *out, unsigned number, unsigned effect) {
    append(out, "\n@fragment fn post_fragment_");
    byte(out, '0' + number);
    append(out, "(in: PostVertex) -> @location(0) vec4f {\n"
                "    let at = in.position;\n"
                "    let id = in.payload;\n"
                "    let stepped = post_payloads[id].stepped;\n"
                "    let values = array<vec4f, 8>(post_value(id, stepped.x, 0u), post_value(id, stepped.x, 1u),\n"
                "        post_value(id, stepped.x, 2u), post_value(id, stepped.x, 3u), post_value(id, stepped.x, 4u),\n"
                "        post_value(id, stepped.x, 5u), post_value(id, stepped.x, 6u), post_value(id, stepped.x, 7u));\n"
                "    let pixel = vec2i(at.xy);\n");
    if (number == effect) {
        append(out, "    let limit = vec2i(exact_globals.viewport) - vec2i(1);\n"
                    "    let centre = textureLoad(post_depth, clamp(pixel, vec2i(0), limit), 0);\n"
                    "    let offset = vec2i(i32(max(values[0].x, 1.0)), 0);\n"
                    "    let left = textureLoad(post_depth, clamp(pixel - offset, vec2i(0), limit), 0);\n"
                    "    let right = textureLoad(post_depth, clamp(pixel + offset, vec2i(0), limit), 0);\n"
                    "    let up = textureLoad(post_depth, clamp(pixel - offset.yx, vec2i(0), limit), 0);\n"
                    "    let down = textureLoad(post_depth, clamp(pixel + offset.yx, vec2i(0), limit), 0);\n"
                    "    let edge = max(max(abs(centre - left), abs(centre - right)), max(abs(centre - up), abs(centre - down)));\n");
    } else {
        append(out, "let centre = 0.0; let left = 0.0; let right = 0.0; let edge = 0.0;");
    }
    append(out, "    let sampled = textureLoad(post_colour, pixel, 0);\n"
                "    let linear = select(sampled, vec4f(post_srgb_to_linear(sampled.rgb), sampled.a), stepped.y != 0u);\n"
                "    let effected = post_");
    byte(out, '0' + effect);
    append(out, "_effect(linear, vec4f(centre, left, right, edge), exact_globals.viewport, at.xy / exact_globals.viewport, values);\n"
                "    return select(effected, vec4f(post_linear_to_srgb(effected.rgb), effected.a), stepped.z != 0u);\n}\n");
}

static void check_snippet(const char *snippet, unsigned index) {
    static const uint32_t words[] = {PLANT_POST_WORDS};
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (const char *p = snippet; *p; ++p)
        h = (h ^ (uint8_t)*p) * UINT64_C(0x100000001b3);
    if ((uint32_t)h != words[6 + 4 * index] || h >> 32 != words[7 + 4 * index])
        stop("Plant Life post effect selection changed");
}

static void include(struct writer *out, const char *root, const char *path) {
    char *part = plant_file(root, path);
    append(out, part);
    free(part);
}

char *plant_post(const char *root) {
    struct writer out = {};
    include(&out, root, "post/src/post.wgsl");
    append(&out, "@group(2) @binding(2) var post_extra_0: texture_2d<f32>;\n");
    char *builtins = plant_file(root, "post/src/builtins.rs");
    const char *next = builtins;
    for (unsigned i = 0; i < 4; ++i) {
        char *begin = strstr(next, "r#\"fn effect(");
        char *end = begin ? strstr(begin, "\"#") : nullptr;
        if (!end)
            stop("Missing built-in WGSL effect");
        *end = 0;
        check_snippet(begin + 3, i);
        // These four snippets each declare just one module-level function.
        append(&out, "fn post_");
        byte(&out, '0' + i);
        byte(&out, '_');
        append(&out, begin + 6);
        post_stage(&out, i, i);
        next = end + 2;
    }
    free(builtins);
    include(&out, root, "post/src/world.wgsl");
    include(&out, root, "post/src/bilateral.wgsl");
    for (unsigned i = 0; i < 3; ++i)
        post_stage(&out, 6 + i, i);
    char *ao = plant_file(root, "post/src/ao.wgsl");
    char *bloom = plant_file(root, "post/src/bloom.wgsl");
    check_snippet(ao, 4);
    check_snippet(bloom, 5);
    append(&out, ao);
    append(&out, bloom);
    free(ao);
    free(bloom);
    return assembled(out, false);
}
