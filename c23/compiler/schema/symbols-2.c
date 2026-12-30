// kernel/schema/src/symbols.rs
#include "schema.h"

// symbols.rs:96-102
struct slice symbols_icon_form(const struct symbols_icon *self) {
    struct slice rule = self->even_odd ? TEXT("evenodd:") : TEXT("");
    return format("icon|{}|{}|{}{}|{}", self->sf, self->view_box, rule, self->path, self->svg);
}
