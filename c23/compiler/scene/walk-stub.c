// scene/src/walk_stub.rs
#include "scene.h"

// walk_stub.rs:9-15
void walk_facts_count_input(const struct walk_facts *self) {
    if (self->work)
        self->work->at[2] += 1;
}
