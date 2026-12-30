// canvas/src/path2d.rs
#include "canvas.h"

// path2d.rs:124-128
struct path2d path2d_clone(struct path2d *self) {
    return (struct path2d){path_data_clone(&self->data)};
}
