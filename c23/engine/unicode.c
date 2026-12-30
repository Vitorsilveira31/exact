// Normal forms, nonspacing marks and grapheme clusters over the tables of
// unicode-data.h, which unicode-tables.c generates.
#include "unicode.h"
#include "unicode-data.h"

#define TABLE_SIZE(table) (sizeof(table) / sizeof((table)[0]))

// A Hangul syllable is a leading consonant, a vowel and an optional trailing
// consonant, numbered from the start of its block (UAX #15, section 3.12).
enum : uint32_t {
    HANGUL_FIRST = 0xac00,
    HANGUL_LAST = 0xd7a3,
    HANGUL_LEADING = 0x1100,
    HANGUL_LEADING_COUNT = 19,
    HANGUL_VOWEL = 0x1161,
    HANGUL_VOWEL_COUNT = 21,
    HANGUL_TRAILING = 0x11a7,
    HANGUL_TRAILING_COUNT = 28,
    HANGUL_PER_LEADING = HANGUL_VOWEL_COUNT * HANGUL_TRAILING_COUNT,
};

// A code point list in arena memory.
struct codes {
    uint32_t *at;
    uint32_t count, room;
};

static void codes_push(struct codes *list, uint32_t code) {
    if (list->count == list->room)
        array_reserve_bytes((void **)&list->at, &list->room, list->count + 1, sizeof *list->at);
    list->at[list->count++] = code;
}

// The value of the run that holds `code`, or 0. The runs are sorted and do not overlap.
static uint8_t run_value(const struct unicode_run *runs, uint32_t count, uint32_t code) {
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (runs[middle].first <= code)
            low = middle + 1;
        else
            high = middle;
    }
    if (!low) return 0;
    const struct unicode_run *run = &runs[low - 1];
    return code - run->first < run->count ? run->value : 0;
}
#define RUN_VALUE(table, code) run_value(table, TABLE_SIZE(table), code)

static bool is_hangul_syllable(uint32_t code) {
    return code >= HANGUL_FIRST && code <= HANGUL_LAST;
}

static bool is_hangul_lv(uint32_t code) {
    return is_hangul_syllable(code) && (code - HANGUL_FIRST) % HANGUL_TRAILING_COUNT == 0;
}

bool is_nonspacing_mark(uint32_t code) {
    return RUN_VALUE(unicode_mark_runs, code) != 0;
}

bool is_ideographic(uint32_t code) {
    return RUN_VALUE(unicode_ideo_runs, code) != 0;
}

static bool is_pictographic(uint32_t code) {
    return RUN_VALUE(unicode_pict_runs, code) != 0;
}

enum indic_class : uint8_t { INDIC_NONE, INDIC_CONSONANT, INDIC_LINKER, INDIC_EXTEND };

static enum indic_class indic_conjunct_break(uint32_t code) {
    return (enum indic_class)RUN_VALUE(unicode_incb_runs, code);
}

// The class of a code point for the grapheme rules. Hangul syllables are not in
// the table: each is LV or LVT by its index.
static enum grapheme_class grapheme_break_class(uint32_t code) {
    if (is_hangul_syllable(code)) return is_hangul_lv(code) ? GRAPHEME_LV : GRAPHEME_LVT;
    return (enum grapheme_class)RUN_VALUE(unicode_gcb_runs, code);
}

// The pool units of the decomposition of `code`, from `*first` up to `*end`, or false.
static bool find_mapping(const uint32_t *keys, uint32_t count, const uint16_t *starts, uint32_t code,
                         uint32_t *first, uint32_t *end) {
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (keys[middle] < code)
            low = middle + 1;
        else
            high = middle;
    }
    if (low == count || keys[low] != code) return false;
    *first = starts[low];
    *end = starts[low + 1];
    return true;
}

// The code point that begins at pool unit `*at`, which then moves past it.
static uint32_t pool_code(uint32_t *at) {
    uint16_t unit = unicode_pool[*at];
    if (unit != 0xffff) {
        (*at)++;
        return unit;
    }
    uint32_t code = ((uint32_t)unicode_pool[*at + 1] << 16) | unicode_pool[*at + 2];
    *at += 3;
    return code;
}

// The decomposition of a code point that has one, from the compatibility table
// when `compat` is set and it has an entry there, else from the canonical one.
static bool decomposition_units(uint32_t code, bool compat, uint32_t *first, uint32_t *end) {
    if (compat
        && find_mapping(unicode_compat_keys, TABLE_SIZE(unicode_compat_keys), unicode_compat_starts, code,
                        first, end))
        return true;
    return find_mapping(unicode_canonical_keys, TABLE_SIZE(unicode_canonical_keys), unicode_canonical_starts,
                        code, first, end);
}

// Appends the decomposition of `code` in the form: a Hangul syllable is split
// into its jamo unless `keep_hangul` is set.
static void decompose_into(struct codes *out, uint32_t code, bool compat, bool keep_hangul) {
    if (code < 0xa0) {
        codes_push(out, code);
        return;
    }
    if (is_hangul_syllable(code)) {
        if (keep_hangul) {
            codes_push(out, code);
            return;
        }
        uint32_t index = code - HANGUL_FIRST;
        codes_push(out, HANGUL_LEADING + index / HANGUL_PER_LEADING);
        codes_push(out, HANGUL_VOWEL + index % HANGUL_PER_LEADING / HANGUL_TRAILING_COUNT);
        if (index % HANGUL_TRAILING_COUNT) codes_push(out, HANGUL_TRAILING + index % HANGUL_TRAILING_COUNT);
        return;
    }
    uint32_t first, end;
    if (!decomposition_units(code, compat, &first, &end)) {
        codes_push(out, code);
        return;
    }
    while (first < end)
        codes_push(out, pool_code(&first));
}

// Sorts a run of nonstarters stably by their combining class. A short run is
// sorted by insertion; a long one by counting, which stays linear.
static void sort_marks(uint32_t *at, uint32_t count) {
    if (count <= 32) {
        for (uint32_t i = 1; i < count; i++) {
            uint32_t code = at[i];
            uint8_t cls = RUN_VALUE(unicode_ccc_runs, code);
            uint32_t j = i;
            for (; j > 0 && RUN_VALUE(unicode_ccc_runs, at[j - 1]) > cls; j--)
                at[j] = at[j - 1];
            at[j] = code;
        }
        return;
    }
    uint32_t start[256] = {};
    for (uint32_t i = 0; i < count; i++)
        start[RUN_VALUE(unicode_ccc_runs, at[i])]++;
    uint32_t total = 0;
    for (uint32_t cls = 0; cls < 256; cls++) {
        uint32_t here = start[cls];
        start[cls] = total;
        total += here;
    }
    uint32_t *sorted = allocate(count * sizeof *sorted);
    for (uint32_t i = 0; i < count; i++)
        sorted[start[RUN_VALUE(unicode_ccc_runs, at[i])]++] = at[i];
    for (uint32_t i = 0; i < count; i++)
        at[i] = sorted[i];
}

// Canonical ordering: each run of nonstarters is sorted by combining class.
static void reorder(uint32_t *at, uint32_t count) {
    for (uint32_t i = 0; i < count;) {
        if (!RUN_VALUE(unicode_ccc_runs, at[i])) {
            i++;
            continue;
        }
        uint32_t end = i;
        while (end < count && RUN_VALUE(unicode_ccc_runs, at[end]))
            end++;
        sort_marks(at + i, end - i);
        i = end;
    }
}

// The primary composite of a starter and the code point after it, or 0.
static uint32_t compose_pair(uint32_t first, uint32_t second) {
    if (first >= HANGUL_LEADING && first < HANGUL_LEADING + HANGUL_LEADING_COUNT && second >= HANGUL_VOWEL
        && second < HANGUL_VOWEL + HANGUL_VOWEL_COUNT)
        return HANGUL_FIRST
               + ((first - HANGUL_LEADING) * HANGUL_VOWEL_COUNT + (second - HANGUL_VOWEL))
                     * HANGUL_TRAILING_COUNT;
    if (is_hangul_lv(first) && second > HANGUL_TRAILING && second < HANGUL_TRAILING + HANGUL_TRAILING_COUNT)
        return first + (second - HANGUL_TRAILING);
    uint32_t low = 0, high = TABLE_SIZE(unicode_pairs);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        const struct unicode_pair *pair = &unicode_pairs[middle];
        if (pair->first < first || (pair->first == first && pair->second < second))
            low = middle + 1;
        else
            high = middle;
    }
    if (low == TABLE_SIZE(unicode_pairs)) return 0;
    const struct unicode_pair *pair = &unicode_pairs[low];
    return pair->first == first && pair->second == second ? pair->composite : 0;
}

// Canonical composition in place (UAX #15, section 1.3). A code point after a
// starter joins it unless a code point between them has a class that is not
// lower. Returns the new count.
static uint32_t compose(uint32_t *at, uint32_t count) {
    uint32_t out = 0, starter = NONE;
    int64_t last_class = -1; // the class of the last code point kept after the starter
    for (uint32_t i = 0; i < count; i++) {
        uint32_t code = at[i];
        uint8_t cls = RUN_VALUE(unicode_ccc_runs, code);
        if (starter != NONE && last_class < cls) {
            uint32_t composite = compose_pair(at[starter], code);
            if (composite) {
                at[starter] = composite;
                continue;
            }
        }
        if (cls == 0) {
            starter = out;
            last_class = -1;
        } else {
            last_class = cls;
        }
        at[out++] = code;
    }
    return out;
}

// Whether the text is the code points of the list, one for one.
static bool same_as(struct slice text, const struct codes *list) {
    uint32_t offset = 0, index = 0;
    while (offset < text.length) {
        if (index == list->count || next_code_point(text, &offset) != list->at[index]) return false;
        index++;
    }
    return index == list->count;
}

// The text of the list, or `text` itself when the list has the same code points.
static struct slice text_of_codes(struct slice text, const struct codes *list) {
    if (same_as(text, list)) return text;
    struct builder out = {};
    for (uint32_t i = 0; i < list->count; i++)
        put_code_point(&out, list->at[i]);
    return built(&out);
}

static bool is_ascii(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((unsigned char)text.at[i] >= 0x80) return false;
    return true;
}

struct slice normalized(struct slice text, enum normal_form form) {
    if (is_ascii(text)) return text;
    bool compat = form == FORM_NFKC || form == FORM_NFKD;
    struct codes list = {};
    for (uint32_t offset = 0; offset < text.length;)
        decompose_into(&list, next_code_point(text, &offset), compat, false);
    reorder(list.at, list.count);
    if (form == FORM_NFC || form == FORM_NFKC) list.count = compose(list.at, list.count);
    return text_of_codes(text, &list);
}

struct slice without_accents(struct slice text) {
    if (is_ascii(text)) return text;
    struct codes list = {};
    for (uint32_t offset = 0; offset < text.length;)
        decompose_into(&list, next_code_point(text, &offset), false, true);
    reorder(list.at, list.count);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < list.count; i++)
        if (!is_nonspacing_mark(list.at[i])) list.at[kept++] = list.at[i];
    list.count = kept;
    return text_of_codes(text, &list);
}

// Whether the state's grapheme cluster boundary falls before a code point of the
// given class (UAX #29, section 3.1.1).
static bool grapheme_split(const struct grapheme_state *s, enum grapheme_class current,
                           enum indic_class indic, bool pict) {
    if (!s->started) return true;
    enum grapheme_class previous = s->previous;
    bool previous_control =
        previous == GRAPHEME_CR || previous == GRAPHEME_LF || previous == GRAPHEME_CONTROL;
    bool current_control = current == GRAPHEME_CR || current == GRAPHEME_LF || current == GRAPHEME_CONTROL;
    if (previous == GRAPHEME_CR && current == GRAPHEME_LF) return false;
    if (previous_control || current_control) return true;
    if (previous == GRAPHEME_L
        && (current == GRAPHEME_L || current == GRAPHEME_V || current == GRAPHEME_LV
            || current == GRAPHEME_LVT))
        return false;
    if ((previous == GRAPHEME_LV || previous == GRAPHEME_V)
        && (current == GRAPHEME_V || current == GRAPHEME_T))
        return false;
    if ((previous == GRAPHEME_LVT || previous == GRAPHEME_T) && current == GRAPHEME_T) return false;
    if (current == GRAPHEME_EXTEND || current == GRAPHEME_ZWJ || current == GRAPHEME_SPACING) return false;
    if (previous == GRAPHEME_PREPEND) return false;
    if (s->linker && indic == INDIC_CONSONANT) return false;
    if (s->pictographic_zwj && pict) return false;
    if (previous == GRAPHEME_REGIONAL && current == GRAPHEME_REGIONAL) return !s->ri_odd;
    return true;
}

bool grapheme_advance(struct grapheme_state *s, uint32_t code) {
    enum grapheme_class current = grapheme_break_class(code);
    enum indic_class indic = indic_conjunct_break(code);
    bool pict = is_pictographic(code);
    bool split = grapheme_split(s, current, indic, pict);
    s->ri_odd = current == GRAPHEME_REGIONAL && !s->ri_odd;
    s->linker = indic == INDIC_LINKER || (indic == INDIC_EXTEND && s->linker);
    s->pictographic_zwj = s->pictographic && current == GRAPHEME_ZWJ;
    s->pictographic = pict || (current == GRAPHEME_EXTEND && s->pictographic);
    s->previous = current;
    s->started = true;
    return split;
}

uint32_t grapheme_end(struct slice text, uint32_t from) {
    struct grapheme_state state = {};
    for (uint32_t at = from; at < text.length;) {
        uint32_t before = at;
        uint32_t code = next_code_point(text, &at);
        if (grapheme_advance(&state, code) && before != from) return before;
    }
    return text.length;
}
