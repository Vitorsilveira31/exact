// forma/src/icon.rs
#include "forma.h"

// A name's bytes: lowercase ASCII letters, digits and `extra`.
static bool icon_name_bytes(struct slice text, uint8_t extra) {
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t b = (uint8_t)text.at[i];
        if (!is_ascii_lower(b) && !is_ascii_digit(b) && b != extra)
            return false;
    }
    return true;
}

// An SVG's path: a `.svg` file under `assets/`, with no empty, `.` or `..` part, no leading
// `/`, and no Windows separator or drive, which would leave `assets/`.
static bool icon_svg_path(struct slice text) {
    if (!slice_ends(text, TEXT(".svg")) || slice_starts(text, TEXT("/")))
        return false;
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == '\\' || text.at[i] == ':')
            return false;
    }
    struct slice_list pieces = slice_split(text, TEXT("/"));
    EACH (piece, pieces) {
        if (!piece->length || slice_is(*piece, ".") || slice_is(*piece, ".."))
            return false;
    }
    return true;
}

// The refusal of an icon token, at its name.
static struct forma_diagnostic icon_at(const struct syntax_token *t, struct slice id, struct slice message) {
    return forma_diagnostic_new(id, message, t->name.line, t->name.col);
}

// icon.rs:37-114
bool icon_sources(struct slice value, struct slice_option_x3 *out, struct slice *error) {
    struct slice rest = {}, inner = {};
    if (!slice_strip_prefix(slice_trim(value), TEXT("icon("), &rest)
        || !slice_strip_suffix(rest, TEXT(")"), &inner)) {
        *error = TEXT("an icon is `icon(sf \"…\", material \"…\", svg \"…\")`");
        return false;
    }
    *out = (struct slice_option_x3){};
    if (!slice_trim(inner).length) {
        *error = TEXT("an icon has an `sf` or an `svg` source: `icon(sf \"bubble.left\")`");
        return false;
    }
    // Its sources: commas outside the quotes. Quotes and commas are ASCII, so their bytes never
    // fall inside a longer character.
    struct slice_list parts = {};
    bool quoted = false;
    uint32_t start = 0;
    for (uint32_t i = 0; i < inner.length; i++) {
        char c = inner.at[i];
        if (c == '"')
            quoted = !quoted;
        else if (c == ',' && !quoted) {
            PUSH(&parts, slice_range(inner, start, i));
            start = i + 1;
        }
    }
    PUSH(&parts, slice_from(inner, start));
    EACH (item, parts) {
        struct slice part = slice_trim(*item), key = part, rest_of_part = {};
        // The key ends at the first whitespace character.
        for (uint32_t i = 0; i < part.length;) {
            uint32_t at = i;
            if (is_whitespace(next_code_point(part, &i))) {
                key = slice_to(part, at);
                rest_of_part = slice_from(part, i);
                break;
            }
        }
        rest_of_part = slice_trim(rest_of_part);
        struct slice body = {}, text = {};
        if (!slice_strip_prefix(rest_of_part, TEXT("\""), &body)
            || !slice_strip_suffix(body, TEXT("\""), &text) || !text.length
            || slice_contains(text, TEXT("\""))) {
            *error = format("`{}`: a source is a key and a quoted name, `sf \"bubble.left\"`", part);
            return false;
        }
        uint32_t slot = 0;
        bool ok = false;
        if (slice_is(key, "sf")) {
            slot = 0;
            ok = icon_name_bytes(text, '.');
        } else if (slice_is(key, "material")) {
            slot = 1;
            ok = icon_name_bytes(text, '_');
        } else if (slice_is(key, "svg")) {
            slot = 2;
            ok = icon_svg_path(text);
        } else {
            *error = format("`{}`: an icon's sources are `sf`, `material` and `svg`", key);
            return false;
        }
        if (!ok) {
            if (slot == 0)
                *error = format("`{}` is no SF Symbol's name (`bubble.left`)", text);
            else if (slot == 1)
                *error = format("`{}` is no Material Symbol's name (`chat_bubble`)", text);
            else
                *error = format("`{}`: an SVG is a `.svg` file under the app's `assets/`, by its path there "
                                "(`icons/reply.svg`)",
                                text);
            return false;
        }
        if (out->at[slot].some) {
            *error = format("`{}` is written twice", key);
            return false;
        }
        out->at[slot] = (struct slice_option){true, text};
    }
    if (!out->at[0].some && !out->at[2].some) {
        *error =
            TEXT("an icon has an `sf` or an `svg` source: a `material` name is an annotation, which no host "
                 "draws");
        return false;
    }
    return true;
}

// icon.rs:117-119
bool icon_misplaced(const struct syntax_token *t) {
    return (t->kind.some && slice_is(t->kind.value, "icon"))
           || slice_starts(slice_trim_start(t->value.value), TEXT("icon("));
}

// icon.rs:125-180
void icon_aliased(struct syntax_token_list *icons) {
    // Each alias names an icon; followed once, iteratively, every icon on the way kept (a
    // pass per alias, each scanning every icon, was cubic in a chain). A name two icons share
    // (which the check refuses) takes the first that is an icon.
    struct bool_list valid = {};
    for (uint32_t k = 0; k < icons->count; k++) {
        struct slice_option_x3 sources_out = {};
        struct slice error = {};
        PUSH(&valid, icon_sources(icons->at[k].value.value, &sources_out, &error));
    }
    struct slice_size_map named = {};
    for (uint32_t k = 0; k < icons->count; k++) {
        bool fresh = false;
        size_t *first = slice_size_map_entry(&named, icons->at[k].name.value, &fresh);
        if (fresh || (!valid.at[*first] && valid.at[k]))
            *first = k;
    }
    // The icon each one's value comes from: known, or none (a cycle, or a name no icon has).
    // `known` tells a not yet known source from a known none.
    struct bool_list known = {};
    struct size_option_list source = {};
    struct bool_list on_path = {};
    for (uint32_t k = 0; k < icons->count; k++) {
        PUSH(&known, false);
        PUSH(&source, (struct size_option){});
        PUSH(&on_path, false);
    }
    for (uint32_t start = 0; start < icons->count; start++) {
        struct size_list path = {};
        size_t at = start;
        struct size_option found = {};
        for (;;) {
            if (known.at[at]) {
                found = source.at[at];
                break;
            }
            if (valid.at[at]) {
                found = (struct size_option){true, at};
                break;
            }
            struct slice name = slice_trim(icons->at[at].value.value);
            if (slice_contains(name, TEXT("(")) || on_path.at[at])
                break;
            on_path.at[at] = true;
            PUSH(&path, at);
            size_t *next = slice_size_map_get(named, name);
            if (!next)
                break;
            at = *next;
        }
        EACH (k, path) {
            on_path.at[*k] = false;
            known.at[*k] = true;
            source.at[*k] = found;
        }
        if (!known.at[start]) {
            known.at[start] = true;
            source.at[start] = found;
        }
    }
    struct syntax_at_slice_list values = {};
    for (uint32_t k = 0; k < icons->count; k++)
        PUSH(&values, icons->at[k].value);
    for (uint32_t k = 0; k < icons->count; k++) {
        // Its line too: the SVG is read beside the file it is written in.
        if (source.at[k].some && source.at[k].value != k)
            icons->at[k].value = values.at[source.at[k].value];
    }
}

// icon.rs:184-246
struct icon_icon_list_forma_diagnostic_list_pair icon_check(struct syntax_token_list icons,
                                                            struct syntax_token_list tokens) {
    struct icon_icon_list out = {};
    struct forma_diagnostic_list errors = {};
    // The names declared so far, once each.
    struct slice_set names = {};
    EACH (x, tokens)
        slice_set_add(&names, x->name.value);
    EACH (t, icons) {
        struct slice name = t->name.value;
        if (!slice_set_add(&names, name)) {
            PUSH(&errors, icon_at(t, TEXT("forma-duplicate"), format("`{}` is declared twice", name)));
            continue;
        }
        // Dotted, so no dial, role, CSS colour or keyword is spelled as one.
        if (!slice_contains(name, TEXT("."))) {
            PUSH(&errors,
                 icon_at(t, TEXT("forma-icon-name"),
                         format("`{}`: an icon's name is dotted (`icon.{}`), so no dial, role or CSS word is "
                                "spelled as one",
                                name, name)));
            continue;
        }
        if (t->kind.some && !slice_is(t->kind.value, "icon")) {
            PUSH(&errors,
                 icon_at(t, TEXT("forma-kind"), format("`{}`: an `icons` block holds icon tokens", name)));
            continue;
        }
        if (t->whens.count) {
            PUSH(&errors,
                 icon_at(t, TEXT("forma-icon-axis"),
                         format("`{}`: an icon has one source per platform, so no `when` (vary the row's "
                                "symbol instead)",
                                name)));
            continue;
        }
        struct slice_option_x3 sources_out = {};
        struct slice error = {};
        if (icon_sources(t->value.value, &sources_out, &error)) {
            struct icon_icon icon = {
                .name = name,
                .sf = sources_out.at[0],
                .material = sources_out.at[1],
                .svg = sources_out.at[2],
                .line = t->name.line,
                .written = t->value.line,
                .col = t->name.col,
            };
            PUSH(&out, icon);
        } else {
            PUSH(&errors, forma_diagnostic_new(TEXT("forma-kind"), error, t->value.line, t->value.col));
        }
    }
    EACH (t, tokens) {
        if (icon_misplaced(t))
            PUSH(&errors, icon_at(t, TEXT("forma-kind"),
                                  format("`{}`: an icon token is declared under `icons`", t->name.value)));
    }
    return (struct icon_icon_list_forma_diagnostic_list_pair){out, errors};
}
