// data/seam/src/store.rs
#include "seam.h"

// store.rs:118-128
bool scope_reader_equal(struct scope_reader self, struct scope_reader other) {
    if (self.kind != other.kind)
        return false;
    return self.kind == SCOPE_READER_MODULE || self.strict == other.strict;
}
