// engine/core-eval/src/strings.rs
#include "core-eval.h"

static double strings_scalar_length(struct slice text);

// The UTF-16 code units of well-formed text, as `encode_utf16` yields them.
static struct u16_list strings_units(struct slice text) {
    struct u16_list units = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (c < 0x10000) {
            PUSH(&units, (uint16_t)c);
            continue;
        }
        c -= 0x10000;
        PUSH(&units, (uint16_t)(0xD800 + (c >> 10)));
        PUSH(&units, (uint16_t)(0xDC00 + (c & 0x3FF)));
    }
    return units;
}

static bool strings_is_ascii(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((unsigned char)text.at[i] >= 0x80)
            return false;
    return true;
}

// Appends to the text built so far. The text is immutable, so this copies it.
static void strings_append(struct strings_built *self, struct slice piece) {
    self->out = slice_join(LIST_OF(struct slice_list, self->out, piece), (struct slice){});
}

// strings.rs:20-22
// String iteration visits each Unicode scalar once, including combining marks.
static double strings_scalar_length(struct slice text) {
    return slice_characters(text);
}

// strings.rs:25-32
bool strings_count_scalars(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    struct slice_option text = plan_value_as_str(top);
    if (!text.some) {
        *error = core_eval_step_mismatch(s, OPCODE_COUNT_SCALARS);
        return false;
    }
    *top = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = strings_scalar_length(text.value)};
    return true;
}

// strings.rs:38-58
int strings_order(struct slice a, struct slice b) {
    uint32_t min_len = a.length < b.length ? a.length : b.length;
    uint32_t i = 0;
    while (i < min_len && a.at[i] == b.at[i])
        i++;
    if (i == min_len)
        return (a.length > b.length) - (a.length < b.length);
    if ((unsigned char)a.at[i] < 0x80 && (unsigned char)b.at[i] < 0x80)
        return ((unsigned char)a.at[i] > (unsigned char)b.at[i])
               - ((unsigned char)a.at[i] < (unsigned char)b.at[i]);
    while (i > 0 && ((unsigned char)a.at[i] & 0xC0) == 0x80)
        i--;
    return u16_list_compare(strings_units(slice_range(a, i, a.length)),
                            strings_units(slice_range(b, i, b.length)));
}

// strings.rs:77-83
struct strings_built strings_built_new(size_t limit) {
    return (struct strings_built){.limit = limit};
}

// strings.rs:85-91
bool strings_built_keep(struct strings_built *self, uint32_t c, struct too_long *error) {
    if ((size_t)self->out.length + character_length(c) > self->limit) {
        *error = (struct too_long){};
        return false;
    }
    strings_append(self, character_text(c));
    return true;
}

// strings.rs:94-99
bool strings_built_settle(struct strings_built *self, struct too_long *error) {
    if (!self->pending.some)
        return true;
    self->pending = (struct u16_option){};
    return strings_built_keep(self, 0xFFFD, error);
}

// strings.rs:103-113
bool strings_built_text(struct strings_built *self, struct slice s, struct too_long *error) {
    if (!s.length)
        return true;
    if (!strings_built_settle(self, error))
        return false;
    if ((size_t)self->out.length + s.length > self->limit) {
        *error = (struct too_long){};
        return false;
    }
    strings_append(self, s);
    return true;
}

// strings.rs:115-134
bool strings_built_unit(struct strings_built *self, uint16_t u, struct too_long *error) {
    if (u >= 0xD800 && u <= 0xDBFF) {
        if (!strings_built_settle(self, error))
            return false;
        self->pending = (struct u16_option){true, u};
        return true;
    }
    if (u >= 0xDC00 && u <= 0xDFFF) {
        if (!self->pending.some)
            return strings_built_keep(self, 0xFFFD, error);
        uint16_t high = self->pending.value;
        self->pending = (struct u16_option){};
        uint32_t c = 0x10000 + (((uint32_t)high - 0xD800) << 10) + ((uint32_t)u - 0xDC00);
        return strings_built_keep(self, c, error);
    }
    if (!strings_built_settle(self, error))
        return false;
    return strings_built_keep(self, u, error);
}

// strings.rs:136-138
bool strings_built_units(struct strings_built *self, struct u16_list units, struct too_long *error) {
    EACH (u, units) {
        if (!strings_built_unit(self, *u, error))
            return false;
    }
    return true;
}

// strings.rs:140-143
bool strings_built_finish(struct strings_built self, struct slice *out, struct too_long *error) {
    if (!strings_built_settle(&self, error))
        return false;
    *out = self.out;
    return true;
}

// strings.rs:149-161
size_t strings_clamp(double index, size_t len) {
    double len_f = (double)len;
    double i = isnan(index) ? 0.0 : trunc(index);
    if (i < 0.0)
        return (size_t)fmax(len_f + i, 0.0);
    return (size_t)fmin(i, len_f);
}

// strings.rs:167-180
struct slice strings_slice(struct slice s, double start, double end) {
    if (strings_is_ascii(s)) {
        uint32_t from = strings_clamp(start, s.length);
        uint32_t to = strings_clamp(end, s.length);
        return slice_range(s, from, to > from ? to : from);
    }
    struct u16_list units = strings_units(s);
    uint32_t from = strings_clamp(start, units.count);
    uint32_t to = strings_clamp(end, units.count);
    if (from >= to)
        return (struct slice){};
    struct strings_built b = strings_built_new(SIZE_MAX);
    struct too_long ignored;
    strings_built_units(&b, SUBLIST(units, from, to), &ignored);
    struct slice out;
    if (!strings_built_finish(b, &out, &ignored))
        return (struct slice){};
    return out;
}

// strings.rs:193-222
struct strings_part_list strings_template(struct slice with) {
    struct strings_part_list parts = {};
    struct builder text = {};
    uint32_t i = 0;
    while (i < with.length) {
        uint32_t at = i;
        uint32_t c = next_code_point(with, &i);
        // A special character is ASCII, so its byte is the code point when it has one.
        uint8_t peek = i < with.length ? (uint8_t)with.at[i] : 0;
        if (c == '$' && peek == '$') {
            i++;
            put_byte(&text, '$');
            continue;
        }
        if (c != '$' || (peek != '&' && peek != '`' && peek != '\'')) {
            put(&text, slice_range(with, at, i));
            continue;
        }
        i++;
        struct slice literal = built(&text);
        if (literal.length) {
            struct strings_part piece = {.kind = STRINGS_PART_TEXT, .text = literal};
            PUSH(&parts, piece);
        }
        text = (struct builder){};
        struct strings_part part = {};
        part.kind = peek == '&' ? STRINGS_PART_MATCH : peek == '`' ? STRINGS_PART_BEFORE : STRINGS_PART_AFTER;
        PUSH(&parts, part);
    }
    struct slice rest = built(&text);
    if (rest.length) {
        struct strings_part piece = {.kind = STRINGS_PART_TEXT, .text = rest};
        PUSH(&parts, piece);
    }
    return parts;
}

// strings.rs:225-249
bool strings_escape_html(struct slice text, size_t limit, struct slice_option *out, struct too_long *error) {
    if (text.length > limit) {
        *error = (struct too_long){};
        return false;
    }
    struct strings_built built = strings_built_new(limit);
    uint32_t start = 0;
    for (uint32_t at = 0; at < text.length; at++) {
        struct slice entity;
        switch (text.at[at]) {
        case '&':
            entity = TEXT("&amp;");
            break;
        case '<':
            entity = TEXT("&lt;");
            break;
        case '>':
            entity = TEXT("&gt;");
            break;
        case '"':
            entity = TEXT("&quot;");
            break;
        case '\'':
            entity = TEXT("&#39;");
            break;
        default:
            continue;
        }
        if (!strings_built_text(&built, slice_range(text, start, at), error))
            return false;
        if (!strings_built_text(&built, entity, error))
            return false;
        start = at + 1;
    }
    if (start == 0) {
        *out = (struct slice_option){};
        return true;
    }
    if (!strings_built_text(&built, slice_range(text, start, text.length), error))
        return false;
    struct slice finished;
    if (!strings_built_finish(built, &finished, error))
        return false;
    *out = (struct slice_option){true, finished};
    return true;
}

// strings.rs:261-319
bool strings_replace_all_opt(struct slice s, struct slice find, struct slice with, size_t limit,
                             struct slice_option *out, struct too_long *error) {
    struct strings_built b = strings_built_new(limit);
    if (find.length && !slice_contains(with, TEXT("$"))) {
        uint32_t end = 0;
        for (uint32_t at = slice_find(s, find, 0); at != NONE; at = slice_find(s, find, at + find.length)) {
            if (!strings_built_text(&b, slice_range(s, end, at), error))
                return false;
            if (!strings_built_text(&b, with, error))
                return false;
            end = at + find.length;
        }
        if (end == 0) {
            if (s.length > limit) {
                *error = (struct too_long){};
                return false;
            }
            *out = (struct slice_option){};
            return true;
        }
        if (!strings_built_text(&b, slice_range(s, end, s.length), error))
            return false;
        struct slice finished;
        if (!strings_built_finish(b, &finished, error))
            return false;
        *out = (struct slice_option){true, finished};
        return true;
    }
    struct strings_part_list parts = strings_template(with);
    if (!find.length) {
        struct u16_list units = strings_units(s);
        for (uint32_t at = 0; at <= units.count; at++) {
            if (at > 0 && !strings_built_unit(&b, units.at[at - 1], error))
                return false;
            EACH (part, parts) {
                switch (part->kind) {
                case STRINGS_PART_TEXT:
                    if (!strings_built_text(&b, part->text, error))
                        return false;
                    break;
                case STRINGS_PART_BEFORE:
                    if (!strings_built_units(&b, SUBLIST(units, 0, at), error))
                        return false;
                    break;
                case STRINGS_PART_MATCH:
                    break;
                case STRINGS_PART_AFTER:
                    if (!strings_built_units(&b, SUBLIST(units, at, units.count), error))
                        return false;
                    break;
                }
            }
        }
        struct slice finished;
        if (!strings_built_finish(b, &finished, error))
            return false;
        *out = (struct slice_option){true, finished};
        return true;
    }
    // A non-empty `find` is well formed, so its matches begin and end on
    // character boundaries: the same matches as in UTF-16, found in UTF-8.
    uint32_t end = 0;
    for (uint32_t at = slice_find(s, find, 0); at != NONE; at = slice_find(s, find, at + find.length)) {
        if (!strings_built_text(&b, slice_range(s, end, at), error))
            return false;
        EACH (part, parts) {
            switch (part->kind) {
            case STRINGS_PART_TEXT:
                if (!strings_built_text(&b, part->text, error))
                    return false;
                break;
            case STRINGS_PART_BEFORE:
                if (!strings_built_text(&b, slice_to(s, at), error))
                    return false;
                break;
            case STRINGS_PART_MATCH:
                if (!strings_built_text(&b, find, error))
                    return false;
                break;
            case STRINGS_PART_AFTER:
                if (!strings_built_text(&b, slice_range(s, at + find.length, s.length), error))
                    return false;
                break;
            }
        }
        end = at + find.length;
    }
    if (!strings_built_text(&b, slice_range(s, end, s.length), error))
        return false;
    struct slice finished;
    if (!strings_built_finish(b, &finished, error))
        return false;
    *out = (struct slice_option){true, finished};
    return true;
}

// strings.rs:325-331
double strings_index_of(struct slice s, struct slice needle) {
    uint32_t at = slice_find(s, needle, 0);
    if (at == NONE)
        return -1.0;
    if (strings_is_ascii(slice_to(s, at)))
        return at;
    return strings_units(slice_to(s, at)).count;
}

// strings.rs:335-341
size_t core_eval_strings_pieces(struct slice s, struct slice sep) {
    if (!sep.length)
        return strings_is_ascii(s) ? s.length : strings_units(s).count;
    return slice_count(s, sep) + 1;
}

// strings.rs:347-359
struct slice_list strings_split(struct slice s, struct slice sep) {
    if (!sep.length) {
        struct slice_list pieces = {};
        struct u16_list units = strings_units(s);
        EACH (u, units) {
            bool lone = *u >= 0xD800 && *u <= 0xDFFF;
            PUSH(&pieces, character_text(lone ? 0xFFFD : *u));
        }
        return pieces;
    }
    return slice_split(s, sep);
}
