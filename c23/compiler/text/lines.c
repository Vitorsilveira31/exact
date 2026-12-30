// text/engine/src/lines.rs
#include "text.h"

// lines.rs:81-86
bool lines_settings_applies(const struct lines_settings *self, enum place_rule _rule) {
    // Whether the paragraph applies a part of the place rule: always, but
    // in a development paragraph that leaves it out.
    (void)self;
    (void)_rule;
    return true;
}
