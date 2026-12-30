// game/asset-bake/src/{gltf_json,gltf_accessor}.rs
#include "glb.h"

static void take(struct json_reader *reader, int c) {
    if (json_skip(reader) != c) stop("malformed JSON");
    reader->at++;
}

// Bound the number of fields and reject repeated keys before inserting them.
static struct json read_item(struct json_reader *reader, uint32_t *values, unsigned depth) {
    if (depth > 64 || ++*values > 1000000) stop("JSON nesting or value count exceeds its bound");
    int start = json_skip(reader);
    if (start != '[' && start != '{') {
        struct json value;
        if (!json_read_value(reader, &value)) stop("malformed JSON value");
        return value;
    }
    reader->at++;
    bool object = start == '{';
    int end = object ? '}' : ']';
    struct json out = object ? json_object() : json_array((struct json_list){});
    if (json_skip(reader) != end) {
        for (;;) {
            if (object) {
                if (out.object.count >= 512) stop("JSON object exceeds 512 fields");
                struct slice key;
                take(reader, '"');
                if (!json_read_string(reader, &key)) stop("malformed JSON field");
                if (json_get(&out, key)) stop("duplicate JSON field");
                take(reader, ':');
                json_set(&out, key, read_item(reader, values, depth + 1));
            } else {
                struct json item = read_item(reader, values, depth + 1);
                PUSH(&out.array, item);
            }
            if (json_skip(reader) == end) break;
            take(reader, ',');
        }
    }
    reader->at++;
    return out;
}

static struct json document(const uint8_t *bytes, uint32_t size) {
    if (size > 32 << 20) stop("JSON exceeds 32 MiB");
    struct slice error;
    struct json_reader reader = {
        .text = {(const char *)bytes, size}, .depth = JSON_DEPTH, .bytes = true, .error = &error,
    };
    uint32_t values = 0;
    struct json out = read_item(&reader, &values, 0);
    if (json_skip(&reader) != -1) stop("bytes after JSON");
    return out;
}

static uint32_t word(const uint8_t *bytes) {
    uint32_t n;
    memcpy(&n, bytes, sizeof n);
    return n;
}

struct glb glb_document(struct writer source) {
    if (source.size < 20 || source.size > GAME_MODEL_MAX_BYTES)
        stop("GLB length outside 20 bytes to 128 MiB");
    if (memcmp(source.data, "glTF", 4) || word(source.data + 4) != 2)
        stop("expected binary glTF version 2");
    if (word(source.data + 8) != source.size) stop("GLB declared length differs from its bytes");
    struct glb doc = {};
    for (size_t at = 12; at < source.size;) {
        if (source.size - at < 8) stop("truncated chunk header");
        uint32_t size = word(source.data + at);
        if (size % 4) stop("chunk length is not aligned");
        const uint8_t *tag = source.data + at + 4;
        at += 8;
        if (size > source.size - at) stop("truncated chunk");
        if (!memcmp(tag, "JSON", 4)) {
            if (at != 20) stop("duplicate or misplaced chunk");
            doc.root = document(source.data + at, size);
        } else if (at == 20) stop("JSON must be the first chunk");
        else if (!memcmp(tag, "BIN\0", 4)) {
            if (doc.bin) stop("duplicate or misplaced chunk");
            doc.bin = source.data + at;
            doc.length = size;
        }
        at += size;
    }
    if (!doc.bin) stop("missing binary chunk");
    struct json_list buffers = items(field(doc.root, "buffers"));
    if (buffers.count != 1 || !absent(field(buffers.at[0], "uri")))
        stop("export one embedded binary buffer");
    uint32_t length = integer(field(buffers.at[0], "byteLength"));
    if (length > doc.length || doc.length - length > 3) stop("buffer length differs from binary chunk");
    doc.length = length;
    if (!slice_is(string_value(field(field(doc.root, "asset"), "version")), "2.0"))
        stop("expected glTF 2.0");
    if (optional_items(field(doc.root, "extensionsRequired")).count)
        stop("required extensions are unsupported");
    if (optional_items(field(doc.root, "skins")).count || optional_items(field(doc.root, "animations")).count)
        stop("Plant Life models must use rigid meshes");
    return doc;
}
