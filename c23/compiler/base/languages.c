// Locale direction and caseless names, as icu_locale, icu_casemap and icu_normalizer 2.4.0 give them.
#include "outside.h"
#include "../../engine/unicode.h"
#include <stdlib.h>

struct fold_entry {
    uint32_t code;
    uint8_t count;
    uint32_t to[3];
};
struct region_exception {
    const char *language, *region;
    bool rtl;
};
#include "languages-data.h"
#include "languages-fold-data.h"

// ---- subtags (icu_locale_core 2.4.0: the subtag classes of a locale identifier) -----------------

static bool every(struct slice text, bool (*test)(uint32_t)) {
    for (uint32_t i = 0; i < text.length; i++)
        if (!test((unsigned char)text.at[i])) return false;
    return true;
}

static bool is_language(struct slice text) {
    return (text.length == 2 || text.length == 3) && every(text, is_ascii_letter);
}

static bool is_script(struct slice text) {
    return text.length == 4 && every(text, is_ascii_letter);
}

static bool is_region(struct slice text) {
    return (text.length == 2 && every(text, is_ascii_letter))
           || (text.length == 3 && every(text, is_ascii_digit));
}

// Four characters only when the first is a digit.
static bool is_variant(struct slice text) {
    return text.length >= 4 && text.length <= 8 && every(text, is_ascii_alphanumeric)
           && (text.length != 4 || is_ascii_digit((unsigned char)text.at[0]));
}

// An extension subtag of two to eight characters; the locale parser's `Subtag`.
static bool is_subtag(struct slice text) {
    return text.length >= 2 && text.length <= 8 && every(text, is_ascii_alphanumeric);
}

static bool is_attribute(struct slice text) {
    return text.length >= 3 && text.length <= 8 && every(text, is_ascii_alphanumeric);
}

static bool is_unicode_key(struct slice text) {
    return text.length == 2 && is_ascii_alphanumeric((unsigned char)text.at[0])
           && is_ascii_letter((unsigned char)text.at[1]);
}

static bool is_transform_key(struct slice text) {
    return text.length == 2 && is_ascii_letter((unsigned char)text.at[0])
           && is_ascii_digit((unsigned char)text.at[1]);
}

// A transform value has three to eight characters, as the transform grammar's TYPE_LENGTH.
static bool is_transform_value(struct slice text) {
    return text.length >= 3 && text.length <= 8 && every(text, is_ascii_alphanumeric);
}

// ---- parsing a locale -----------------------------------------------------------------------------

// The subtags of a text split at each '-', empty ones included, read in order.
struct cursor {
    struct slice_list subtags;
    uint32_t at;
};

static bool cursor_at_end(const struct cursor *c) {
    return c->at >= c->subtags.count;
}

static struct slice cursor_peek(const struct cursor *c) {
    return c->subtags.at[c->at];
}

static void cursor_skip(struct cursor *c) {
    c->at++;
}

struct identity {
    struct slice language, script, region;
    bool has_script, has_region;
};

// `Locale` reads the identifier and stops at a one-character subtag, which starts the extensions.
// `Partial` (the transform's language) also stops at a subtag it does not know, instead of refusing.
enum identity_mode { ID_LOCALE, ID_PARTIAL };

// A variant is at most eight alphanumeric characters, so its lower case letters, one byte each, fit
// in a word, and no byte is zero.
static uint64_t variant_key(struct slice variant) {
    uint64_t key = 0;
    for (uint32_t i = 0; i < variant.length; i++)
        key |= (uint64_t)ascii_lower((unsigned char)variant.at[i]) << (8 * i);
    return key;
}

static int compare_keys(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

// Whether two variants are equal ignoring case. The keys are sorted, so the check is n log n.
static bool has_repeated_variant(struct slice_list variants) {
    if (variants.count < 2) return false;
    uint64_t *keys = allocate(variants.count * sizeof *keys);
    for (uint32_t i = 0; i < variants.count; i++)
        keys[i] = variant_key(variants.at[i]);
    qsort(keys, variants.count, sizeof *keys, compare_keys);
    for (uint32_t i = 1; i < variants.count; i++)
        if (keys[i] == keys[i - 1]) return true;
    return false;
}

// Where the identifier has got to: before a script, after a script or region, or among variants.
enum identity_position { AT_SCRIPT, AT_REGION, AT_VARIANT };

static bool read_identity(struct cursor *c, enum identity_mode mode, struct identity *id) {
    if (cursor_at_end(c) || !is_language(cursor_peek(c))) return false;
    id->language = cursor_peek(c);
    cursor_skip(c);
    struct slice_list variants = {};
    enum identity_position position = AT_SCRIPT;
    while (!cursor_at_end(c)) {
        struct slice s = cursor_peek(c);
        if (s.length == 1) break;
        if (position == AT_SCRIPT && is_script(s)) {
            id->script = s;
            id->has_script = true;
            position = AT_REGION;
        } else if (position != AT_VARIANT && is_region(s)) {
            id->region = s;
            id->has_region = true;
            position = AT_VARIANT;
        } else if (is_variant(s)) {
            PUSH(&variants, s);
            position = AT_VARIANT;
        } else if (mode == ID_PARTIAL) {
            break;
        } else {
            return false;
        }
        cursor_skip(c);
    }
    return !has_repeated_variant(variants);
}

// The private use subtags have one to eight alphanumeric characters, one character more than the others.
static bool read_private(struct cursor *c) {
    if (cursor_at_end(c)) return false;
    for (; !cursor_at_end(c); cursor_skip(c)) {
        struct slice s = cursor_peek(c);
        if (s.length < 1 || s.length > 8 || !every(s, is_ascii_alphanumeric)) return false;
    }
    return true;
}

// Subtags of two to eight characters are taken; the ones that are not alphanumeric are skipped.
static bool read_other(struct cursor *c) {
    uint32_t keys = 0;
    for (; !cursor_at_end(c); cursor_skip(c)) {
        struct slice s = cursor_peek(c);
        if (s.length < 2 || s.length > 8) break;
        if (is_subtag(s)) keys++;
    }
    return keys > 0;
}

// The unicode extension: attributes, then keywords with their values. Either part is enough.
static bool read_unicode(struct cursor *c) {
    bool has_attribute = false;
    while (!cursor_at_end(c) && is_attribute(cursor_peek(c))) {
        has_attribute = true;
        cursor_skip(c);
    }
    bool has_keyword = false, in_keyword = false;
    while (!cursor_at_end(c)) {
        struct slice s = cursor_peek(c);
        if (s.length == 2) {
            if (!is_unicode_key(s)) return false;
            has_keyword = true;
            in_keyword = true;
        } else if (!in_keyword || !is_subtag(s)) {
            break;
        }
        cursor_skip(c);
    }
    return has_attribute || has_keyword;
}

// The transform extension: an optional language, then fields, each a key and its values.
static bool read_transform(struct cursor *c) {
    bool has_language = false;
    if (!cursor_at_end(c) && is_language(cursor_peek(c))) {
        struct identity transform_language = {};
        if (!read_identity(c, ID_PARTIAL, &transform_language)) return false;
        has_language = true;
    }
    bool has_field = false, in_key = false, has_value = false;
    while (!cursor_at_end(c)) {
        struct slice s = cursor_peek(c);
        if (in_key) {
            if (!is_transform_value(s)) {
                if (!has_value) return false;
                has_field = true;
                in_key = false;
                has_value = false;
                continue;
            }
            has_value = true;
        } else if (is_transform_key(s)) {
            in_key = true;
        } else {
            break;
        }
        cursor_skip(c);
    }
    if (in_key) {
        if (!has_value) return false;
        has_field = true;
    }
    return has_language || has_field;
}

// The extensions after the identifier: each singleton once, then its subtags.
static bool read_extensions(struct cursor *c) {
    bool unicode = false, transform = false, private_use = false;
    uint64_t others = 0;
    while (!cursor_at_end(c)) {
        struct slice s = cursor_peek(c);
        cursor_skip(c);
        if (s.length != 1) return false;
        uint32_t letter = ascii_lower((unsigned char)s.at[0]);
        if (letter == 'u') {
            if (unicode || !read_unicode(c)) return false;
            unicode = true;
        } else if (letter == 't') {
            if (transform || !read_transform(c)) return false;
            transform = true;
        } else if (letter == 'x') {
            if (private_use || !read_private(c)) return false;
            private_use = true;
        } else if (is_ascii_digit(letter) || is_ascii_lower(letter)) {
            uint32_t index = is_ascii_digit(letter) ? letter - '0' : 10 + letter - 'a';
            if (others & (1ull << index)) return false;
            others |= 1ull << index;
            if (!read_other(c)) return false;
        } else {
            return false;
        }
    }
    return true;
}

// ---- directions -------------------------------------------------------------------------------------

#define LISTED(text, table) listed(text, table, sizeof table / sizeof *table)

static bool listed(struct slice text, const char *const *table, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (slice_is_ignore_case(text, table[i])) return true;
    return false;
}

static bool region_exception(struct slice language, struct slice region, bool *rtl) {
    for (size_t i = 0; i < sizeof REGION_EXCEPTIONS / sizeof *REGION_EXCEPTIONS; i++) {
        const struct region_exception *e = &REGION_EXCEPTIONS[i];
        if (slice_is_ignore_case(language, e->language) && slice_is_ignore_case(region, e->region)) {
            *rtl = e->rtl;
            return true;
        }
    }
    return false;
}

// The likely script of the identifier decides it: its own script, unless that is `Zzzz`. Without one,
// the language and region give it, and `ZZ` is no region. `und` takes its script from the region alone.
static bool identity_is_rtl(const struct identity *id) {
    if (id->has_script && !slice_is_ignore_case(id->script, "Zzzz")) return LISTED(id->script, RTL_SCRIPTS);
    bool has_region = id->has_region && !slice_is_ignore_case(id->region, "ZZ");
    if (slice_is_ignore_case(id->language, "und")) return has_region && LISTED(id->region, RTL_REGIONS);
    bool rtl;
    if (has_region && region_exception(id->language, id->region, &rtl)) return rtl;
    return LISTED(id->language, RTL_LANGUAGES);
}

// The identifier and the extensions, as `Locale` reads them. False when the text does not parse.
static bool read_locale(struct slice text, struct identity *id) {
    struct cursor c = {slice_split(text, TEXT("-")), 0};
    if (!read_identity(&c, ID_LOCALE, id)) return false;
    return cursor_at_end(&c) || read_extensions(&c);
}

bool locale_is_right_to_left(struct slice text) {
    struct identity id = {};
    return read_locale(text, &id) && identity_is_rtl(&id);
}

// ---- caseless names ------------------------------------------------------------------------------------

static const struct fold_entry *fold_of(uint32_t code) {
    size_t low = 0, high = sizeof FOLDS / sizeof *FOLDS;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (FOLDS[middle].code == code) return &FOLDS[middle];
        if (FOLDS[middle].code < code)
            low = middle + 1;
        else
            high = middle;
    }
    return nullptr;
}

// Full case folding is per character, so the folds of the decomposed text are decomposed again.
struct slice text_caseless(struct slice text) {
    struct slice decomposed = normalized(text, FORM_NFD);
    struct builder folded = {};
    for (uint32_t offset = 0; offset < decomposed.length;) {
        uint32_t code = next_code_point(decomposed, &offset);
        const struct fold_entry *entry = fold_of(code);
        if (!entry) {
            put_code_point(&folded, code);
            continue;
        }
        for (uint32_t i = 0; i < entry->count; i++)
            put_code_point(&folded, entry->to[i]);
    }
    return normalized(built(&folded), FORM_NFD);
}
