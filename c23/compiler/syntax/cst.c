// contract/syntax/src/cst.rs
#include "syntax.h"

// cst.rs:262-264
bool cst_is_known_unit(struct slice unit) {
    return grammar_table_is_known_unit(unit);
}
