// exact-scene/out/shadow.rs
#include "../scene.h"

static const uint8_t SHADOW_MAGIC_1[] = {69, 88, 83, 72};
// shadow.rs:4-4
const struct u8_list SHADOW_MAGIC = {(void *)SHADOW_MAGIC_1, 4, 0};

static void shadow_push_u32_le(struct u8_list *out, uint32_t n);

// shadow.rs:27-49
struct slice shadow_encode_base64(struct u8_list bytes) {
    static const char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    struct builder out = {};
    for (uint32_t i = 0; i < bytes.count; i += 3) {
        uint32_t left = bytes.count - i;
        uint32_t b1 = left > 1 ? bytes.at[i + 1] : 0;
        uint32_t b2 = left > 2 ? bytes.at[i + 2] : 0;
        uint32_t n = ((uint32_t)bytes.at[i] << 16) | (b1 << 8) | b2;
        put_byte(&out, TABLE[(n >> 18) & 0x3f]);
        put_byte(&out, TABLE[(n >> 12) & 0x3f]);
        put_byte(&out, left > 1 ? TABLE[(n >> 6) & 0x3f] : '=');
        put_byte(&out, left > 2 ? TABLE[n & 0x3f] : '=');
    }
    return built(&out);
}

// shadow.rs:99-104
bool shadow_valid_layers(struct scene_shadow_shadow_layer_list layers) {
    uint32_t drops = 0, glyphs = 0;
    bool misplaced = false;
    EACH (layer, layers) {
        drops += layer->drop;
        glyphs += layer->glyph;
        misplaced |= (layer->drop && layer->inset) || (layer->glyph && !layer->drop);
    }
    return glyphs <= 1 && drops <= SHADOW_MAX_LAYERS + glyphs && layers.count - drops <= SHADOW_MAX_LAYERS
           && !misplaced;
}

// Little-endian, as `to_le_bytes`.
static void shadow_push_u32_le(struct u8_list *out, uint32_t n) {
    for (uint32_t shift = 0; shift < 32; shift += 8)
        PUSH(out, (uint8_t)(n >> shift));
}

// shadow.rs:106-133
bool shadow_encode_bytes(struct scene_shadow_shadow_layer_list layers, struct u8_list *out,
                         struct slice *error) {
    if (layers.count == 0 || layers.count > SHADOW_MAX_LAYERS + MAX_DROPS) {
        *error = TEXT("invalid shadow layer count");
        return false;
    }
    if (!shadow_valid_layers(layers)) {
        *error = TEXT("invalid shadow layers");
        return false;
    }
    struct u8_list bytes = {};
    EXTEND(&bytes, SHADOW_MAGIC);
    PUSH(&bytes, SHADOW_VERSION);
    PUSH(&bytes, (uint8_t)layers.count);
    EACH (layer, layers) {
        uint8_t flags = layer->glyph   ? SHADOW_FLAG_GLYPH
                        : layer->drop  ? SHADOW_FLAG_DROP
                        : layer->inset ? SHADOW_FLAG_INSET
                                       : 0;
        float x = isfinite(layer->offset_x) ? layer->offset_x : 0.0f;
        float y = isfinite(layer->offset_y) ? layer->offset_y : 0.0f;
        float blur = isfinite(layer->blur) ? fmaxf(layer->blur, 0.0f) : 0.0f;
        float spread = isfinite(layer->spread) ? layer->spread : 0.0f;
        PUSH(&bytes, flags);
        shadow_push_u32_le(&bytes, float_bits(x));
        shadow_push_u32_le(&bytes, float_bits(y));
        shadow_push_u32_le(&bytes, float_bits(blur));
        shadow_push_u32_le(&bytes, float_bits(spread));
        shadow_push_u32_le(&bytes, layer->light_rgba);
        shadow_push_u32_le(&bytes, layer->dark_rgba);
    }
    *out = bytes;
    return true;
}

// shadow.rs:135-137
bool shadow_encode_base64_wire(struct scene_shadow_shadow_layer_list layers, struct slice *out,
                               struct slice *error) {
    struct u8_list bytes = {};
    TRY(shadow_encode_bytes(layers, &bytes, error));
    *out = shadow_encode_base64(bytes);
    return true;
}
