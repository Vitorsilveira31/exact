// model/src/protocol.rs
#include "model.h"

// protocol.rs:226-228
struct protocol_kind capability_info_kind(const struct capability_info *self) {
    return self->kind;
}
