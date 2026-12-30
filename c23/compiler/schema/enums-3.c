// kernel/schema/src/enums.rs
#include "schema.h"

// enums.rs:129-131
bool text_box_trim_end(enum text_box_trim self) {
    return self == TEXT_BOX_TRIM_TRIM_END || self == TEXT_BOX_TRIM_TRIM_BOTH;
}

// enums.rs:166-172
enum under_edge text_box_edge_under(enum text_box_edge self) {
    switch (self) {
    case TEXT_BOX_EDGE_TEXT_ALPHABETIC:
    case TEXT_BOX_EDGE_CAP_ALPHABETIC:
    case TEXT_BOX_EDGE_EX_ALPHABETIC:
        return UNDER_EDGE_ALPHABETIC;
    case TEXT_BOX_EDGE_AUTO:
    case TEXT_BOX_EDGE_TEXT:
    case TEXT_BOX_EDGE_CAP:
    case TEXT_BOX_EDGE_EX:
        return UNDER_EDGE_TEXT;
    }
    UNREACHABLE("text-box-edge");
}
