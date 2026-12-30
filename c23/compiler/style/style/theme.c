// kernel/style/src/style/theme.rs
#include "../style.h"

static const enum generated_style_id NUMBER_ROWS_1[] = {
    GENERATED_STYLE_ID_OPACITY,          GENERATED_STYLE_ID_LINE_HEIGHT, GENERATED_STYLE_ID_FLEX_GROW,
    GENERATED_STYLE_ID_FONT_WEIGHT,      GENERATED_STYLE_ID_PRESS_SCALE, GENERATED_STYLE_ID_PRESS_OPACITY,
    GENERATED_STYLE_ID_PRESS_OPACITY_TO,
};
static const struct generated_style_id_list NUMBER_ROWS = {(void *)NUMBER_ROWS_1, 7, 0};

static uint64_t theme_name_bit(struct slice name);
static struct theme_kind_slice_pair_option theme_measure_at(
    struct slice text, bool (*takes)(void *context, enum theme_kind, bool), void *context, uint8_t depth);

// theme.rs:63-74
struct theme_kind_option theme_kind_of(uint8_t code) {
    switch (code) {
    case 0:
        return (struct theme_kind_option){true, THEME_KIND_COLOR};
    case 1:
        return (struct theme_kind_option){true, THEME_KIND_LENGTH};
    case 2:
        return (struct theme_kind_option){true, THEME_KIND_NUMBER};
    case 3:
        return (struct theme_kind_option){true, THEME_KIND_BOX_SHADOW};
    case 4:
        return (struct theme_kind_option){true, THEME_KIND_TEXT_SHADOW};
    case 5:
        return (struct theme_kind_option){true, THEME_KIND_TYPE};
    case 6:
        return (struct theme_kind_option){true, THEME_KIND_FAMILY};
    default:
        return (struct theme_kind_option){};
    }
}

// theme.rs:77-86
// The bound theme's entries, per thread (the Rust `ENTRIES`; the header's extern name is taken).
static thread_local struct style_style_theme_entry_list_option theme_entries;

// theme.rs:77-86
// Inside an entry's own parse: what it stands for names no entry.
static thread_local bool theme_inside;

// theme.rs:77-86
// The entries parses read since `take_named` last asked, as name bits.
static thread_local uint64_t theme_named;

// theme.rs:77-86
// Inside `recorded`: the entries parses read, by name.
static thread_local struct slice_list_option theme_record;

// theme.rs:99-106
struct unit_style_value_error_result_slice_list_pair theme_recorded_unit_style_value_error_result(
    bool (*f)(void *context, struct style_value_error *error), void *context) {
    uint64_t named = theme_named;
    struct slice_list_option previous = theme_record;
    theme_record = (struct slice_list_option){true, {}};
    struct unit_style_value_error_result out = {};
    out.ok = f(context, &out.error);
    struct slice_list names = theme_record.value;
    theme_record = previous;
    theme_named = named;
    return (struct unit_style_value_error_result_slice_list_pair){out, names};
}

// theme.rs:111-116
// One bit of 64 standing for an entry's name, as it is in a table: what a row that read it and an
// edit of it are matched by (two names may share one; an edit then sets a row again that it did
// not need to).
static uint64_t theme_name_bit(struct slice name) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (uint32_t i = 0; i < name.length; i++)
        h = (h ^ (uint8_t)name.at[i]) * 0x100000001b3ULL;
    return (uint64_t)1 << (h % 64);
}

// theme.rs:127-133
struct style_style_theme_entry_list theme_table(struct slice_slice_bool_triple_list entries) {
    struct style_style_theme_entry_list out = {};
    EACH (e, entries) {
        PUSH(&out, {e->first, e->second, e->third, THEME_KIND_COLOR, false});
    }
    return out;
}

// theme.rs:136-149
struct style_style_theme_entry_list theme_kinded(struct slice_slice_bool_theme_kind_bool_tuple_list entries) {
    struct style_style_theme_entry_list out = {};
    EACH (e, entries) {
        PUSH(&out, {e->first, e->second, e->third, e->fourth, e->fifth});
    }
    return out;
}

// theme.rs:153-160
bool theme_names(struct slice text) {
    if (!theme_entries.some)
        return false;
    EACH (entry, theme_entries.value) {
        if (slice_equal(entry->name, text) || (entry->role && slice_equal_ignore_case(entry->name, text)))
            return true;
    }
    return false;
}

// theme.rs:163-165
bool theme_bound(void) {
    return theme_entries.some && theme_entries.value.count > 0;
}

// theme.rs:168-173
struct theme_scope theme_bind(struct style_style_theme_entry_list table) {
    struct theme_scope scope = {theme_entries};
    theme_entries = (struct style_style_theme_entry_list_option){true, table};
    return scope;
}

// theme.rs:176-178
struct theme_scope theme_declarations(struct slice_slice_bool_triple_list entries) {
    return theme_bind(theme_table(entries));
}

// theme.rs:181-185
void theme_scope_drop(struct theme_scope *self) {
    theme_entries = TAKE(&self->previous);
}

// theme.rs:189-198
void theme_note(struct slice name) {
    theme_named |= theme_name_bit(name);
    if (theme_record.some && !slice_list_has(theme_record.value, name))
        PUSH(&theme_record.value, name);
}

// theme.rs:202-210
struct slice_option theme_declared(struct slice text) {
    struct slice key = slice_trim(text);
    if (!theme_entries.some)
        return (struct slice_option){};
    EACH (entry, theme_entries.value) {
        if (slice_equal(entry->name, key))
            return (struct slice_option){true, entry->value};
    }
    return (struct slice_option){};
}

// Whether `text` holds one of the characters in `chars`; they are ASCII, so bytes are characters.
static bool theme_has_any(struct slice text, const char *chars) {
    for (uint32_t i = 0; i < text.length; i++)
        for (const char *c = chars; *c; c++)
            if (text.at[i] == *c)
                return true;
    return false;
}

// A `takes` closure with what it captures.
struct theme_takes {
    bool (*takes)(void *context, enum theme_kind, bool);
    void *context;
};

// The length closure of a shadow's lengths: it asks about the shadow's own kind.
struct theme_shadow_takes {
    struct theme_takes takes;
    enum theme_kind kind;
};

// What a measure of a base name, one depth deeper, captures.
struct theme_nested {
    struct theme_takes takes;
    uint8_t depth;
};

static bool theme_takes_length(void *context, enum theme_kind kind, bool varies) {
    const struct theme_takes *takes = context;
    return kind == THEME_KIND_LENGTH && takes->takes(takes->context, kind, varies);
}

static bool theme_takes_shadow_length(void *context, enum theme_kind kind, bool varies) {
    const struct theme_shadow_takes *shadow = context;
    return kind == THEME_KIND_LENGTH && shadow->takes.takes(shadow->takes.context, shadow->kind, varies);
}

// The text a base name measures to, one depth deeper.
static struct slice_option theme_nested_text(void *context, struct slice base) {
    const struct theme_nested *nested = context;
    struct theme_kind_slice_pair_option measured =
        theme_measure_at(base, nested->takes.takes, nested->takes.context, nested->depth + 1);
    if (!measured.some)
        return (struct slice_option){};
    return (struct slice_option){true, measured.value.second};
}

// theme.rs:217-219
struct theme_kind_slice_pair_option theme_measure(struct slice text,
                                                  bool (*takes)(void *context, enum theme_kind, bool),
                                                  void *context) {
    return theme_measure_at(text, takes, context, 0);
}

// theme.rs:222-309
// `measure`, `depth` aliases in.
static struct theme_kind_slice_pair_option theme_measure_at(
    struct slice text, bool (*takes)(void *context, enum theme_kind, bool), void *context, uint8_t depth) {
    text = slice_trim(text);
    if (takes(context, THEME_KIND_LENGTH, false) || takes(context, THEME_KIND_LENGTH, true)) {
        struct slice_option math_text = theme_math(text, takes, context, depth);
        if (math_text.some)
            return (struct theme_kind_slice_pair_option){true, {THEME_KIND_LENGTH, math_text.value}};
    }
    if (!text.length || theme_has_any(text, " (#"))
        return (struct theme_kind_slice_pair_option){};

    bool defined = false;
    struct theme_kind_slice_pair_option found = {};
    if (theme_entries.some) {
        EACH (entry, theme_entries.value) {
            if (!slice_equal(entry->name, text))
                continue;
            defined = true;
            if (entry->kind != THEME_KIND_COLOR && takes(context, entry->kind, entry->varies)) {
                theme_note(entry->name);
                found = (struct theme_kind_slice_pair_option){true, {entry->kind, entry->value}};
                break;
            }
        }
    }
    if (found.some) {
        enum theme_kind kind = found.value.first;
        struct slice value = found.value.second;
        // A length whose value is a bare base name (an alias, `card.pad = space.md`; LLP 1121 stage 11
        // B): kept unfolded, so it reads the base here, per host, the design's own definition of it
        // first (and its edits: the read is recorded). A base name set to itself reads the scale.
        struct slice alias = slice_trim(value);
        if (kind == THEME_KIND_LENGTH && scale_is_base(alias) && depth < 8) {
            if (slice_equal(alias, text)) {
                struct slice_option base = scale_text(alias);
                if (!base.some)
                    return (struct theme_kind_slice_pair_option){};
                return (struct theme_kind_slice_pair_option){true, {THEME_KIND_LENGTH, base.value}};
            }
            return theme_measure_at(alias, takes, context, depth + 1);
        }
        // An expression over base names the design left unset (stage 12 B2): each base read as a bare
        // alias reads it, the design's own definition first and the read recorded, and the whole folded
        // to px by the kernel's `calc()`, in this process's column.
        if (kind == THEME_KIND_LENGTH && theme_has_any(alias, "(") && depth < 8 && scale_has_base(alias)) {
            struct theme_takes outer = {takes, context};
            struct theme_nested nested = {outer, depth};
            struct slice_option substituted = scale_substitute_with(alias, theme_nested_text, &nested);
            if (!substituted.some)
                return (struct theme_kind_slice_pair_option){};
            struct f32_option px = scale_fold(substituted.value);
            if (!px.some)
                return (struct theme_kind_slice_pair_option){};
            struct builder b = {};
            shortest32_put(&b, (struct shortest32){px.value});
            put(&b, TEXT("px"));
            return (struct theme_kind_slice_pair_option){true, {THEME_KIND_LENGTH, built(&b)}};
        }
        // A shadow whose lengths are over base names the design left unset (stage 12 B3): each such
        // length folded as an expression's is, in this process's column, each base read as a bare alias
        // reads it (the design's own first, the read recorded, as the row's own rule on a token that
        // varies says); the rest kept, so the row's codec reads px.
        if ((kind == THEME_KIND_BOX_SHADOW || kind == THEME_KIND_TEXT_SHADOW) && depth < 8
            && scale_has_base(alias)) {
            struct theme_shadow_takes shadow = {{takes, context}, kind};
            struct theme_takes length = {theme_takes_shadow_length, &shadow};
            struct theme_nested nested = {length, depth};
            struct slice_option folded = scale_fold_lengths(alias, theme_nested_text, &nested);
            if (!folded.some)
                return (struct theme_kind_slice_pair_option){};
            return (struct theme_kind_slice_pair_option){true, {kind, folded.value}};
        }
        return (struct theme_kind_slice_pair_option){true, {kind, value}};
    }
    // A base name no entry defines (LLP 1121 stage 11 B): the scale's length in this process's column.
    // One the design defines is the design's, even where this row may not name it.
    if (defined || !scale_is_base(text) || !takes(context, THEME_KIND_LENGTH, false))
        return (struct theme_kind_slice_pair_option){};
    theme_note(text);
    struct slice_option base = scale_text(text);
    if (!base.some)
        return (struct theme_kind_slice_pair_option){};
    return (struct theme_kind_slice_pair_option){true, {THEME_KIND_LENGTH, base.value}};
}

// theme.rs:316-324
struct slice_option theme_math(struct slice text, bool (*takes)(void *context, enum theme_kind, bool),
                               void *context, uint8_t depth) {
    if (depth >= 8)
        return (struct slice_option){};
    struct theme_takes outer = {takes, context};
    struct theme_takes length = {theme_takes_length, &outer};
    struct theme_nested nested = {length, depth};
    return theme_math_with(text, theme_nested_text, &nested);
}

// Whether a byte starts a word of a `calc()` token, and whether it continues one.
static bool theme_word_start(char c) {
    return is_ascii_letter((uint8_t)c) || c == '_';
}

static bool theme_word_part(char c) {
    return is_ascii_alphanumeric((uint8_t)c) || c == '.' || c == '_' || c == '-';
}

// theme.rs:331-372
struct slice_option theme_math_with(struct slice text,
                                    struct slice_option (*token)(void *context, struct slice),
                                    void *context) {
    uint32_t paren = slice_find(text, TEXT("("), 0);
    if (paren == NONE)
        return (struct slice_option){};
    struct slice f = slice_to(text, paren);
    if (!slice_ends(text, TEXT(")"))
        || !(slice_equal_ignore_case(f, TEXT("calc")) || slice_equal_ignore_case(f, TEXT("min"))
             || slice_equal_ignore_case(f, TEXT("max")) || slice_equal_ignore_case(f, TEXT("clamp"))))
        return (struct slice_option){};

    struct builder out = {};
    bool has_out = false;
    uint32_t offset = 0;
    struct slice rest = text;
    for (;;) {
        uint32_t at = 0;
        while (at < rest.length && !theme_word_start(rest.at[at]))
            at++;
        if (at == rest.length)
            break;
        uint32_t end = at;
        while (end < rest.length && theme_word_part(rest.at[end]))
            end++;
        struct slice word = slice_range(rest, at, end);
        bool unit = at > 0 && (is_ascii_digit((uint8_t)rest.at[at - 1]) || rest.at[at - 1] == '.');
        struct slice_option value = {};
        if (!unit && !(end < rest.length && rest.at[end] == '('))
            value = token(context, word);
        if (value.some) {
            if (!has_out) {
                has_out = true;
                put(&out, slice_to(text, offset));
            }
            put(&out, slice_to(rest, at));
            put(&out, TEXT("("));
            put(&out, slice_trim(value.value));
            put(&out, TEXT(")"));
        } else if (has_out) {
            put(&out, slice_to(rest, end));
        }
        offset += end;
        rest = slice_from(rest, end);
    }
    if (!has_out)
        return (struct slice_option){};
    put(&out, rest);
    return (struct slice_option){true, built(&out)};
}

// The rows a number token may name, as a row list.
static bool theme_number_row(enum generated_style_id id) {
    EACH (row, NUMBER_ROWS) {
        if (*row == id)
            return true;
    }
    return false;
}

// theme.rs:391-415
bool theme_admits(enum theme_kind kind, enum generated_style_id id) {
    enum style_codec codec = generated_style_id_codec(id);
    bool colour = codec == STYLE_CODEC_COLOR_VALUE || codec == STYLE_CODEC_KEYWORD_COLOR
                  || codec == STYLE_CODEC_SYMBOL_PALETTE || codec == STYLE_CODEC_PAINT
                  || codec == STYLE_CODEC_BACKGROUND_IMAGE || codec == STYLE_CODEC_MASK_IMAGE
                  || codec == STYLE_CODEC_BOX_SHADOW || codec == STYLE_CODEC_TEXT_SHADOW
                  || codec == STYLE_CODEC_FILTER || codec == STYLE_CODEC_BACKDROP_FILTER;
    switch (kind) {
    case THEME_KIND_COLOR:
        return colour;
    case THEME_KIND_NUMBER:
        return theme_number_row(id);
    case THEME_KIND_LENGTH:
        return !colour && (id == GENERATED_STYLE_ID_LINE_HEIGHT || !theme_number_row(id));
    case THEME_KIND_BOX_SHADOW:
        return id == GENERATED_STYLE_ID_BOX_SHADOW;
    case THEME_KIND_TEXT_SHADOW:
        return id == GENERATED_STYLE_ID_TEXT_SHADOW;
    case THEME_KIND_TYPE:
        return typeface_admits_type(id);
    case THEME_KIND_FAMILY:
        return id == GENERATED_STYLE_ID_FONT_FAMILY;
    }
    UNREACHABLE("theme kind");
}

// The `takes` of a row's token: what the row admits, and an inherited row not reading a token that
// varies (except type and family, which each read again per tuple).
static bool theme_measured_takes(void *context, enum theme_kind kind, bool varies) {
    enum generated_style_id id = *(enum generated_style_id *)context;
    return theme_admits(kind, id)
           && (!(varies && generated_style_id_inherited(id)) || kind == THEME_KIND_TYPE
               || kind == THEME_KIND_FAMILY);
}

// theme.rs:422-442
struct style_value_option theme_measured(enum generated_style_id id, const struct style_value *value) {
    if (value->kind != STYLE_VALUE_TEXT)
        return (struct style_value_option){};
    struct theme_kind_slice_pair_option measured = theme_measure(value->text, theme_measured_takes, &id);
    if (!measured.some)
        return (struct style_value_option){};
    struct slice text = measured.value.second;
    switch (measured.value.first) {
    case THEME_KIND_NUMBER: {
        double number;
        struct parse_float_error error;
        if (!num_parse_f64(slice_trim(text), &number, &error))
            return (struct style_value_option){};
        return (struct style_value_option){true, {.kind = STYLE_VALUE_NUMBER, .number = number}};
    }
    case THEME_KIND_TYPE:
        return typeface_part(id, text);
    case THEME_KIND_FAMILY:
        return theme_typeface_family(text);
    default:
        return (struct style_value_option){true, {.kind = STYLE_VALUE_TEXT, .text = text}};
    }
}

// theme.rs:449-481
struct color_value_option_option theme_resolved(
    struct slice text, struct color_value_option (*parse)(void *context, struct slice), void *context) {
    text = slice_trim(text);
    if (theme_inside || !text.length)
        return (struct color_value_option_option){};
    // A synthetic token is named by its whole expression, which the build folded; no other text with
    // these is a name.
    bool synthetic = theme_has_any(text, "(");
    if (!synthetic && theme_has_any(text, " #"))
        return (struct color_value_option_option){};
    if (!theme_entries.some)
        return (struct color_value_option_option){};
    uint32_t index = NONE;
    for (uint32_t i = 0; i < theme_entries.value.count; i++) {
        const struct style_style_theme_entry *entry = &theme_entries.value.at[i];
        if (entry->kind == THEME_KIND_COLOR
            && (slice_equal(entry->name, text)
                || (!synthetic && entry->role && slice_equal_ignore_case(entry->name, text)))) {
            index = i;
            break;
        }
    }
    if (index == NONE)
        return (struct color_value_option_option){};
    struct style_style_theme_entry *entry = &theme_entries.value.at[index];
    theme_note(entry->name);
    struct slice value = entry->value;
    theme_inside = true;
    struct color_value_option parsed = parse(context, value);
    theme_inside = false;
    return (struct color_value_option_option){true, parsed};
}
