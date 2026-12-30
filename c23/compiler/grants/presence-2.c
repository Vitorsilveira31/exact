// grants/src/presence.rs
#include "grants.h"

// presence.rs:82-92
struct slice presence_line_words(const struct presence *self) {
    struct builder out = {};
    put(&out, presence_policy_word(self->policy));
    if (self->optional)
        put(&out, TEXT(" optional"));
    EACH (word, self->words) {
        put_byte(&out, ' ');
        put(&out, *word);
    }
    return built(&out);
}
