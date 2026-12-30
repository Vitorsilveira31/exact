// motion/src/engine/links.rs
#include "../motion.h"

// links.rs:136-165
// Field by field, never through a default: the default names `ALL`.
struct engine engine_linked(const struct engine_links *links) {
    return (struct engine){.slots = slots_slots_default(), .links = links};
}

// links.rs:169-171
struct engine engine_default(void) {
    return engine_linked(&ENGINE_LINKS_ALL);
}
