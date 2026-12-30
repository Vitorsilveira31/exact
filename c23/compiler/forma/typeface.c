// forma/src/typeface.rs
#include "forma.h"

static struct slice_slice_pair typeface_split_word(struct slice text);
static struct slice_list typeface_split_commas(struct slice text);

// A table row of a dimension's unit: `px`, `rem` or `em`, and the length it makes.
struct typeface_unit {
    struct slice unit;
    enum measure_length_kind kind;
};
static const struct typeface_unit TYPEFACE_UNITS[] = {
    {TEXT("px"), MEASURE_LENGTH_PX},
    {TEXT("rem"), MEASURE_LENGTH_REM},
    {TEXT("em"), MEASURE_LENGTH_EM},
};

// Whether `text` holds a quote character, either kind.
static bool typeface_has_quote(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '\'' || text.at[i] == '"')
            return true;
    return false;
}

// Whether a whitespace-free `word` of a shorthand is a size: a text style, or a dimension or a name
// before its `/`.
static bool typeface_sized(struct slice word, bool (*named)(void *context, struct slice), void *context) {
    struct slice head = word;
    struct slice before;
    if (slice_split_once(word, TEXT("/"), &before, NULL))
        head = before;
    return named(context, head) || typeface_dimension(head).some;
}

// typeface.rs:29-39
struct slice typeface_type_css(const struct typeface_type *self) {
    struct slice_list out = {};
    if (self->style.some)
        PUSH(&out, self->style.value);
    if (self->weight.some)
        PUSH(&out, format("{}", self->weight.value));
    struct slice size = measure_length_css(&self->size);
    PUSH(&out, self->leading.some ? format("{}/{}", size, self->leading.value) : size);
    if (self->family.some)
        PUSH(&out, self->family.value);
    return slice_join(out, TEXT(" "));
}

// typeface.rs:64-66
bool typeface_text_style(struct slice word, bool (*named)(void *context, struct slice), void *context) {
    return named(context, word) && !slice_is(word, "-exact-hairline");
}

// typeface.rs:69-151
bool typeface_fold(struct slice text, struct fold_names *names, bool (*named)(void *context, struct slice),
                   void *context, struct typeface_type *out, struct fold_error *error) {
    text = slice_trim(text);
    // Another type token's name: its value.
    if (typeface_is_name(text) && !typeface_text_style(text, named, context)) {
        struct fold_named value;
        if (!names->named(names->self, text, &value, error))
            return false;
        if (value.kind == FOLD_NAMED_TYPE) {
            *out = value.type;
            return true;
        }
        if (value.kind == FOLD_NAMED_UNKNOWN)
            return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no token", text), error);
        return fold_fail(TEXT("forma-kind"), format("`{}` is not a type token", text), error);
    }
    struct slice_option style = {};
    struct u16_option weight = {};
    struct slice rest = text;
    struct slice size_word = {};
    for (;;) {
        struct slice_slice_pair split = typeface_split_word(rest);
        struct slice word = split.first;
        if (!word.length)
            return fold_fail(
                TEXT("forma-kind"),
                format("`{}`: a type token needs a size (px, `rem`, `em` or a text style)", text), error);
        if (slice_is(word, "italic") && !style.some && !weight.some) {
            style = (struct slice_option){true, word};
        } else if (slice_is(word, "oblique")) {
            return fold_fail(
                TEXT("forma-kind"),
                format("`{}`: `font-style` is `normal` or `italic` on every host; write `italic`", text),
                error);
        } else if (slice_is(word, "bold") && !weight.some) {
            weight = (struct u16_option){true, 700};
        } else if (slice_is(word, "normal")) {
            return fold_fail(TEXT("forma-kind"),
                             format("`{}`: a type token writes only what it names, so `normal` says nothing; "
                                    "leave the style or weight out, or write the weight as a number",
                                    text),
                             error);
        } else if (weight.some) {
            size_word = word;
            break;
        } else {
            struct f64_fold_error_result_option number_result = typeface_number(word);
            if (!number_result.some) {
                size_word = word;
                break;
            }
            if (!number_result.value.ok) {
                *error = number_result.value.error;
                return false;
            }
            double value = number_result.value.value;
            if (value < 1.0 || value > 1000.0 || value != trunc(value))
                return fold_fail(TEXT("forma-kind"),
                                 format("`{}`: a weight is a whole number from 1 to 1000", word), error);
            weight = (struct u16_option){true, (uint16_t)value};
        }
        rest = split.second;
    }
    rest = typeface_split_word(rest).second;
    // The leading: `size/leading`, or `size / leading`.
    struct slice size_text = size_word;
    struct slice_option leading_text = {};
    struct slice slash_before, slash_after;
    if (slice_split_once(size_word, TEXT("/"), &slash_before, &slash_after)) {
        size_text = slash_before;
        leading_text = (struct slice_option){true, slash_after};
    }
    struct slice trimmed_rest = slice_trim_start(rest);
    if ((leading_text.some && !leading_text.value.length)
        || (!leading_text.some && slice_starts(trimmed_rest, TEXT("/")))) {
        struct slice after = trimmed_rest;
        while (after.length && after.at[0] == '/')
            after = slice_from(after, 1);
        struct slice_slice_pair split = typeface_split_word(slice_trim_start(after));
        if (!split.first.length)
            return fold_fail(TEXT("forma-kind"), format("`{}`: `/` is followed by the line height", text),
                             error);
        leading_text = (struct slice_option){true, split.first};
        rest = split.second;
    }
    struct measure_length size_value;
    if (!typeface_size(size_text, names, named, context, &size_value, error))
        return false;
    struct slice_option leading_value = {};
    if (leading_text.some) {
        leading_value.some = true;
        if (!typeface_leading(leading_text.value, names, &leading_value.value, error))
            return false;
    }
    rest = slice_trim(rest);
    struct slice_option family_value = {};
    if (rest.length) {
        family_value.some = true;
        if (!forma_typeface_family(rest, names, &family_value.value, error))
            return false;
    }
    *out = (struct typeface_type){style, weight, size_value, leading_value, family_value};
    return true;
}

// typeface.rs:153-195
bool typeface_size(struct slice word, struct fold_names *names, bool (*named)(void *context, struct slice),
                   void *context, struct measure_length *out, struct fold_error *error) {
    if (typeface_text_style(word, named, context)) {
        *out = (struct measure_length){MEASURE_LENGTH_NAMED, .named = word};
        return true;
    }
    struct measure_length_fold_error_result_option dimension_result = typeface_dimension(word);
    if (dimension_result.some) {
        if (!dimension_result.value.ok) {
            *error = dimension_result.value.error;
            return false;
        }
        *out = dimension_result.value.value;
        return true;
    }
    if (named(context, word))
        return fold_fail(TEXT("forma-kind"), format("`{}` is a named length no font size takes", word),
                         error);
    if (typeface_is_name(word)) {
        struct fold_named value;
        if (!names->named(names->self, word, &value, error))
            return false;
        if (value.kind == FOLD_NAMED_LENGTH && value.length.kind == MEASURE_LENGTH_NAMED
            && !typeface_text_style(value.length.named, named, context))
            return fold_fail(TEXT("forma-kind"),
                             format("`{}` is `{}`, which no font size takes", word, value.length.named),
                             error);
        if (value.kind == FOLD_NAMED_LENGTH && value.length.kind == MEASURE_LENGTH_BASE)
            return fold_fail(TEXT("forma-kind"),
                             format("`{}` is `{}`, over a base length, which no font size takes", word,
                                    measure_length_css(&value.length)),
                             error);
        if (value.kind == FOLD_NAMED_LENGTH) {
            *out = value.length;
            return true;
        }
        if (value.kind == FOLD_NAMED_UNKNOWN)
            return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no token or text style", word),
                             error);
        return fold_fail(TEXT("forma-kind"), format("`{}` is not a length", word), error);
    }
    return fold_fail(TEXT("forma-kind"),
                     format("`{}`: a type token's size is px, `rem`, `em` or a text style", word), error);
}

// typeface.rs:199-209
struct f64_fold_error_result_option typeface_number(struct slice word) {
    struct f64_option css = num_css_f64(word);
    if (css.some)
        return (struct f64_fold_error_result_option){true, {true, .value = css.value}};
    double parsed;
    struct parse_float_error parse_error;
    if (slice_contains(word, TEXT(".")) && num_parse_f64(word, &parsed, &parse_error) && isfinite(parsed))
        return (struct f64_fold_error_result_option){
            true,
            {false,
             .error = {TEXT("forma-kind"),
                       format("`{}`: add a digit after the decimal point or remove the point", word)}}};
    return (struct f64_fold_error_result_option){};
}

// typeface.rs:212-227
struct measure_length_fold_error_result_option typeface_dimension(struct slice word) {
    for (size_t i = 0; i < sizeof TYPEFACE_UNITS / sizeof *TYPEFACE_UNITS; i++) {
        struct slice digits;
        if (!slice_strip_suffix(word, TYPEFACE_UNITS[i].unit, &digits))
            continue;
        struct f64_fold_error_result_option number_result = typeface_number(digits);
        if (!number_result.some)
            continue;
        if (!number_result.value.ok)
            return (struct measure_length_fold_error_result_option){
                true, {false, .error = number_result.value.error}};
        double n = number_result.value.value;
        if (!(n > 0.0))
            return (struct measure_length_fold_error_result_option){
                true, {false, .error = {TEXT("forma-kind"), format("`{}`: a size is positive", word)}}};
        struct measure_length length = {.kind = TYPEFACE_UNITS[i].kind};
        switch (length.kind) {
        case MEASURE_LENGTH_PX:
            length.px = n;
            break;
        case MEASURE_LENGTH_REM:
            length.rem = n;
            break;
        case MEASURE_LENGTH_EM:
            length.em = n;
            break;
        default:
            UNREACHABLE("a dimension is px, rem or em");
        }
        return (struct measure_length_fold_error_result_option){true, {true, .value = length}};
    }
    return (struct measure_length_fold_error_result_option){};
}

// typeface.rs:229-258
bool typeface_leading(struct slice word, struct fold_names *names, struct slice *out,
                      struct fold_error *error) {
    if (slice_is(word, "normal")) {
        *out = word;
        return true;
    }
    struct f64_fold_error_result_option number_result = typeface_number(word);
    if (number_result.some) {
        if (!number_result.value.ok) {
            *error = number_result.value.error;
            return false;
        }
        if (number_result.value.value >= 0.0) {
            *out = measure_num(number_result.value.value);
            return true;
        }
        return fold_fail(TEXT("forma-kind"), format("`{}`: a line height is not negative", word), error);
    }
    struct measure_length_fold_error_result_option dimension_result = typeface_dimension(word);
    if (dimension_result.some) {
        if (!dimension_result.value.ok) {
            *error = dimension_result.value.error;
            return false;
        }
        *out = measure_length_css(&dimension_result.value.value);
        return true;
    }
    if (typeface_is_name(word)) {
        struct fold_named value;
        if (!names->named(names->self, word, &value, error))
            return false;
        if (value.kind == FOLD_NAMED_NUMBER && value.number >= 0.0) {
            *out = measure_num(value.number);
            return true;
        }
        if (value.kind == FOLD_NAMED_LENGTH
            && (value.length.kind == MEASURE_LENGTH_PX || value.length.kind == MEASURE_LENGTH_REM
                || value.length.kind == MEASURE_LENGTH_EM)) {
            *out = measure_length_css(&value.length);
            return true;
        }
        if (value.kind == FOLD_NAMED_UNKNOWN)
            return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no token", word), error);
        return fold_fail(TEXT("forma-kind"), format("`{}` is no line height", word), error);
    }
    return fold_fail(TEXT("forma-kind"),
                     format("`{}`: a line height is a number, a length or `normal`", word), error);
}

// typeface.rs:263-297
bool forma_typeface_family(struct slice text, struct fold_names *names, struct slice *out,
                           struct fold_error *error) {
    text = slice_trim(text);
    // A family token's name (`textFace`, `family.text`): its stack. Another one word is a family's name,
    // unless the design names it otherwise.
    if (typeface_is_name(text)) {
        struct fold_named value;
        if (!names->named(names->self, text, &value, error))
            return false;
        if (value.kind == FOLD_NAMED_FAMILY) {
            *out = value.family;
            return true;
        }
        if (value.kind == FOLD_NAMED_UNKNOWN && slice_contains(text, TEXT(".")))
            return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no token", text), error);
        if (value.kind != FOLD_NAMED_UNKNOWN)
            return fold_fail(TEXT("forma-kind"), format("`{}` is not a family token", text), error);
    }
    struct slice_list stacks;
    struct fold_error stack_error;
    if (!typeface_family_names(text, &stacks, &stack_error))
        return fold_fail(TEXT("forma-kind"), format("`{}`: {}", text, stack_error.message), error);
    struct slice_list folded = {};
    struct slice_list members = typeface_split_commas(text);
    EACH (piece, members) {
        struct slice member = slice_trim(*piece);
        if (member.length && (member.at[0] == '\'' || member.at[0] == '"')) {
            PUSH(&folded, member);
        } else {
            struct slice_list words = slice_split_ascii_whitespace(member);
            struct slice_list kept = {};
            EACH (word, words)
                if (word->length)
                    PUSH(&kept, *word);
            PUSH(&folded, slice_join(kept, TEXT(" ")));
        }
    }
    *out = slice_join(folded, TEXT(", "));
    return true;
}

// typeface.rs:301-410
bool typeface_family_names(struct slice value, struct slice_list *out, struct fold_error *error) {
    if (slice_contains(value, TEXT("\\")))
        return fold_fail(
            TEXT("lower-font-family-list"),
            TEXT("CSS escapes in font-family are not implemented; use the actual family characters"), error);
    struct slice_list pieces = {};
    uint32_t quote = 0, start = 0;
    for (uint32_t i = 0; i < value.length;) {
        uint32_t at = i, c = next_code_point(value, &i);
        if (quote) {
            if (c == quote)
                quote = 0;
        } else if (c == '\'' || c == '"') {
            quote = c;
        } else if (c == ',') {
            PUSH(&pieces, slice_range(value, start, at));
            start = i;
        }
    }
    PUSH(&pieces, slice_from(value, start));
    if (quote || pieces.count > 64)
        return fold_fail(
            TEXT("lower-font-family-list"),
            TEXT("font-family expects at most 64 comma-separated CSS family names with balanced quotes"),
            error);
    struct slice_list folded = {};
    EACH (piece, pieces) {
        struct slice name = slice_trim(*piece);
        bool quoted = name.length && (name.at[0] == '\'' || name.at[0] == '"');
        if (quoted && name.length >= 2 && name.at[name.length - 1] == name.at[0]
            && !slice_contains(slice_range(name, 1, name.length - 1), character_text((uint32_t)name.at[0])))
            name = slice_range(name, 1, name.length - 1);
        else if (typeface_has_quote(name))
            return fold_fail(TEXT("lower-font-family-list"),
                             TEXT("a quoted CSS family name must occupy one whole list member"), error);
        // Stack lowering strips boundary double quotes from compiled names.
        if (name.length && (name.at[0] == '"' || name.at[name.length - 1] == '"'))
            return fold_fail(TEXT("lower-font-family-list"),
                             TEXT("double quote characters at the start or end of a font-family name are not "
                                  "implemented"),
                             error);
        if (!name.length || slice_contains(name, TEXT(";")) || slice_contains(name, TEXT("{"))
            || slice_contains(name, TEXT("}")))
            return fold_fail(TEXT("lower-font-family-list"),
                             TEXT("font-family expects nonempty CSS family names separated by commas"),
                             error);
        struct slice lower = slice_ascii_lower(name);
        if (!quoted && slice_in(lower, "cursive", "fantasy", "math", "emoji", "fangsong"))
            return fold_fail(
                TEXT("lower-font-family-generic"),
                format("CSS generic family `{}` has no native mapping in exact3; supported generics "
                       "are system-ui, ui-sans-serif, sans-serif, ui-serif, serif, ui-monospace, "
                       "monospace and ui-rounded",
                       name),
                error);
        if (!quoted && slice_in(lower, "inherit", "initial", "unset", "revert", "revert-layer"))
            return fold_fail(
                TEXT("lower-font-family-wide"),
                format("CSS-wide font-family value `{}` is not represented by plan stack ids; "
                       "`inherit` alone takes the surrounding text's family, or name an explicit "
                       "family list",
                       name),
                error);
        // The run-time rule (runner `runtime_family_members`) and the browser's.
        if (!quoted && !family_name_is_css_family_name(name))
            return fold_fail(
                TEXT("lower-font-family-list"),
                format("unquoted font-family name `{}` is not a sequence of CSS identifiers; quote it", name),
                error);
        bool generic = slice_in(lower, "system-ui", "ui-sans-serif", "sans-serif", "ui-serif", "serif",
                                "ui-monospace", "monospace", "ui-rounded");
        struct slice shown = name;
        if (quoted && generic)
            shown = format("\"{}\"", name);
        else if (!quoted && slice_equal_ignore_case(name, TEXT("-apple-system")))
            shown = TEXT("system-ui");
        else if (!quoted && generic)
            shown = lower;
        PUSH(&folded, shown);
    }
    *out = folded;
    return true;
}

// typeface.rs:415-446
struct measure_kind_option typeface_inferred(struct slice text, bool (*named)(void *context, struct slice),
                                             void *context) {
    text = slice_trim(text);
    if (slice_contains(text, TEXT("(")))
        return (struct measure_kind_option){};
    struct slice_list words = slice_split_whitespace(text);
    uint32_t at = 0;
    while (at < words.count && !typeface_sized(words.at[at], named, context))
        at++;
    bool found = at < words.count;
    bool before_ok = found;
    for (uint32_t i = 0; before_ok && i < at; i++)
        before_ok =
            slice_in(words.at[i], "italic", "oblique", "bold", "normal") || typeface_number(words.at[i]).some;
    // What follows the size and its line height is a family: no number, no
    // colour (a shadow's offsets and colour are not a type).
    bool after_ok = found;
    if (found) {
        uint32_t start = at + 1;
        if (!slice_contains(words.at[at], TEXT("/")) && start < words.count && slice_is(words.at[start], "/"))
            start = words.count - start >= 2 ? start + 2 : words.count;
        for (uint32_t i = start; after_ok && i < words.count; i++) {
            struct slice word = words.at[i];
            after_ok = !(word.length
                         && (is_ascii_digit(word.at[0]) || word.at[0] == '#' || word.at[0] == '-'
                             || word.at[0] == '.'));
        }
    }
    if (before_ok && after_ok && (words.count > 1 || slice_contains(words.at[0], TEXT("/"))))
        return (struct measure_kind_option){true, MEASURE_KIND_TYPE};
    bool family = typeface_has_quote(text) || typeface_split_commas(text).count > 1;
    return (struct measure_kind_option){family, MEASURE_KIND_FAMILY};
}

// typeface.rs:449-453
bool typeface_is_name(struct slice text) {
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == ' ' || text.at[i] == '/' || text.at[i] == ',' || text.at[i] == '"'
            || text.at[i] == '\'')
            return false;
    return !is_ascii_digit(text.at[0]) && text.at[0] != '.';
}

// typeface.rs:456-460
// The first whitespace-separated word of `text` and what follows it.
static struct slice_slice_pair typeface_split_word(struct slice text) {
    text = slice_trim_start(text);
    uint32_t end = text.length;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i;
        if (is_whitespace(next_code_point(text, &i))) {
            end = at;
            break;
        }
    }
    return (struct slice_slice_pair){slice_to(text, end), slice_from(text, end)};
}

// typeface.rs:463-478
// `text` split at its commas outside quotes.
static struct slice_list typeface_split_commas(struct slice text) {
    struct slice_list out = {};
    uint32_t start = 0, quote = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (quote) {
            if (c == quote)
                quote = 0;
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == ',') {
            PUSH(&out, slice_range(text, start, at));
            start = i;
        }
    }
    PUSH(&out, slice_from(text, start));
    return out;
}
