// kernel/style/src/style/theme/typeface.rs
#include "../../style.h"

static const struct slice GENERICS_1[] = {
    TEXT("system-ui"), TEXT("ui-sans-serif"), TEXT("sans-serif"), TEXT("ui-serif"),
    TEXT("serif"),     TEXT("ui-monospace"),  TEXT("monospace"),  TEXT("ui-rounded"),
};
const struct slice_list GENERICS = {(void *)GENERICS_1, 8, 0};

static bool typeface_is_size(struct slice word);
static void typeface_write_members(struct builder *out, struct bool_slice_pair_list members);

// A dimension's unit is the end of `size`: `12px`, with the number before it.
static bool typeface_is_number_with(struct slice size, struct slice unit) {
    struct slice number;
    if (!slice_strip_suffix(size, unit, &number))
        return false;
    double n;
    struct parse_float_error error;
    return num_parse_f64(number, &n, &error);
}

// typeface.rs:28-36
// Whether `word` reads as a type value's size: a dimension or a named text style.
static bool typeface_is_size(struct slice word) {
    struct slice head = word, leading;
    if (!slice_split_once(word, TEXT("/"), &head, &leading))
        head = word;
    struct slice size = slice_ascii_lower(head);
    return slice_starts(size, TEXT("-exact-")) || slice_starts(size, TEXT("-apple-system-"))
           || typeface_is_number_with(size, TEXT("px")) || typeface_is_number_with(size, TEXT("rem"))
           || typeface_is_number_with(size, TEXT("em"));
}

// The offset of the first white space character of `text`, or its length.
static uint32_t typeface_word_end(struct slice text) {
    uint32_t at = 0;
    while (at < text.length) {
        uint32_t before = at;
        if (is_whitespace(next_code_point(text, &at)))
            return before;
    }
    return text.length;
}

// typeface.rs:41-75
struct type_parts_option typeface_parts(struct slice text) {
    text = slice_trim(text);
    struct slice_option style = {}, weight = {};
    struct slice rest = text;
    for (;;) {
        struct slice rest_trim = slice_trim_start(rest);
        uint32_t end = typeface_word_end(rest_trim);
        struct slice word = slice_to(rest_trim, end);
        if (!word.length)
            return (struct type_parts_option){};
        if (typeface_is_size(word)) {
            struct slice size = word, leading_text;
            struct slice_option leading = {};
            if (slice_split_once(word, TEXT("/"), &size, &leading_text))
                leading = (struct slice_option){true, leading_text};
            struct slice family = slice_trim(slice_from(rest_trim, end));
            struct slice_option family_option = {};
            if (family.length)
                family_option = (struct slice_option){true, family};
            return (struct type_parts_option){true, {style, weight, size, leading, family_option}};
        }
        uint16_t number;
        if (slice_is(word, "italic") && !style.some)
            style = (struct slice_option){true, word};
        else if (!weight.some && slice_u16(word, &number))
            weight = (struct slice_option){true, word};
        else
            return (struct type_parts_option){};
        rest = slice_from(rest_trim, end);
    }
}

// typeface.rs:78-87
bool typeface_admits_type(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_FONT_STYLE || id == GENERATED_STYLE_ID_FONT_WEIGHT
           || id == GENERATED_STYLE_ID_FONT_SIZE || id == GENERATED_STYLE_ID_LINE_HEIGHT
           || id == GENERATED_STYLE_ID_FONT_FAMILY;
}

// typeface.rs:90-110
struct style_value_option typeface_part(enum generated_style_id id, struct slice value) {
    struct type_parts_option parsed = typeface_parts(value);
    if (!parsed.some)
        return (struct style_value_option){};
    struct type_parts *p = &parsed.value;
    struct slice text;
    switch (id) {
    case GENERATED_STYLE_ID_FONT_STYLE:
        if (!p->style.some)
            return (struct style_value_option){};
        text = p->style.value;
        break;
    case GENERATED_STYLE_ID_FONT_WEIGHT: {
        double n;
        struct parse_float_error error;
        if (!p->weight.some || !num_parse_f64(p->weight.value, &n, &error))
            return (struct style_value_option){};
        return (struct style_value_option){true, {STYLE_VALUE_NUMBER, .number = n}};
    }
    case GENERATED_STYLE_ID_FONT_SIZE:
        text = p->size;
        break;
    case GENERATED_STYLE_ID_LINE_HEIGHT: {
        if (!p->leading.some)
            return (struct style_value_option){};
        double n;
        struct parse_float_error error;
        if (num_parse_f64(p->leading.value, &n, &error))
            return (struct style_value_option){true, {STYLE_VALUE_NUMBER, .number = n}};
        return (struct style_value_option){true, {STYLE_VALUE_TEXT, .text = p->leading.value}};
    }
    case GENERATED_STYLE_ID_FONT_FAMILY:
        if (!p->family.some)
            return (struct style_value_option){};
        return theme_typeface_family(p->family.value);
    default:
        return (struct style_value_option){};
    }
    return (struct style_value_option){true, {STYLE_VALUE_TEXT, .text = text}};
}

// typeface.rs:113-116
struct style_value_option theme_typeface_family(struct slice value) {
    struct slice digits;
    uint16_t id;
    if (!slice_strip_prefix(slice_trim(value), TEXT("#"), &digits) || !slice_u16(digits, &id))
        return (struct style_value_option){};
    return (struct style_value_option){true, {STYLE_VALUE_NUMBER, .number = id}};
}

// typeface.rs:121-138
struct slice_option typeface_entry(enum theme_kind kind, struct slice value,
                                   struct u16_option (*stack)(void *context, struct slice), void *context) {
    switch (kind) {
    case THEME_KIND_FAMILY: {
        struct u16_option id = stack(context, slice_trim(value));
        if (!id.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("#{}", id.value)};
    }
    case THEME_KIND_TYPE: {
        struct type_parts_option parsed = typeface_parts(value);
        if (!parsed.some)
            return (struct slice_option){};
        struct slice trimmed = slice_trim(value);
        if (!parsed.value.family.some)
            return (struct slice_option){true, trimmed};
        struct slice family = parsed.value.family.value;
        uint32_t at = trimmed.length - family.length;
        struct u16_option id = stack(context, family);
        if (!id.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("{}#{}", slice_to(trimmed, at), id.value)};
    }
    default:
        return (struct slice_option){true, value};
    }
}

// typeface.rs:156-160
struct bool_slice_pair_list typeface_family_members(struct slice text) {
    return typeface_members(text);
}

// typeface.rs:177-189
// One member of a stack: a quoted name is a family, an unquoted generic name is that generic.
static struct bool_slice_pair typeface_member(struct slice segment) {
    struct slice m = slice_trim(segment);
    bool quoted =
        m.length >= 2
        && ((m.at[0] == '"' && m.at[m.length - 1] == '"') || (m.at[0] == '\'' && m.at[m.length - 1] == '\''));
    if (quoted)
        return (struct bool_slice_pair){true, slice_range(m, 1, m.length - 1)};
    if (slice_equal_ignore_case(m, TEXT("-apple-system")))
        return (struct bool_slice_pair){false, TEXT("system-ui")};
    EACH (generic, GENERICS)
        if (slice_equal_ignore_case(*generic, m))
            return (struct bool_slice_pair){false, *generic};
    return (struct bool_slice_pair){true, m};
}

// typeface.rs:162-176
struct bool_slice_pair_list typeface_members(struct slice text) {
    struct bool_slice_pair_list out = {};
    uint32_t start = 0;
    char quote = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (quote) {
            if (c == quote)
                quote = 0;
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == ',') {
            PUSH(&out, typeface_member(slice_range(text, start, i)));
            start = i + 1;
        }
    }
    PUSH(&out, typeface_member(slice_from(text, start)));
    return out;
}

// typeface.rs:194-198
struct slice typeface_family_key_of(struct slice text) {
    struct builder out = {};
    typeface_write_members(&out, typeface_members(text));
    return built(&out);
}

// typeface.rs:204-208
struct slice typeface_family_key(struct bool_slice_pair_list members) {
    struct builder out = {};
    typeface_write_members(&out, members);
    return built(&out);
}

// typeface.rs:210-223
static void typeface_write_members(struct builder *out, struct bool_slice_pair_list members) {
    for (uint32_t i = 0; i < members.count; i++) {
        struct bool_slice_pair *member = &members.at[i];
        if (i)
            put_byte(out, ',');
        if (member->first)
            put_byte(out, '"');
        put(out, slice_ascii_lower(member->second));
        if (member->first)
            put_byte(out, '"');
    }
}
