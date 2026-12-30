// text/tables/src/grapheme.rs
#include "text-tables.h"

// The boundary test of a non-ASCII scalar, given the state before it (grapheme.rs:33-43).
static bool grapheme_split(struct grapheme_state *self, enum grapheme_break_class current,
                           enum indic_conjunct_break indic, bool pict) {
    if (!self->previous.some)
        return true;
    enum grapheme_break_class previous = self->previous.value;
    if (previous == GRAPHEME_BREAK_CLASS_CR && current == GRAPHEME_BREAK_CLASS_LF)
        return false;
    if (previous == GRAPHEME_BREAK_CLASS_CONTROL || previous == GRAPHEME_BREAK_CLASS_CR
        || previous == GRAPHEME_BREAK_CLASS_LF || current == GRAPHEME_BREAK_CLASS_CONTROL
        || current == GRAPHEME_BREAK_CLASS_CR || current == GRAPHEME_BREAK_CLASS_LF)
        return true;
    if (previous == GRAPHEME_BREAK_CLASS_L
        && (current == GRAPHEME_BREAK_CLASS_L || current == GRAPHEME_BREAK_CLASS_V
            || current == GRAPHEME_BREAK_CLASS_LV || current == GRAPHEME_BREAK_CLASS_LVT))
        return false;
    if ((previous == GRAPHEME_BREAK_CLASS_LV || previous == GRAPHEME_BREAK_CLASS_V)
        && (current == GRAPHEME_BREAK_CLASS_V || current == GRAPHEME_BREAK_CLASS_T))
        return false;
    if ((previous == GRAPHEME_BREAK_CLASS_LVT || previous == GRAPHEME_BREAK_CLASS_T)
        && current == GRAPHEME_BREAK_CLASS_T)
        return false;
    if (current == GRAPHEME_BREAK_CLASS_EXTEND || current == GRAPHEME_BREAK_CLASS_ZWJ
        || current == GRAPHEME_BREAK_CLASS_SPACING_MARK || previous == GRAPHEME_BREAK_CLASS_PREPEND)
        return false;
    if (self->linker && indic == INDIC_CONJUNCT_BREAK_CONSONANT)
        return false;
    if (self->pictographic_zwj && pict)
        return false;
    if (previous == GRAPHEME_BREAK_CLASS_REGIONAL_INDICATOR
        && current == GRAPHEME_BREAK_CLASS_REGIONAL_INDICATOR)
        return !self->ri_odd;
    return true;
}

// grapheme.rs:19-50
bool grapheme_state_advance(struct grapheme_state *self, uint32_t ch) {
    if (ch >= ' ' && ch <= '~') {
        bool split = !(self->previous.some && self->previous.value == GRAPHEME_BREAK_CLASS_PREPEND);
        self->ri_odd = false;
        self->linker = false;
        self->pictographic_zwj = false;
        self->pictographic = false;
        self->previous = (struct grapheme_break_class_option){true, GRAPHEME_BREAK_CLASS_OTHER};
        return split;
    }
    enum grapheme_break_class current = text_tables_grapheme_break_class(ch);
    enum indic_conjunct_break indic = text_tables_indic_conjunct_break(ch);
    bool pict = text_tables_is_extended_pictographic(ch);
    bool split = grapheme_split(self, current, indic, pict);
    self->ri_odd = current == GRAPHEME_BREAK_CLASS_REGIONAL_INDICATOR && !self->ri_odd;
    self->linker =
        indic == INDIC_CONJUNCT_BREAK_LINKER || (indic == INDIC_CONJUNCT_BREAK_EXTEND && self->linker);
    self->pictographic_zwj = self->pictographic && current == GRAPHEME_BREAK_CLASS_ZWJ;
    self->pictographic = pict || (current == GRAPHEME_BREAK_CLASS_EXTEND && self->pictographic);
    self->previous = (struct grapheme_break_class_option){true, current};
    return split;
}
