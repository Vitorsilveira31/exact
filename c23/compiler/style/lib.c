// kernel/style/src/lib.rs
#include "style.h"

// lib.rs:67-70
void style_diagnostic(struct slice args) {
    print_error(format("{}\n", args));
}
