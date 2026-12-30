// game/asset-bake/src/gltf.rs
#include "glb.h"
#include <stdlib.h>

static struct slice picture_path(const char *model, struct slice uri) {
    struct builder decoded = {};
    for (uint32_t i = 0; i < uri.length; i++) {
        uint8_t c = uri.at[i];
        if (c == '%') {
            if (uri.length - i < 3) stop("truncated URI escape");
            int a = hex_digit(uri.at[i + 1]);
            int b = hex_digit(uri.at[i + 2]);
            if (a < 0 || b < 0) stop("invalid URI escape");
            c = a * 16 + b;
            i += 2;
        }
        if ((!decoded.length && c == '/') || !c || c == ':' || c == '\\' || c == '?' || c == '#')
            stop("picture URI must be a relative PNG path");
        put_byte(&decoded, c);
    }
    if (!valid_utf8(decoded.at, decoded.length)) stop("invalid picture URI");
    struct builder path = {};
    const char *slash = strrchr(model, '/');
    if (slash) put(&path, (struct slice){model, (uint32_t)(slash - model)});
    struct slice_list parts = slice_split(built(&decoded), TEXT("/"));
    EACH (p, parts) {
        if (!p->length || slice_is(*p, ".")) continue;
        if (slice_is(*p, "..")) {
            if (!path.length) stop("picture URI escapes assets");
            while (path.length && path.at[path.length - 1] != '/') path.length--;
            if (path.length) path.length--;
            path.at[path.length] = 0;
        } else {
            if (path.length) put_byte(&path, '/');
            put(&path, *p);
        }
    }
    if (path.length < 4 || path.at[path.length - 4] != '.' ||
        ascii_lower(path.at[path.length - 3]) != 'p' || ascii_lower(path.at[path.length - 2]) != 'n' ||
        ascii_lower(path.at[path.length - 1]) != 'g')
        stop("picture is not a PNG, export a PNG beside the model");
    return built(&path);
}

static uint32_t append_picture(struct baked_model *out, struct slice path, bool srgb) {
    for (size_t i = 0; i < out->count; i++)
        if (out->pictures[i].srgb == srgb && slice_is(path, out->pictures[i].path))
            return (uint32_t)i;
    char *name = malloc(path.length + 1);
    if (!name) stop("cannot allocate picture name");
    memcpy(name, path.at, path.length + 1);
    out->pictures[out->count] = (struct baked_picture){name, srgb};
    return (uint32_t)out->count++;
}

static uint32_t wrap(struct json sampler, const char *key) {
    switch (integer_or(field(sampler, key), 10497)) {
    case 33071: return 0;
    case 10497: return 1;
    case 33648: return 2;
    default: stop("invalid sampler addressing");
    }
}

static void texture_slot(struct json root, const char *path, struct baked_model *out, struct json info,
                         unsigned slot, uint32_t result[2]) {
    result[0] = GAME_MODEL_NONE;
    if (absent(info)) return;
    if (integer_or(field(info, "texCoord"), 0)) stop("only TEXCOORD_0 is supported");
    struct json texture = element(field(root, "textures"), integer(field(info, "index")));
    struct json image = element(field(root, "images"), integer(field(texture, "source")));
    struct json uri = field(image, "uri");
    if (absent(uri) && !absent(field(image, "bufferView")))
        stop("re-export the model with a relative PNG URI for the embedded image");
    struct slice name = picture_path(path, string_value(uri));
    result[0] = append_picture(out, name, slot == 0 || slot == 3);
    struct json sampler = field(texture, "sampler");
    if (!absent(sampler)) sampler = element(field(root, "samplers"), integer(sampler));
    if (integer_or(field(sampler, "magFilter"), 9729) != 9729 ||
        integer_or(field(sampler, "minFilter"), 9987) != 9987)
        stop("export sampler magFilter LINEAR (9729) and minFilter LINEAR_MIPMAP_LINEAR (9987)");
    result[1] = wrap(sampler, "wrapS") | wrap(sampler, "wrapT") << 2;
}

static bool needs_default(struct json root) {
    struct json_list meshes = items(field(root, "meshes"));
    EACH (mesh, meshes) {
        struct json_list primitives = items(field(*mesh, "primitives"));
        EACH (primitive, primitives)
            if (absent(field(*primitive, "material"))) return true;
    }
    return false;
}

static uint32_t alpha_flags(struct json row) {
    struct json mode = field(row, "alphaMode");
    if (absent(mode)) return 0;
    struct slice name = string_value(mode);
    if (slice_is(name, "OPAQUE")) return 0;
    if (slice_is(name, "MASK")) return 1;
    if (slice_is(name, "BLEND")) return 2;
    stop("invalid alpha mode");
}

void glb_materials(struct json root, const char *path, struct game_model_data *model, struct baked_model *out) {
    struct json_list rows = optional_items(field(root, "materials"));
    if (rows.count >= 65535) stop("too many materials");
    uint32_t count = rows.count + needs_default(root);
    if (!count) stop("model has no material or primitive");
    model->counts[3] = count;
    model->materials = allocate(count * sizeof *model->materials);
    out->pictures = calloc(count * 5, sizeof *out->pictures);
    if (!out->pictures) stop("cannot allocate model pictures");
    for (uint32_t i = 0; i < count; i++) {
        struct json row = i < rows.count ? rows.at[i] : json_null();
        struct json pbr = field(row, "pbrMetallicRoughness");
        struct json slots[] = {
            field(pbr, "baseColorTexture"), field(row, "normalTexture"), field(pbr, "metallicRoughnessTexture"),
            field(row, "emissiveTexture"), field(row, "occlusionTexture"),
        };
        struct game_model_material *m = &model->materials[i];
        *m = (struct game_model_material){
            .base = {1, 1, 1, 1},
            .metallic = scalar_or(field(pbr, "metallicFactor"), 1),
            .roughness = scalar_or(field(pbr, "roughnessFactor"), 1),
            .cutoff = scalar_or(field(row, "alphaCutoff"), 0.5f),
            .flags = alpha_flags(row) | (uint32_t)flag_value(field(row, "doubleSided")) << 2,
            .normal_scale = scalar_or(field(slots[1], "scale"), 1),
            .occlusion_strength = scalar_or(field(slots[4], "strength"), 1),
        };
        floats(field(pbr, "baseColorFactor"), m->base, 4);
        floats(field(row, "emissiveFactor"), m->emissive, 3);
        for (unsigned slot = 0; slot < 5; slot++)
            texture_slot(root, path, out, slots[slot], slot, m->pictures[slot]);
    }
    model->counts[5] = (uint32_t)out->count;
    model->pictures = allocate(out->count * sizeof *model->pictures);
    for (size_t i = 0; i < out->count; i++) {
        struct builder name = {};
        put_text(&name, out->pictures[i].path);
        put_text(&name, out->pictures[i].srgb ? "#colour" : "#data");
        model->pictures[i] = game_asset_hash((const uint8_t *)name.at, name.length);
    }
}
