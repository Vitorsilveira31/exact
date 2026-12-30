// motion/src/gesture/commit.rs
#include "../motion.h"

static const char COMMIT_HEX_DIGITS[] = "0123456789abcdef";

// commit.rs:305-327 (write_json_string)
static void commit_put_json_string(struct builder *out, struct slice s) {
    put_byte(out, '"');
    uint32_t start = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t byte = (uint8_t)s.at[i];
        if (byte >= ' ' && byte != '"' && byte != '\\')
            continue;
        put(out, (struct slice){s.at + start, i - start});
        switch (byte) {
        case '"':
            put(out, TEXT("\\\""));
            break;
        case '\\':
            put(out, TEXT("\\\\"));
            break;
        case 8:
            put(out, TEXT("\\b"));
            break;
        case 12:
            put(out, TEXT("\\f"));
            break;
        case '\n':
            put(out, TEXT("\\n"));
            break;
        case '\r':
            put(out, TEXT("\\r"));
            break;
        case '\t':
            put(out, TEXT("\\t"));
            break;
        default:
            put(out, TEXT("\\u00"));
            put_byte(out, COMMIT_HEX_DIGITS[byte >> 4]);
            put_byte(out, COMMIT_HEX_DIGITS[byte & 15]);
        }
        start = i + 1;
    }
    put(out, (struct slice){s.at + start, s.length - start});
    put_byte(out, '"');
}

// commit.rs:121-123
struct slice gesture_commit_format_payload(const struct gesture_commit *self) {
    return gesture_commit_kind_format_payload(&self->kind);
}

// commit.rs:148-158
struct slice gesture_commit_kind_format_payload(const struct gesture_commit_kind *self) {
    if (self->kind == GESTURE_COMMIT_KIND_REORDER_DROP) {
        const struct reorder_drop_commit *drop = self->reorder_drop;
        return commit_format_reorder_drop_payload(drop->item_key, drop->before_key, drop->from_list_id,
                                                  drop->to_list_id);
    }
    return gesture_commit_kind_payload(self);
}

// commit.rs:242-258
struct slice commit_format_reorder_drop_payload(struct slice item_key, struct slice_option before_key,
                                                struct slice from_list_id, struct slice to_list_id) {
    struct builder out = {};
    put_byte(&out, '[');
    commit_put_json_string(&out, item_key);
    put_byte(&out, ',');
    if (before_key.some)
        commit_put_json_string(&out, before_key.value);
    else
        put(&out, TEXT("null"));
    put_byte(&out, ',');
    commit_put_json_string(&out, from_list_id);
    put_byte(&out, ',');
    commit_put_json_string(&out, to_list_id);
    put_byte(&out, ']');
    return built(&out);
}
