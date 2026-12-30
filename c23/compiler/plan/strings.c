// plan/src/strings.rs
#include "plan.h"

#define FRIDAY TEXT("MVdv")
#define SATURDAY TEXT("AFBHDJEGIQIRKWLYOMQASDSYarfaps")
#define SUNDAY                                                                                               \
    TEXT("AGASBDBRBSBTBWBZCACNCODMDOETGTGUHKHNIDILINISJMJOJPKEKHKRLAMHMMMOMTMXMZNINPPAPEPHPKPRPTPYSASGSVTHT" \
         "TTWUMUSVEVIWSYEZAZWafamasbnbocrdzengnguhehiidiiisiujajvkikmknkokslomlmrmtmyndnenrnvomorpaptqusasd" \
         "smsnssstsutatethtitntsugurvexhzazhzu")
#define SATURDAY_3 TEXT("ckblrcmidmznsyr")
#define SUNDAY_3                                                                                             \
    TEXT("ainapwbgcbhoblabrxccpcebchochrciccomcrjcrkcrlcrmcstcswcwddavdoiebufilflaguzhawhchhmnisckamkgpkiok" \
         "lnkokkxvlktluolutluymaimasmermghmicmnimohmusneznnpnsoosapqmrajrejrhgsaqsatsehshnshpsrstrvvmwwalxn" \
         "ryrlyue")
static const struct slice DAYS_1[] = {TEXT("mon"), TEXT("tue"), TEXT("wed"), TEXT("thu"),
                                      TEXT("fri"), TEXT("sat"), TEXT("sun")};
static const struct slice_list DAYS = {(void *)DAYS_1, 7, 0};

static struct slice_option strings_hour_cycle(struct slice extension);
static struct slice_option strings_tag_hour_cycle(struct slice tag);

// Whether a byte ends a text piece: a brace, a backslash or a NUL.
static bool strings_ends_text(char c) {
    return c == '{' || c == '}' || c == '\\' || c == '\0';
}

static struct strings_piece_slice_result strings_piece_ok(struct strings_piece piece) {
    return (struct strings_piece_slice_result){.ok = true, .value = piece};
}

static struct strings_piece_slice_result strings_piece_error(struct slice message) {
    return (struct strings_piece_slice_result){.error = message};
}

// The piece at the start of `*rest`, which moves past it. An error leaves `*rest` as it was.
static struct strings_piece_slice_result strings_next_piece(struct slice *rest) {
    uint32_t end = 0;
    while (end < rest->length && !strings_ends_text(rest->at[end]))
        end++;
    if (end > 0) {
        struct slice text = slice_to(*rest, end);
        *rest = slice_from(*rest, end);
        return strings_piece_ok((struct strings_piece){.kind = STRINGS_PIECE_TEXT, .text = text});
    }
    if (rest->at[0] == '\\') {
        if (rest->length < 2 || !(rest->at[1] == '{' || rest->at[1] == '}' || rest->at[1] == '\\'))
            return strings_piece_error(TEXT("invalid MF2 escape; escape only braces and backslashes"));
        struct slice text = slice_range(*rest, 1, 2);
        *rest = slice_from(*rest, 2);
        return strings_piece_ok((struct strings_piece){.kind = STRINGS_PIECE_TEXT, .text = text});
    }
    if (rest->at[0] != '{')
        return strings_piece_error(TEXT("unescaped closing brace or NUL in MF2 text"));
    if (slice_starts(*rest, TEXT("{{")))
        return strings_piece_error(TEXT("MF2 quoted pattern is not implemented"));
    uint32_t close = slice_find(*rest, TEXT("}"), 0);
    if (close == NONE)
        return strings_piece_error(TEXT("unclosed MF2 brace"));
    struct slice expression = slice_trim(slice_range(*rest, 1, close));
    if (slice_starts(expression, TEXT("#")) || slice_starts(expression, TEXT("/")))
        return strings_piece_error(TEXT("MF2 markup is not implemented"));
    if (slice_find(expression, TEXT(":"), 0) != NONE) {
        struct slice tail = slice_from(expression, slice_find(expression, TEXT(":"), 0));
        struct slice function = slice_split_whitespace(tail).at[0];
        return strings_piece_error(format("MF2 function `{}` is not implemented", function));
    }
    if (slice_contains(expression, TEXT(",")))
        return strings_piece_error(TEXT("plural/select syntax is not implemented; tables use MF2"));
    if (slice_contains(expression, TEXT("@")))
        return strings_piece_error(TEXT("MF2 attributes are not implemented"));
    struct slice name = expression;
    slice_strip_prefix(expression, TEXT("$"), &name);
    if (!strings_is_name(name))
        return strings_piece_error(
            TEXT("MF2 literal or expression is not implemented; use {$name} or {name}"));
    struct slice raw = slice_to(*rest, close + 1);
    *rest = slice_from(*rest, close + 1);
    return strings_piece_ok((struct strings_piece){.kind = STRINGS_PIECE_NAME, .name = {name, raw}});
}

// strings.rs:10-15
bool strings_validate_message(struct slice text, struct slice *error) {
    struct strings_piece_slice_result_list pieces = strings_pieces(text);
    EACH (piece, pieces)
        if (!piece->ok) {
            *error = piece->error;
            return false;
        }
    return true;
}

// strings.rs:18-23
struct slice_list strings_placeholders(struct slice text) {
    struct slice_list out = {};
    struct strings_piece_slice_result_list pieces = strings_pieces(text);
    EACH (piece, pieces)
        if (piece->ok && piece->value.kind == STRINGS_PIECE_NAME)
            PUSH(&out, piece->value.name.name);
    return out;
}

// strings.rs:27-47
struct slice_option strings_fill(struct slice text, struct slice_option (*value)(void *context, struct slice),
                                 void *context, size_t limit) {
    struct strings_piece_slice_result_list pieces = strings_pieces(text);
    struct builder out = {};
    size_t len = 0;
    EACH (piece, pieces) {
        if (!piece->ok)
            return (struct slice_option){};
        struct slice part;
        if (piece->value.kind == STRINGS_PIECE_TEXT) {
            part = piece->value.text;
        } else {
            struct slice_option filled = value(context, piece->value.name.name);
            part = filled.some ? filled.value : piece->value.name.raw;
        }
        len += part.length;
        if (len > limit)
            return (struct slice_option){};
        put(&out, part);
    }
    return (struct slice_option){true, built(&out)};
}

// strings.rs:49-54
bool strings_is_name(struct slice name) {
    if (!name.length || !(is_ascii_letter((unsigned char)name.at[0]) || name.at[0] == '_'))
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint8_t c = (uint8_t)name.at[i];
        if (!is_ascii_alphanumeric(c) && c != '_' && c != '-')
            return false;
    }
    return true;
}

// strings.rs:61-118
struct strings_piece_slice_result_list strings_pieces(struct slice text) {
    struct strings_piece_slice_result_list out = {};
    struct slice rest = text;
    while (rest.length) {
        struct strings_piece_slice_result result = strings_next_piece(&rest);
        PUSH(&out, result);
        if (!result.ok)
            break;
    }
    return out;
}

// strings.rs:123-135
// The hour cycle a locale's Unicode extension forces (`hc-h23` in `ca-gregory-hc-h23`): `h12` or
// `h23`, the two the format data carries; `h11` and `h24` force none.
static struct slice_option strings_hour_cycle(struct slice extension) {
    struct slice_list keys = slice_split(extension, TEXT("-"));
    for (uint32_t i = 0; i < keys.count; i++) {
        if (!slice_equal_ignore_case(keys.at[i], TEXT("hc")))
            continue;
        if (i + 1 == keys.count)
            return (struct slice_option){};
        struct slice cycle = keys.at[i + 1];
        if (slice_equal_ignore_case(cycle, TEXT("h12")))
            return (struct slice_option){true, TEXT("h12")};
        if (slice_equal_ignore_case(cycle, TEXT("h23")))
            return (struct slice_option){true, TEXT("h23")};
        return (struct slice_option){};
    }
    return (struct slice_option){};
}

// Whether `list`, cut into pieces as long as `item`, has `item` as one of them (`slice::chunks`).
static bool strings_chunks_have(struct slice list, struct slice item) {
    uint32_t width = item.length > 1 ? item.length : 1;
    for (uint32_t at = 0; at < list.length; at += width) {
        uint32_t end = at + width < list.length ? at + width : list.length;
        if (slice_equal(slice_range(list, at, end), item))
            return true;
    }
    return false;
}

// strings.rs:154-180
// The first day of the week where `tag` is from: 1 for Monday to 7 for Sunday, as
// `Temporal.PlainDate`'s `dayOfWeek` counts. The extension `-u-fw-mon` names a person's own.
uint8_t strings_first_day_of_week(struct slice tag) {
    struct slice name = tag, extension = {};
    struct slice before, after;
    if (slice_split_once(tag, TEXT("-u-"), &before, &after)) {
        name = before;
        extension = after;
    }
    struct slice chosen = {};
    struct slice_list keys = slice_split(extension, TEXT("-"));
    for (uint32_t i = 0; i < keys.count; i++) {
        if (slice_equal_ignore_case(keys.at[i], TEXT("fw"))) {
            if (i + 1 < keys.count)
                chosen = keys.at[i + 1];
            break;
        }
    }
    for (uint32_t i = 0; i < DAYS.count; i++)
        if (slice_equal_ignore_case(DAYS.at[i], chosen))
            return (uint8_t)(i + 1);

    struct slice_list parts = slice_split(name, TEXT("-"));
    struct slice code = slice_ascii_lower(parts.at[0]);
    for (uint32_t i = 1; i < parts.count && parts.at[i].length > 1; i++) {
        struct slice part = parts.at[i];
        if (part.length == 2 || (part.length == 3 && is_ascii_digit((unsigned char)part.at[0]))) {
            code = slice_ascii_upper(part);
            break;
        }
    }
    const struct slice *lists = code.length == 2 ? (const struct slice[]){FRIDAY, SATURDAY, SUNDAY}
                                                 : (const struct slice[]){{}, SATURDAY_3, SUNDAY_3};
    for (uint32_t i = 0; i < 3; i++)
        if (strings_chunks_have(lists[i], code))
            return (uint8_t)(5 + i);
    return 1;
}

// strings.rs:200-206
bool strings_valid_preference(struct slice tag) {
    if (!tag.length)
        return true;
    if (tag.length > 64)
        return false;
    EACH (part, slice_split(tag, TEXT("-"))) {
        if (!part->length)
            return false;
        for (uint32_t i = 0; i < part->length; i++)
            if (!is_ascii_alphanumeric((unsigned char)part->at[i]))
                return false;
    }
    return true;
}

// strings.rs:209-216
bool strings_is_language_tag(struct slice tag) {
    struct slice_list subtags = slice_split(tag, TEXT("-"));
    struct slice language = subtags.at[0];
    if (language.length < 2 || language.length > 8)
        return false;
    for (uint32_t i = 0; i < language.length; i++)
        if (!is_ascii_letter((unsigned char)language.at[i]))
            return false;
    for (uint32_t i = 1; i < subtags.count; i++) {
        struct slice part = subtags.at[i];
        if (part.length < 1 || part.length > 8)
            return false;
        for (uint32_t j = 0; j < part.length; j++)
            if (!is_ascii_alphanumeric((unsigned char)part.at[j]))
                return false;
    }
    return true;
}

// strings.rs:219-221
// The hour cycle `tag`'s Unicode extension forces (`en-US-u-hc-h23`).
static struct slice_option strings_tag_hour_cycle(struct slice tag) {
    uint32_t at = slice_find(tag, TEXT("-u-"), 0);
    if (at == NONE)
        return (struct slice_option){};
    return strings_hour_cycle(slice_from(tag, at + 3));
}

// strings.rs:228-233
// The format locale (LLP 1054.000.003 D6): the resolved table's whole name, then, apart by a
// space no tag holds, the hour cycle the viewer's regional format forces (`exactTime()`'s
// `formatLocale`, `en-US-u-hc-h23`), unless the table's own name forces one: `de h23`,
// `de-u-ca-gregory`.
struct slice strings_format_tag(struct slice table, struct slice format_locale) {
    struct slice_option cycle = strings_tag_hour_cycle(format_locale);
    if (cycle.some && !strings_tag_hour_cycle(table).some)
        return format("{} {}", table, cycle.value);
    return table;
}

// strings.rs:264-286
// Try every subtag prefix of each preferred language before moving to the next. A match for the
// base language also ends the search.
struct str_id_option plan_resolve_languages(const struct plan *self,
                                                                    struct slice_list languages) {
    const struct locales_row *base = FIRST(self->locales);
    if (!base)
        return (struct str_id_option){};
    EACH (language, languages) {
        struct slice tag = *language;
        if (!strings_valid_preference(tag))
            continue;
        for (;;) {
            EACH (row, self->locales)
                if (slice_equal_ignore_case(plan_str(self, row->name), tag))
                    return (struct str_id_option){true, row->name};
            struct slice prefix;
            if (!slice_rsplit_once(tag, TEXT("-"), &prefix, nullptr))
                break;
            tag = prefix;
        }
    }
    return (struct str_id_option){true, base->name};
}

// The table named `name`, compared exactly, or null.
static const struct locales_row *strings_find_locale(const struct plan *self, struct slice name) {
    EACH (row, self->locales)
        if (slice_equal(plan_str(self, row->name), name))
            return row;
    return nullptr;
}

// strings.rs:290-297
struct slice plan_direction_in(const struct plan *self, struct slice locale) {
    const struct locales_row *row = strings_find_locale(self, locale);
    return row && row->rtl ? TEXT("rtl") : TEXT("ltr");
}

// `key`'s text in the table `row`, found by a binary search over its sorted texts.
static struct slice_option strings_localized_in(const struct plan *self, const struct locales_row *row,
                                                struct slice key) {
    const struct texts_row *texts = self->texts.at + row->texts.start;
    uint32_t low = 0, high = row->texts.len;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = slice_compare(plan_str(self, texts[middle].key), key);
        if (order == 0)
            return (struct slice_option){true, plan_str(self, texts[middle].text)};
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return (struct slice_option){};
}

// strings.rs:301-314
struct slice_option plan_localized(const struct plan *self, struct slice locale, struct slice key) {
    const struct locales_row *row = strings_find_locale(self, locale);
    if (row) {
        struct slice_option found = strings_localized_in(self, row, key);
        if (found.some)
            return found;
    }
    const struct locales_row *base = FIRST(self->locales);
    return base ? strings_localized_in(self, base, key) : (struct slice_option){};
}

// strings.rs:320-332
// The format data of the table a format locale names (`format_tag`'s `de h23`), and the hour
// cycle it forces, `h12` or `h23`: the one after the space, else the table name's own (LLP
// 1054.000.003 D6). `None` for a table the plan does not have or that carries no data.
struct slice_slice_option_pair_option plan_format_data(const struct plan *self,
                                                                               struct slice locale) {
    struct slice table = locale;
    struct slice_option cycle = {};
    struct slice before, after;
    if (slice_split_once(locale, TEXT(" "), &before, &after)) {
        table = before;
        cycle = slice_in(after, "h12", "h23") ? (struct slice_option){true, after} : (struct slice_option){};
    } else {
        cycle = strings_tag_hour_cycle(locale);
    }
    const struct locales_row *row = strings_find_locale(self, table);
    if (!row)
        return (struct slice_slice_option_pair_option){};
    struct slice data = plan_str(self, row->format);
    if (!data.length)
        return (struct slice_slice_option_pair_option){};
    return (struct slice_slice_option_pair_option){true, {data, cycle}};
}

// The refusal of a row that names a bad reference.
static bool strings_bad(struct plan_error *error, struct slice table, uint32_t row, struct slice field) {
    *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table, row, field}};
    return false;
}

// strings.rs:336-409
bool plan_validate_texts(const struct plan *self, struct plan_error *error) {
    if (self->date_styles.count
        && !(self->date_styles.count == 1 && self->date_styles.at[0].mask > 0
             && self->date_styles.at[0].mask < 1u << GENERATED_DATE_STYLES.count))
        return strings_bad(error, TEXT("date_styles"), 0, TEXT("mask"));
    if (self->locale.some) {
        const struct slots_row *slot = plan_slot(self, self->locale.value);
        if (plan_type(self, slot->ty)->kind != TYPE_KIND_STRING || slot->owner.some || !self->locales.count)
            return strings_bad(error, TEXT("header"), 0, TEXT("locale"));
    } else if (self->locales.count) {
        return strings_bad(error, TEXT("locales"), 0, TEXT("name"));
    }
    // The format slot comes with format data in every row, as the compiler bakes it (LLP 1054.000.003 D6).
    uint32_t formats = 0;
    EACH (row, self->locales)
        if (plan_str(self, row->format).length)
            formats++;
    if (self->format.some) {
        const struct slots_row *slot = plan_slot(self, self->format.value);
        if (plan_type(self, slot->ty)->kind != TYPE_KIND_STRING || slot->owner.some || slot->late
            || slot->persist || (self->locale.some && self->locale.value == self->format.value)
            || formats != self->locales.count || formats == 0)
            return strings_bad(error, TEXT("header"), 0, TEXT("format"));
    } else if (formats > 0) {
        return strings_bad(error, TEXT("locales"), 0, TEXT("format"));
    }
    for (uint32_t i = 0; i < self->locales.count; i++) {
        const struct locales_row *row = &self->locales.at[i];
        struct slice name = plan_str(self, row->name);
        bool repeated = false;
        for (uint32_t j = 0; j < i && !repeated; j++)
            repeated = slice_equal_ignore_case(plan_str(self, self->locales.at[j].name), name);
        if (!name.length || repeated)
            return strings_bad(error, TEXT("locales"), i, TEXT("name"));
        const struct texts_row *texts = self->texts.at + row->texts.start;
        for (uint32_t j = 0; j < row->texts.len; j++) {
            struct slice ignored;
            if (!strings_validate_message(plan_str(self, texts[j].text), &ignored))
                return strings_bad(error, TEXT("locales"), i, TEXT("texts"));
        }
        for (uint32_t j = 0; j + 1 < row->texts.len; j++)
            if (slice_compare(plan_str(self, texts[j].key), plan_str(self, texts[j + 1].key)) >= 0)
                return strings_bad(error, TEXT("locales"), i, TEXT("texts"));
    }
    return true;
}
