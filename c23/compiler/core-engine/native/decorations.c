// engine/core-engine/src/native/decorations.rs
#include "../core-engine.h"
#if EXACT_NATIVE && EXACT_FIELD_DECORATIONS

MAP(decorations_paints, struct slice, struct u32_x5_option, slice_order);

static const struct side *field_decorations_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_FIELD_DECORATIONS)
            return side;
    }
    UNREACHABLE("no side table holds field decorations");
}

// A tuple of the wrong length, refused at the place where serde_json reaches it: after the elements
// before the missing one, and after the last element when there are extra ones.
static bool decorations_length(uint32_t count, uint32_t size, struct slice *error) {
    *error = format("invalid length {}, expected a tuple of size {}", count, size);
    return false;
}

// serde_json reads a span as the tuple `(String, u32, u32)`, element by element; the refusals are its
// messages without the position that serde_json adds.
static bool decorations_read_span(const struct json *x, struct decorations_span *out, struct slice *error) {
    struct json_list *items = json_is_array(x);
    if (!items) {
        *error = TEXT("invalid type: expected a tuple of size 3");
        return false;
    }
    if (items->count < 1)
        return decorations_length(items->count, 3, error);
    if (!json_is_text(&items->at[0], &out->name)) {
        *error = TEXT("invalid type: expected a string");
        return false;
    }
    if (items->count < 2)
        return decorations_length(items->count, 3, error);
    uint64_t start = 0, end = 0;
    if (!json_is_u64(&items->at[1], &start) || start > UINT32_MAX) {
        *error = TEXT("invalid value: expected a u32");
        return false;
    }
    if (items->count < 3)
        return decorations_length(items->count, 3, error);
    if (!json_is_u64(&items->at[2], &end) || end > UINT32_MAX) {
        *error = TEXT("invalid value: expected a u32");
        return false;
    }
    if (items->count > 3)
        return decorations_length(items->count, 3, error);
    out->range = (struct decorations_range){(uint32_t)start, (uint32_t)end};
    return true;
}

// serde_json reads the record as the tuple `(String, Vec<(String, u32, u32)>)`.
static bool decorations_read(struct slice record, struct decorations *out, struct slice *error) {
    struct json json = {};
    if (!json_parse(record, &json, error)) {
        *error = format("invalid decorations: {}", *error);
        return false;
    }
    struct json_list *pair = json_is_array(&json);
    if (!pair) {
        *error = format("invalid decorations: {}", TEXT("invalid type: expected a tuple of size 2"));
        return false;
    }
    if (pair->count < 1) {
        *error = format("invalid decorations: invalid length {}, expected a tuple of size 2", pair->count);
        return false;
    }
    if (!json_is_text(&pair->at[0], &out->value)) {
        *error = format("invalid decorations: {}", TEXT("invalid type: expected a string"));
        return false;
    }
    if (pair->count < 2) {
        *error = format("invalid decorations: invalid length {}, expected a tuple of size 2", pair->count);
        return false;
    }
    struct json_list *spans = json_is_array(&pair->at[1]);
    if (!spans) {
        *error = format("invalid decorations: {}", TEXT("invalid type: expected a sequence"));
        return false;
    }
    for (uint32_t i = 0; i < spans->count; i++) {
        struct decorations_span span = {};
        if (!decorations_read_span(&spans->at[i], &span, error)) {
            *error = format("invalid decorations: {}", *error);
            return false;
        }
        PUSH(&out->spans, span);
    }
    if (pair->count > 2) {
        *error = format("invalid decorations: invalid length {}, expected a tuple of size 2", pair->count);
        return false;
    }
    return true;
}

struct decorations_read {
    const struct decorations *record;
};

static struct decorations_resolved decorations_read_resolve(void *context, struct slice text) {
    struct decorations_read *read = context;
    return decorations_resolve(read->record, text);
}

bool decorations_publish(const struct plan *plan, struct scene_sides *sides, uint32_t node,
                         const struct properties_properties *props, const struct column_link *columns,
                         struct slice *error) {
    if (!columns)
        return true;
    struct slice_option record = carried_owned_text(props, GENERATED_PROP_ID_DECORATIONS);
    if (!record.some)
        return true;
    struct slice_option table = carried_owned_text(props, GENERATED_PROP_ID_DECORATION_STYLES);
    if (!table.some) {
        *error = TEXT("missing decoration styles");
        return false;
    }
    struct decorations app = {};
    TRY(decorations_read(record.value, &app, error));
    struct decorations_read read = {&app};
    struct scene_delta_text_option value = properties_properties_string(props, STRING_PROPERTY_VALUE);
    struct decorations_resolved resolved =
        value.some
            ? scene_delta_text_with_str_decorations_resolved(&value.value, decorations_read_resolve, &read)
            : decorations_resolve(&app, TEXT(""));
    struct u8_list wire = {};
    struct decorations_paints paints = {};
    EACH (span, resolved.spans) {
        bool fresh = false;
        struct u32_x5_option *paint = decorations_paints_entry(&paints, span->name, &fresh);
        if (fresh)
            *paint = columns->decoration(plan, table.value, span->name);
        if (!paint->some)
            continue;
        const uint32_t *paint_words = paint->value.at;
        const struct {
            size_t offset;
            uint32_t word;
        } words[] = {
            {FIELD_SPAN_OFFSET_START, span->range.start},
            {FIELD_SPAN_OFFSET_END, span->range.end},
            {FIELD_SPAN_OFFSET_FLAGS, paint_words[0]},
            {FIELD_SPAN_OFFSET_LIGHT, paint_words[1]},
            {FIELD_SPAN_OFFSET_DARK, paint_words[2]},
            {FIELD_SPAN_OFFSET_BACKGROUND_LIGHT, paint_words[3]},
            {FIELD_SPAN_OFFSET_BACKGROUND_DARK, paint_words[4]},
        };
        uint8_t bytes[FIELD_SPAN_LAYOUT_SIZE] = {};
        for (uint32_t i = 0; i < sizeof words / sizeof words[0]; i++)
            for (uint32_t b = 0; b < 4; b++)
                bytes[words[i].offset + b] = (uint8_t)(words[i].word >> (8 * b));
        for (uint32_t i = 0; i < FIELD_SPAN_LAYOUT_SIZE; i++)
            PUSH(&wire, bytes[i]);
    }
    struct field_decorations row = field_decorations_new(node);
    publication_insert(field_decorations_side(), sides, &row, exgl_encode_base64(wire));
    return true;
}
#endif
