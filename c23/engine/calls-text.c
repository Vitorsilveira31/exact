// The text functions of an app's expressions: conversion, trimming, case, search,
// replacement, splitting, escaping, encoding, normal forms and grapheme clusters.
#include "calls.h"
#include "number.h"
#include "unicode.h"
#include "../compiler/base/base.h"
#include "../compiler/stdlib/stdlib.h"
#include "../compiler/location/location.h"

// Text built piece by piece as well-formed UTF-8 (LLP 1088 D2). A high surrogate
// waits for the unit after it; one that nothing completes is U+FFFD, as is a lone
// low surrogate. `high` is zero when no high surrogate waits.
struct well_formed {
    struct builder out;
    uint32_t high;
};

static bool well_keep(struct well_formed *w, uint32_t code) {
    if (w->out.length + character_length(code) > MAX_TEXT) return false;
    put_code_point(&w->out, code);
    return true;
}

static bool well_settle(struct well_formed *w) {
    if (!w->high) return true;
    w->high = 0;
    return well_keep(w, 0xfffd);
}

static bool well_text(struct well_formed *w, struct slice text) {
    if (!text.length) return true;
    if (!well_settle(w)) return false;
    if (w->out.length + text.length > MAX_TEXT) return false;
    put(&w->out, text);
    return true;
}

static bool well_unit(struct well_formed *w, uint32_t unit) {
    if (unit >= 0xd800 && unit <= 0xdbff) {
        if (!well_settle(w)) return false;
        w->high = unit;
        return true;
    }
    if (unit >= 0xdc00 && unit <= 0xdfff) {
        if (!w->high) return well_keep(w, 0xfffd);
        uint32_t code = 0x10000 + ((w->high - 0xd800) << 10) + (unit - 0xdc00);
        w->high = 0;
        return well_keep(w, code);
    }
    if (!well_settle(w)) return false;
    return well_keep(w, unit);
}

static bool well_units(struct well_formed *w, const uint16_t *units, uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        if (!well_unit(w, units[i])) return false;
    return true;
}

static bool well_finish(struct well_formed *w, struct slice *out) {
    if (!well_settle(w)) return false;
    *out = built(&w->out);
    return true;
}

// The UTF-16 units of `text`, in an array of the arena that has room for one more.
static uint16_t *utf16_units(struct slice text, uint32_t *count) {
    *count = utf16_length(text);
    uint16_t *units = allocate(sizeof *units * (*count + 1));
    uint32_t n = 0;
    for (uint32_t offset = 0; offset < text.length;) {
        uint32_t code = next_code_point(text, &offset);
        if (code < 0x10000) {
            units[n++] = (uint16_t)code;
        } else {
            units[n++] = (uint16_t)(0xd800 + ((code - 0x10000) >> 10));
            units[n++] = (uint16_t)(0xdc00 + ((code - 0x10000) & 0x3ff));
        }
    }
    return units;
}

// Gives `part` of `text`, which shares its storage when it is all of it.
static bool give_part(struct call *c, struct slice text, struct slice part, struct value *out) {
    if (slice_equal(part, text)) return give_first(c, out);
    return give_text(c, part, out);
}

// Gives a mapped text, which refuses when the mapping passes the bound.
static bool give_mapped(struct call *c, struct slice text, struct slice_option mapped, struct value *out) {
    if (!mapped.some) return refuse_call(c, TRAP_STRING_TOO_LONG);
    return give_part(c, text, mapped.value, out);
}

bool call_to_string(struct call *c, struct value *out) {
    const struct value *v = &c->arguments[0];
    switch (v->kind) {
    case STRING: return give_first(c, out);
    case NUMBER: {
        struct builder b = {};
        put_number(&b, v->number);
        *out = built_value(&b);
        return true;
    }
    case BOOL: return give_text(c, v->truth ? TEXT("true") : TEXT("false"), out);
    default: return refuse_call(c, TRAP_TYPE_MISMATCH);
    }
}

bool call_trim(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_part(c, text, text_trim(text), out);
}

bool call_to_lower_case(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_mapped(c, text, text_lowercase_bounded(text, MAX_TEXT), out);
}

bool call_to_upper_case(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_mapped(c, text, text_uppercase_bounded(text, MAX_TEXT), out);
}

bool call_starts_with(struct call *c, struct value *out) {
    struct slice text, prefix;
    if (!text_argument(c, 0, &text) || !text_argument(c, 1, &prefix)) return false;
    return give_bool(slice_starts(text, prefix), out);
}

bool call_ends_with(struct call *c, struct value *out) {
    struct slice text, suffix;
    if (!text_argument(c, 0, &text) || !text_argument(c, 1, &suffix)) return false;
    return give_bool(slice_ends(text, suffix), out);
}

// A replacement read once (GetSubstitution for a string pattern, which has no
// captures): `$$` is `$`, `$&` the match, `` $` `` what precedes it and `$'` what
// follows it. Every other `$` is itself.
enum replacement_kind : uint8_t {
    REPLACEMENT_TEXT,
    REPLACEMENT_BEFORE,
    REPLACEMENT_MATCH,
    REPLACEMENT_AFTER
};
struct replacement_part {
    enum replacement_kind kind;
    struct slice text;
};

static uint32_t parse_replacement(struct slice with, struct replacement_part *parts) {
    uint32_t count = 0, start = 0;
    for (uint32_t i = 0; i + 1 < with.length; i++) {
        if (with.at[i] != '$') continue;
        char next = with.at[i + 1];
        if (next == '$') {
            parts[count++] = (struct replacement_part){REPLACEMENT_TEXT, {with.at + start, i + 1 - start}};
            start = i + 2;
            i++;
            continue;
        }
        enum replacement_kind kind;
        if (next == '&')
            kind = REPLACEMENT_MATCH;
        else if (next == '`')
            kind = REPLACEMENT_BEFORE;
        else if (next == '\'')
            kind = REPLACEMENT_AFTER;
        else
            continue;
        if (i > start)
            parts[count++] = (struct replacement_part){REPLACEMENT_TEXT, {with.at + start, i - start}};
        parts[count++] = (struct replacement_part){kind, {}};
        start = i + 2;
        i++;
    }
    if (start < with.length)
        parts[count++] = (struct replacement_part){REPLACEMENT_TEXT, {with.at + start, with.length - start}};
    return count;
}

// Every match of a non-empty `find` is replaced, left to right and none overlapping.
static bool replace_matches(struct well_formed *w, struct slice text, struct slice find,
                            const struct replacement_part *parts, uint32_t count) {
    uint32_t end = 0;
    for (uint32_t at = slice_find(text, find, 0); at != NONE; at = slice_find(text, find, end)) {
        if (!well_text(w, (struct slice){text.at + end, at - end})) return false;
        for (uint32_t i = 0; i < count; i++) {
            const struct replacement_part *part = &parts[i];
            bool kept;
            switch (part->kind) {
            case REPLACEMENT_TEXT: kept = well_text(w, part->text); break;
            case REPLACEMENT_BEFORE: kept = well_text(w, (struct slice){text.at, at}); break;
            case REPLACEMENT_MATCH: kept = well_text(w, find); break;
            default: kept = well_text(w, slice_from(text, at + find.length)); break;
            }
            if (!kept) return false;
        }
        end = at + find.length;
    }
    return well_text(w, slice_from(text, end));
}

// An empty `find` matches at every UTF-16 boundary, between the halves of a pair too.
static bool replace_boundaries(struct well_formed *w, struct slice text, const struct replacement_part *parts,
                               uint32_t count) {
    uint32_t total;
    const uint16_t *units = utf16_units(text, &total);
    for (uint32_t at = 0; at <= total; at++) {
        if (at > 0 && !well_unit(w, units[at - 1])) return false;
        for (uint32_t i = 0; i < count; i++) {
            const struct replacement_part *part = &parts[i];
            bool kept;
            switch (part->kind) {
            case REPLACEMENT_TEXT: kept = well_text(w, part->text); break;
            case REPLACEMENT_BEFORE: kept = well_units(w, units, at); break;
            case REPLACEMENT_MATCH: kept = true; break;
            default: kept = well_units(w, units + at, total - at); break;
            }
            if (!kept) return false;
        }
    }
    return true;
}

bool call_replace_all(struct call *c, struct value *out) {
    struct slice text, find, with;
    if (!text_argument(c, 0, &text) || !text_argument(c, 1, &find) || !text_argument(c, 2, &with))
        return false;
    // Without a match and without `$` in the replacement, the text is unchanged and keeps its object.
    if (find.length && slice_find(with, TEXT("$"), 0) == NONE && slice_find(text, find, 0) == NONE)
        return give_first(c, out);
    struct replacement_part *parts = allocate(sizeof *parts * (with.length + 2));
    uint32_t count = parse_replacement(with, parts);
    struct well_formed w = {};
    bool kept = find.length ? replace_matches(&w, text, find, parts, count)
                            : replace_boundaries(&w, text, parts, count);
    struct slice made;
    if (!kept || !well_finish(&w, &made)) return refuse_call(c, TRAP_STRING_TOO_LONG);
    return give_text(c, made, out);
}

bool call_split(struct call *c, struct value *out) {
    struct slice text, sep;
    if (!text_argument(c, 0, &text) || !text_argument(c, 1, &sep)) return false;
    if (!sep.length) {
        uint32_t count = utf16_length(text);
        if (!spend(c, count)) return false;
        struct items *made = items_new(count);
        uint32_t index = 0;
        for (uint32_t offset = 0; offset < text.length;) {
            uint32_t code = next_code_point(text, &offset);
            struct builder piece = {};
            if (code < 0x10000) {
                put_code_point(&piece, code);
                made->at[index++] = built_value(&piece);
            } else {
                // Each half of an astral character is one unit, which is not a scalar value.
                for (int half = 0; half < 2; half++) {
                    put_code_point(&piece, 0xfffd);
                    made->at[index++] = built_value(&piece);
                }
            }
        }
        return give_collection(c, finish_items(LIST, made), out);
    }
    uint32_t count = 1, from = 0;
    for (uint32_t at = slice_find(text, sep, 0); at != NONE; at = slice_find(text, sep, from)) {
        count++;
        from = at + sep.length;
    }
    if (!spend(c, count)) return false;
    struct items *made = items_new(count);
    uint32_t start = 0, index = 0;
    for (uint32_t at = slice_find(text, sep, 0); at != NONE; at = slice_find(text, sep, start)) {
        made->at[index++] = text_value((struct slice){text.at + start, at - start});
        start = at + sep.length;
    }
    made->at[index] = text_value(slice_from(text, start));
    return give_collection(c, finish_items(LIST, made), out);
}

static struct slice html_entity(char byte) {
    switch (byte) {
    case '&': return TEXT("&amp;");
    case '<': return TEXT("&lt;");
    case '>': return TEXT("&gt;");
    case '"': return TEXT("&quot;");
    case '\'': return TEXT("&#39;");
    default: return (struct slice){};
    }
}

bool call_escape_html(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    if (text.length > MAX_TEXT) return refuse_call(c, TRAP_STRING_TOO_LONG);
    struct well_formed w = {};
    uint32_t start = 0;
    bool escaped = false;
    for (uint32_t at = 0; at < text.length; at++) {
        struct slice entity = html_entity(text.at[at]);
        if (!entity.length) continue;
        if (!well_text(&w, (struct slice){text.at + start, at - start}) || !well_text(&w, entity))
            return refuse_call(c, TRAP_STRING_TOO_LONG);
        start = at + 1;
        escaped = true;
    }
    if (!escaped) return give_first(c, out);
    struct slice made;
    if (!well_text(&w, slice_from(text, start)) || !well_finish(&w, &made))
        return refuse_call(c, TRAP_STRING_TOO_LONG);
    return give_text(c, made, out);
}

bool call_encode_uri_component(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_text(c, url_encode_uri_component(text), out);
}

bool call_encode_route_segment(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    struct slice encoded;
    struct model_refusal error = {};
    if (!url_encode_route_segment(text, &encoded, &error)) return refuse_call(c, TRAP_PATH_PARAMETER);
    return give_text(c, encoded, out);
}

bool call_normalize(struct call *c, struct value *out) {
    struct slice text, name;
    if (!text_argument(c, 1, &name)) return false;
    struct unicode_form_option form = unicode_form_from_name(name);
    if (!form.some) return refuse_call(c, TRAP_TYPE_MISMATCH);
    if (!text_argument(c, 0, &text)) return false;
    return give_mapped(c, text, unicode_normalize(text, form.value, MAX_TEXT), out);
}

bool call_fold_accents(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_mapped(c, text, unicode_fold_accents(text, MAX_TEXT), out);
}

// The grapheme clusters of `text` as records of the cluster and its UTF-16 index.
bool call_graphemes(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    uint32_t count = 0;
    for (uint32_t at = 0; at < text.length; count++)
        at = grapheme_end(text, at);
    if (!spend(c, count)) return false;
    struct items *made = items_new(count);
    uint32_t start = 0, units = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t end = grapheme_end(text, start);
        struct slice segment = {text.at + start, end - start};
        struct value fields[2] = {text_value(segment), number_value((double)units)};
        made->at[i] = collect(RECORD, fields, 2);
        units += utf16_length(segment);
        start = end;
    }
    return give_collection(c, finish_items(LIST, made), out);
}

// The first `count` grapheme clusters, as `firstGraphemes` takes them: a fraction
// truncates, and NaN or a negative count takes none.
static struct slice first_graphemes_of(struct slice text, double count) {
    uint64_t left = 0;
    if (count >= 18446744073709551615.0)
        left = UINT64_MAX;
    else if (count > 0)
        left = (uint64_t)count;
    struct grapheme_state state = {};
    for (uint32_t at = 0; at < text.length;) {
        uint32_t before = at;
        if (grapheme_advance(&state, next_code_point(text, &at))) {
            if (!left) return (struct slice){text.at, before};
            left--;
        }
    }
    return text;
}

bool call_first_graphemes(struct call *c, struct value *out) {
    double count;
    struct slice text;
    if (!number_argument(c, 1, &count) || !text_argument(c, 0, &text)) return false;
    return give_part(c, text, first_graphemes_of(text, count), out);
}

bool call_is_ideographic(struct call *c, struct value *out) {
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_bool(unicode_is_ideographic(text), out);
}
