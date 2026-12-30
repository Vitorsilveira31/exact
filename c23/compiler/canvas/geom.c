// canvas/src/geom.rs
#include "canvas.h"

// geom.rs:52-61
struct matrix matrix_then(struct matrix self, struct matrix m) {
    return (struct matrix){
        .a = self.a * m.a + self.c * m.b,
        .b = self.b * m.a + self.d * m.b,
        .c = self.a * m.c + self.c * m.d,
        .d = self.b * m.c + self.d * m.d,
        .e = self.a * m.e + self.c * m.f + self.e,
        .f = self.b * m.e + self.d * m.f + self.f,
    };
}
