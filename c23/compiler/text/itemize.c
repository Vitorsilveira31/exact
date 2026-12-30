// text/engine/src/itemize.rs
#include "text.h"

// itemize.rs:257-263
bool itemize_special(struct items_cell c) {
    // A cell that is a run of its own. An undecorated empty inline box is not:
    // its paint position is invisible to shaping, so a run (and a ligature)
    // continues across it.
    return !items_cell_is_text(c)
           && (items_cell_is_atomic(c)
               || (items_cell_is_empty_inline(c) && !items_cell_is_undecorated_empty(c))
               || items_cell_is_tab(c) || items_cell_is_forced_break(c));
}
