// contract/lower/src/sounds.rs
#include "lower.h"

#define LONGEST_SECONDS 10.0
#define CONVERT                                                                                              \
    TEXT("convert it: `afconvert -f WAVE -d LEI16 in.m4a out.wav`, or `ffmpeg -i in.mp3 -c:a pcm_s16le "     \
         "out.wav`")

// A `fmt ` chunk's fields, as the `data` chunk reads them.
struct sounds_format {
    uint16_t code, channels;
    uint32_t rate;
    uint16_t block, bits;
};

static struct slice sounds_bytes(struct u8_list bytes, size_t at, size_t length) {
    return (struct slice){(const char *)bytes.at + at, length};
}

static uint16_t sounds_u16_at(struct u8_list bytes, size_t at) {
    return (uint16_t)(bytes.at[at] | bytes.at[at + 1] << 8);
}

static uint32_t sounds_u32_at(struct u8_list bytes, size_t at) {
    return (uint32_t)sounds_u16_at(bytes, at) | (uint32_t)sounds_u16_at(bytes, at + 2) << 16;
}

// Whether a source leaves the app directory: an absolute path, or one with a root, a prefix or `..`.
static bool sounds_leaves(struct slice source) {
    if (path_is_absolute(source))
        return true;
    EACH (part, path_components(source))
        if (part->kind == PATH_ROOT || part->kind == PATH_PREFIX || part->kind == PATH_PARENT)
            return true;
    return false;
}

// Fails with the unreadable-source error, `why` being the reason.
static bool sounds_unreadable(struct slice source, struct slice why, struct syntax_span span,
                              struct lower_error *error) {
    return error_err(TEXT("lower-sound-unreadable"),
                     format("sound source `{}` is unreadable: {}", source, why), span, error);
}

// sounds.rs:25-83
bool lower_lowerer_declare_sounds(struct lower_lowerer *self, const struct ast_file *file,
                                  struct slice_option asset_root, struct lower_error *error) {
    if (!file->sounds.count)
        return true;
    const struct sound_decl *first = &file->sounds.at[0];
    if (!asset_root.some)
        return error_err(
            TEXT("lower-sound-path"),
            TEXT("a sound source is relative to its app directory; compile this source with `compile_path`"),
            first->span, error);
    struct slice root = {};
    struct file_error failure = {};
    if (!path_canonical(asset_root.value, &root, &failure))
        return error_err(TEXT("lower-sound-unreadable"),
                         format("sound asset root `{}` is unreadable: {}", asset_root.value, failure.text),
                         first->span, error);
    struct slice_set seen = {};
    EACH (sound, file->sounds) {
        if (!slice_set_add(&seen, sound->source))
            continue;
        struct slice_u8_list_pair read_pair = {};
        if (!sounds_read(root, sound->source, sound->span, &read_pair, error))
            return false;
        struct wav wav = {};
        struct slice why = {};
        if (!sounds_parse(read_pair.second, &wav, &why))
            return error_err(
                TEXT("lower-sound-format"),
                format("sound `{}` {}; a sound is a WAV of 16-bit integer or 32-bit float PCM, one or "
                       "two channels, at 8–96 kHz: {}",
                       sound->source, why, CONVERT),
                sound->span, error);
        double seconds = (double)wav.frames / (double)wav.rate;
        if (seconds > LONGEST_SECONDS)
            return error_err(
                TEXT("lower-sound-long"),
                format("sound `{}` is {:.1} s; a sound is a short clip, at most 10 s: play longer audio "
                       "with `audio`",
                       sound->source, seconds),
                sound->span, error);
        struct u8_x32 digest = cx_digest(read_pair.second);
        if (self->cx.reads.some)
            PUSH(&self->cx.reads.value.assets,
                 ((struct asset_read){.kind = ASSET_READ_LOCAL,
                                      .local = {path_join(root, sound->source), read_pair.first, digest}}));
        struct builder hex = {};
        for (size_t i = 0; i < sizeof digest.at; i++)
            put_format(&hex, "{:02x}", digest.at[i]);
        plan_builder_sound(&self->b, sound->source, wav.frames, wav.rate, wav.channels, built(&hex));
    }
    return true;
}

// sounds.rs:88-133
bool sounds_read(struct slice root, struct slice source, struct syntax_span span,
                 struct slice_u8_list_pair *out, struct lower_error *error) {
    if (!plan_is_portable_asset_path(source) || sounds_leaves(source))
        return error_err(
            TEXT("lower-sound-path"),
            format("sound source `{}` must be a portable relative path under the app directory", source),
            span, error);
    struct path_component_list parts = path_components(source);
    if (!(parts.count && parts.at[0].kind == PATH_NORMAL && slice_is(parts.at[0].text, "assets")))
        return error_err(TEXT("lower-sound-path"),
                         format("sound source `{}` must be under the app's `assets/` directory", source),
                         span, error);
    struct file_error failure = {};
    struct slice canonical = {};
    if (!path_canonical(path_join(root, source), &canonical, &failure))
        return sounds_unreadable(source, failure.text, span, error);
    if (!path_starts_with(canonical, root))
        return sounds_unreadable(source, TEXT("it resolves outside the app directory"), span, error);
    struct u8_list bytes = {};
    if (!file_read(canonical, &bytes, &failure))
        return sounds_unreadable(source, failure.text, span, error);
    *out = (struct slice_u8_list_pair){canonical, bytes};
    return true;
}

// sounds.rs:137-204
bool sounds_parse(struct u8_list bytes, struct wav *out, struct slice *error) {
    if (bytes.count < 12 || !slice_is(sounds_bytes(bytes, 0, 4), "RIFF")
        || !slice_is(sounds_bytes(bytes, 8, 4), "WAVE")) {
        *error = TEXT("is not a WAV file (no RIFF/WAVE header)");
        return false;
    }
    size_t at = 12;
    struct sounds_format fmt = {};
    bool has_fmt = false;
    while (at + 8 <= bytes.count) {
        struct slice id = sounds_bytes(bytes, at, 4);
        uint32_t size = sounds_u32_at(bytes, at + 4);
        size_t body = at + 8;
        size_t end = body + size;
        if (end > bytes.count)
            end = bytes.count;
        if (slice_is(id, "fmt ")) {
            if (end - body < 16) {
                *error = TEXT("has a `fmt ` chunk too short to read");
                return false;
            }
            uint16_t code = sounds_u16_at(bytes, body);
            uint16_t bits = sounds_u16_at(bytes, body + 14);
            // WAVE_FORMAT_EXTENSIBLE: the sub-format GUID's first two bytes are the format it names.
            if (code == 0xFFFE) {
                if (end - body < 40) {
                    *error = TEXT("has an extensible `fmt ` chunk too short to read");
                    return false;
                }
                code = sounds_u16_at(bytes, body + 24);
            }
            fmt = (struct sounds_format){code, sounds_u16_at(bytes, body + 2), sounds_u32_at(bytes, body + 4),
                                         sounds_u16_at(bytes, body + 12), bits};
            has_fmt = true;
        } else if (slice_is(id, "data")) {
            if (!has_fmt) {
                *error = TEXT("has its `data` before its `fmt ` chunk");
                return false;
            }
            if (!((fmt.code == 1 && fmt.bits == 16) || (fmt.code == 3 && fmt.bits == 32))) {
                if (fmt.code == 1)
                    *error = format("is {}-bit integer PCM", fmt.bits);
                else if (fmt.code == 3)
                    *error = format("is {}-bit float PCM", fmt.bits);
                else
                    *error = format("is encoded with WAV format {}, not PCM", fmt.code);
                return false;
            }
            if (fmt.channels < 1 || fmt.channels > 2) {
                *error = format("has {} channels", fmt.channels);
                return false;
            }
            if (fmt.rate < 8000 || fmt.rate > 96000) {
                *error = format("is sampled at {} Hz", fmt.rate);
                return false;
            }
            if (fmt.block != fmt.channels * (fmt.bits / 8)) {
                *error = TEXT("has a block size its channels and bits do not make");
                return false;
            }
            size_t frames = (end - body) / fmt.block;
            *out = (struct wav){(uint32_t)frames, fmt.rate, (uint8_t)fmt.channels};
            return true;
        }
        // Chunks are padded to an even length.
        at = body + size + (size & 1);
    }
    *error = TEXT("has no `data` chunk");
    return false;
}
