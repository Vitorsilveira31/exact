// contract/cli/src/manifest.rs (largest_png) and apple/stamp/src/icons.rs (icns).
#include "macos.h"
#include "../base/command.h"

static bool largest_png(struct slice app, const struct json *manifest, struct u8_list *best,
                        struct slice *error) {
    struct json icons = json_member(manifest, TEXT("icons"));
    if (icons.kind != JSON_ARRAY)
        return true;
    bool preferred = false;
    EACH (icon, icons.array) {
        struct json src = json_member(icon, TEXT("src"));
        if (src.kind != JSON_STRING || !slice_ends(slice_ascii_lower(src.string), TEXT(".png")))
            continue;
        struct json purpose = json_member(icon, TEXT("purpose"));
        struct slice_list serves =
            slice_split_whitespace(purpose.kind == JSON_STRING ? purpose.string : TEXT("any"));
        bool any = slice_list_has(serves, TEXT("any"));
        if (!any && !slice_list_has(serves, TEXT("maskable")))
            continue;
        struct slice relative = src.string, root, path;
        slice_strip_prefix(relative, TEXT("/"), &relative);
        struct file_error e;
        if (!path_canonical(app, &root, &e) || !path_canonical(path_join(app, relative), &path, &e)) {
            *error = format("app.json: the icon {:?} cannot be read: {}", src.string, e.text);
            return false;
        }
        if (!path_starts_with(path, root)) {
            *error = format("app.json: the icon {:?} is outside the app's folder", src.string);
            return false;
        }
        struct u8_list bytes;
        if (!file_read(path, &bytes, &e)) {
            *error = format("app.json: the icon {:?} cannot be read: {}", src.string, e.text);
            return false;
        }
        if (bytes.count < 20 || memcmp(bytes.at, "\x89PNG\r\n\x1a\n", 8)) {
            *error = format("app.json: the icon {:?} is not a PNG", src.string);
            return false;
        }
        // IHDR stores width most significant byte first. Ties keep the first declaration.
        if (!best->count || (any && !preferred)
            || (any == preferred && memcmp(bytes.at + 16, best->at + 16, 4) > 0)) {
            *best = bytes;
            preferred = any;
        }
    }
    return true;
}

enum { icon_side = 1024 };
struct sample {
    uint32_t index[4];
    float weight[4];
    bool inside;
};

// The four cubic weights use B = C = 1/3. An untranslated pixel center keeps the exact input.
static float inner(float t) {
    return ((-21.f / 18 * t + 27.f / 18) * t + 9.f / 18) * t + 1.f / 18;
}

static float outer(float t) {
    return t * t * (7.f / 18 * t - 6.f / 18);
}

static struct sample *axis(uint32_t length, float scale) {
    float inset = (icon_side - length * scale) / 2;
    struct sample *samples = allocate(icon_side * sizeof *samples);
    for (uint32_t i = 0; i < icon_side; ++i) {
        float center = (i + 0.5f - inset) / scale;
        if (center < 0 || center >= length)
            continue;
        if (scale == 1) {
            samples[i] = (struct sample){.index = {(uint32_t)center}, .weight = {1}, .inside = true};
            continue;
        }
        float t = center + 0.5f - floorf(center + 0.5f);
        samples[i] =
            (struct sample){.weight = {outer(1 - t), inner(1 - t), inner(t), outer(t)}, .inside = true};
        for (uint32_t j = 0; j < 4; ++j) {
            float at = center - 1.5f + j;
            samples[i].index[j] = at < 0 ? 0 : at >= length ? length - 1 : (uint32_t)at;
        }
    }
    return samples;
}

static uint8_t rounded(float value) {
    return value <= 0 ? 0 : value >= 255 ? 255 : (uint8_t)(value + 0.5f);
}

// Interpolate premultiplied channels so transparent pixels never color their neighbors.
static struct u8_list scaled_png(const struct png_picture *source) {
    uint32_t width = source->width, height = source->height;
    float scale = (float)icon_side / (width > height ? width : height);
    const struct sample *xs = axis(width, scale), *ys = axis(height, scale);
    bool gray = source->colors == PNG_GRAY || source->colors == PNG_GRAY_ALPHA;
    bool alpha = source->colors == PNG_GRAY_ALPHA || source->colors == PNG_RGBA;
    uint32_t channels = (gray ? 1 : 3) + alpha;
    uint32_t size = 4 * icon_side * icon_side;
    struct png_picture output = {.width = icon_side,
                                 .height = icon_side,
                                 .colors = PNG_RGBA,
                                 .bit_depth = 8,
                                 .pixels = {allocate(size), size, size}};
    for (uint32_t y = 0; y < icon_side; ++y)
        for (uint32_t x = 0; x < icon_side; ++x) {
            if (!ys[y].inside || !xs[x].inside)
                continue;
            float rgba[4] = {};
            for (uint32_t j = 0; j < 4; ++j)
                for (uint32_t i = 0; i < 4; ++i) {
                    float weight = ys[y].weight[j] * xs[x].weight[i];
                    if (!weight)
                        continue;
                    uint32_t pixel = ys[y].index[j] * width + xs[x].index[i];
                    const uint8_t *color = source->pixels.at + pixel * channels;
                    uint32_t a = alpha ? color[channels - 1] : 255;
                    for (uint32_t k = 0; k < 3; ++k)
                        rgba[k] += weight * ((color[gray ? 0 : k] * a + 127) / 255);
                    rgba[3] += weight * a;
                }
            uint8_t *out = output.pixels.at + 4 * (y * icon_side + x);
            out[3] = rounded(rgba[3]);
            for (uint32_t k = 0; k < 3; ++k) {
                uint8_t c = rounded(rgba[k]);
                out[k] = !out[3] ? 0 : c >= out[3] ? 255 : (uint8_t)(c * 255.0 / out[3] + 0.5);
            }
        }
    return png_write(&output, PNG_BALANCED, PNG_ADAPTIVE);
}

bool macos_app_icon(struct slice app, const struct json *manifest, struct u8_list *out, struct slice *error) {
    struct u8_list png = {};
    TRY(largest_png(app, manifest, &png, error));
    if (!png.count) {
        *out = png;
        return true;
    }
    struct png_picture source;
    if (!png_read(text_of_bytes(png), PNG_TO_COLOR8, 0, &source, error)) {
        *error = format("app.json icons: {}", *error);
        return false;
    }
    struct u8_list picture = scaled_png(&source);
    if (!picture.count) {
        *error = TEXT("app.json icons: cannot encode the resized PNG");
        return false;
    }
    uint32_t size = picture.count + 16;
    uint8_t *bytes = allocate(size);
    memcpy(bytes, "icns", 4);
    memcpy(bytes + 8, "ic10", 4);
    for (uint32_t i = 0; i < 4; ++i) {
        bytes[7 - i] = (uint8_t)(size >> (8 * i));
        bytes[15 - i] = (uint8_t)((size - 8) >> (8 * i));
    }
    memcpy(bytes + 16, picture.at, picture.count);
    *out = (struct u8_list){bytes, size, size};
    return true;
}
