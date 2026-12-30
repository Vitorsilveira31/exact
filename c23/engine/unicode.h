// Normal forms (UAX #15), grapheme clusters (UAX #29) and a few properties of
// characters.
#ifndef ENGINE_UNICODE_H
#define ENGINE_UNICODE_H
#include "base.h"

// A text that is already in the form is given back as it is. Another one is
// built with `put`, from the open arena or the heap.
enum normal_form : uint8_t { FORM_NFC, FORM_NFD, FORM_NFKC, FORM_NFKD };
struct slice normalized(struct slice text, enum normal_form form);
// The text without its nonspacing marks, decomposed first. Hangul syllables stay whole.
struct slice without_accents(struct slice text);

bool is_nonspacing_mark(uint32_t code);
bool is_ideographic(uint32_t code);

// The offset where the grapheme cluster that starts at `from` ends.
uint32_t grapheme_end(struct slice text, uint32_t from);

// The grapheme break state of a text read one code point at a time, from the
// zeroed state. `grapheme_advance` gives whether a cluster starts at `code`.
enum grapheme_class : uint8_t {
    GRAPHEME_OTHER,
    GRAPHEME_CR,
    GRAPHEME_LF,
    GRAPHEME_CONTROL,
    GRAPHEME_EXTEND,
    GRAPHEME_ZWJ,
    GRAPHEME_REGIONAL,
    GRAPHEME_PREPEND,
    GRAPHEME_SPACING,
    GRAPHEME_L,
    GRAPHEME_V,
    GRAPHEME_T,
    GRAPHEME_LV,
    GRAPHEME_LVT,
};
struct grapheme_state {
    bool started, ri_odd, linker, pictographic, pictographic_zwj;
    enum grapheme_class previous;
};
bool grapheme_advance(struct grapheme_state *s, uint32_t code);
#endif
