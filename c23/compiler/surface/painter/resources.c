// gpu/painter/src/resources.rs. Each resource kind has its own handle space.
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM
#include "resources.h"

#if EXACT_WORLD_VECTOR_SWARM
#define WORLD_SHADER(suffix) GAME_TEXT("vector-swarm." suffix)
#else
#define WORLD_SHADER(suffix) GAME_TEXT("chronobounce." suffix)
#endif

#define EMIT(...)                                                                                            \
    do {                                                                                                     \
        if (!game_frame_push(f, (struct game_command){__VA_ARGS__}))                                         \
            return false;                                                                                    \
    } while (0)
#define REQUIRE(ok)                                                                                          \
    do {                                                                                                     \
        if (!(ok))                                                                                           \
            return false;                                                                                    \
    } while (0)

enum {
    GLYPH = PAINT_BASE + 2,
    BLUR = PAINT_BASE + 3,
    BLUR_VERTICAL = PAINT_BASE + 4,
    GLYPH_ALPHA_VIEW = PAINT_BASE + 2,
    GLYPH_COLOR_VIEW,
    VIEWPORT = PAINT_BASE + 1,
};

static bool shader(struct game_frame *f, uint32_t module, struct game_text name) {
    const uint32_t word = 1;
    EMIT(.op = GAME_CREATE_BAKED_SHADER_MODULE, .handle = module, .shader = {name, &word, 1});
    return true;
}

static bool texture(struct game_frame *f, uint32_t handle, uint32_t w, uint32_t h, enum game_format format,
                    uint32_t use) {
    EMIT(.op = GAME_CREATE_TEXTURE, .handle = handle, .texture = {w, h, format, use, 1, 0});
    return true;
}

static bool layout(struct game_frame *f, uint32_t handle, uint32_t count, enum game_stage stage) {
    const struct game_binding_layout entries[] = {
        {0, stage, GAME_UNIFORM},
        {1, GAME_FRAGMENT, GAME_TEXTURE_SAMPLE},
        {2, GAME_FRAGMENT, GAME_TEXTURE_SAMPLE},
        {3, GAME_FRAGMENT, GAME_TEXTURE_SAMPLE},
    };
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = handle, .group_layout = {entries, count});
    EMIT(.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = handle, .pipeline_layout = {&handle, 1});
    return true;
}

static bool pipeline(struct game_frame *f, uint32_t handle, uint32_t group, uint32_t module,
                     struct game_text vertex, struct game_text fragment, bool instances) {
    const struct game_attribute attrs[] = {
        {GAME_FLOAT32X4, 0, 0},
        {GAME_UINT32, 16, 1},
        {GAME_FLOAT32X4, 20, 2},
    };
    const struct game_vertex_layout vertices = {PAINT_INSTANCE_BYTES, true, attrs, 3};
    const struct game_blend_component over = {GAME_ONE, GAME_ONE_MINUS_SRC_ALPHA, 0};
    EMIT(.op = GAME_CREATE_RENDER_PIPELINE, .handle = handle,
         .pipeline = {
             .layout = group,
             .shader = module,
             .vertex = vertex,
             .fragment = fragment,
             .vertices = instances ? &vertices : nullptr,
             .vertex_count = instances,
             .format = f->format,
             .blend = instances,
             .color = over,
             .alpha = over,
             .write_mask = 15,
             .topology = GAME_TRIANGLE_LIST,
             .samples = 1,
         });
    return true;
}

static bool atlas_groups(struct game_frame *f, bool glyph) {
    uint32_t handle = glyph ? GLYPH : PAINT_BASE;
    uint32_t base = glyph ? PAINT_GLYPH_GROUP_BASE : PAINT_BASE;
    uint32_t count = glyph ? 3 : 2;
    REQUIRE(layout(f, handle, count, GAME_VERTEX));
    for (uint32_t slot = 0; slot < 2; ++slot) {
        const struct game_binding entries[] = {
            {0, GAME_BUFFER, VIEWPORT, slot * 256, 16},
            {1, GAME_TEXTURE_VIEW, glyph ? GLYPH_ALPHA_VIEW : PAINT_BASE, 0, 0},
            {2, GAME_TEXTURE_VIEW, GLYPH_COLOR_VIEW, 0, 0},
        };
        EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = base + slot, .group = {handle, entries, count});
    }
    return true;
}

bool painter_setup(struct game_frame *f) {
    REQUIRE(shader(f, PAINT_BASE, WORLD_SHADER("painter")));
    REQUIRE(texture(f, PAINT_BASE, PAINT_ATLAS_DIM, PAINT_ATLAS_DIM, GAME_R8_UNORM,
                    GAME_TEXTURE_BINDING | GAME_COPY_DST));
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = PAINT_BASE, .texture_view = PAINT_BASE);
    EMIT(.op = GAME_CREATE_BUFFER, .handle = PAINT_BASE,
         .buffer = {PAINT_VERTEX_BYTES, GAME_VERTEX_BUFFER | GAME_COPY_DST});
    EMIT(.op = GAME_CREATE_BUFFER, .handle = VIEWPORT, .buffer = {512, GAME_UNIFORM_BUFFER | GAME_COPY_DST});
    REQUIRE(atlas_groups(f, false));
    return pipeline(f, PAINT_BASE, PAINT_BASE, PAINT_BASE, GAME_TEXT("vs_main"), GAME_TEXT("fs_main"), true);
}

bool painter_setup_glyphs(struct game_frame *f) {
    REQUIRE(shader(f, GLYPH, WORLD_SHADER("glyph")));
    uint32_t use = GAME_TEXTURE_BINDING | GAME_COPY_DST;
    REQUIRE(texture(f, PAINT_GLYPH_ALPHA_TEXTURE, PAINT_GLYPH_DIM, PAINT_GLYPH_DIM, GAME_R8_UNORM, use));
    REQUIRE(texture(f, PAINT_GLYPH_COLOR_TEXTURE, PAINT_GLYPH_DIM, PAINT_GLYPH_DIM, GAME_RGBA8_UNORM, use));
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = GLYPH_ALPHA_VIEW,
         .texture_view = PAINT_GLYPH_ALPHA_TEXTURE);
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = GLYPH_COLOR_VIEW,
         .texture_view = PAINT_GLYPH_COLOR_TEXTURE);
    REQUIRE(atlas_groups(f, true));
    REQUIRE(pipeline(f, PAINT_GLYPH_ALPHA_PIPELINE, GLYPH, GLYPH, GAME_TEXT("vs_glyph"),
                     GAME_TEXT("fs_glyph_alpha"), true));
    return pipeline(f, PAINT_GLYPH_COLOR_PIPELINE, GLYPH, GLYPH, GAME_TEXT("vs_glyph"),
                    GAME_TEXT("fs_glyph_color"), true);
}

bool painter_setup_blur(struct game_frame *f) {
    REQUIRE(shader(f, BLUR, WORLD_SHADER("blur")));
    uint32_t use = GAME_TEXTURE_BINDING | GAME_RENDER_ATTACHMENT | GAME_COPY_DST;
    uint32_t halo = GAME_COPY_SRC | GAME_COPY_DST;
    REQUIRE(texture(f, PAINT_BLUR_TEX_A, 128, 128, f->format, use | GAME_COPY_SRC));
    REQUIRE(texture(f, PAINT_BLUR_TEX_B, 128, 128, f->format, use));
    REQUIRE(texture(f, PAINT_BLUR_ROW_HALO, 1024, 32, f->format, halo));
    REQUIRE(texture(f, PAINT_BLUR_COL_HALO, 32, 128, f->format, halo));
    REQUIRE(texture(f, PAINT_BLUR_STRIPE_HALO, 32, 1152, f->format, halo));
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = PAINT_BLUR_VIEW_A, .texture_view = PAINT_BLUR_TEX_A);
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = PAINT_BLUR_VIEW_B, .texture_view = PAINT_BLUR_TEX_B);
    EMIT(.op = GAME_CREATE_BUFFER, .handle = PAINT_BLUR_UNIFORM_BUFFER,
         .buffer = {4 * PAINT_BLUR_TILES * 256, GAME_UNIFORM_BUFFER | GAME_COPY_DST});
    REQUIRE(layout(f, BLUR, 2, GAME_VERTEX_FRAGMENT));
    REQUIRE(layout(f, BLUR_VERTICAL, 4, GAME_VERTEX_FRAGMENT));
    // Two in-flight frames, each with a horizontal and vertical uniform for each of the blur tiles.
    for (uint32_t index = 0; index < 4 * PAINT_BLUR_TILES; ++index) {
        bool vertical = (index & 1) != 0;
        const struct game_binding entries[] = {
            {0, GAME_BUFFER, PAINT_BLUR_UNIFORM_BUFFER, index * 256, 256},
            {1, GAME_TEXTURE_VIEW, vertical ? PAINT_BLUR_VIEW_B : PAINT_BLUR_VIEW_A, 0, 0},
            {2, GAME_TEXTURE_VIEW, PAINT_BLUR_VIEW_A, 0, 0},
            {3, GAME_TEXTURE_VIEW, PAINT_BASE, 0, 0},
        };
        EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = PAINT_BLUR_GROUP_BASE + index,
             .group = {vertical ? BLUR_VERTICAL : BLUR, entries, vertical ? 4u : 2u});
    }
    REQUIRE(
        pipeline(f, PAINT_BLUR_H_PIPELINE, BLUR, BLUR, GAME_TEXT("vs_blur"), GAME_TEXT("fs_blur_h"), false));
    return pipeline(f, PAINT_BLUR_V_PIPELINE, BLUR_VERTICAL, BLUR, GAME_TEXT("vs_blur"),
                    GAME_TEXT("fs_blur_v"), false);
}
#endif
