// contract/syntax/src/sequence.rs
#include "syntax.h"

// sequence.rs:32-37
const struct expr *sequence_option(const struct sequence *self, struct slice name) {
    EACH (option, self->options)
        if (slice_equal(option->first, name))
            return &option->second;
    return nullptr;
}
