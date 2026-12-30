// forma/src/ir.rs
#include "forma.h"

// ir.rs:11-18
struct slice ir_dial_text(const struct dial_value *v) {
    switch (v->kind) {
    case DIAL_VALUE_INHERITED:
        return TEXT("inherit");
    case DIAL_VALUE_COLOR:
        return fold_folded_css(&v->color);
    case DIAL_VALUE_NUMBER:
        return js(v->number);
    case DIAL_VALUE_LENGTH:
        return format("{}px", js(v->length));
    }
    UNREACHABLE("every dial value is one of the four kinds");
}
