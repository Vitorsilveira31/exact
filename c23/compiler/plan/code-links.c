// plan/src/code_links.rs
#include "plan.h"

// code_links.rs:5-11
struct slice code_links_header(bool paged) {
    if (paged)
        return TEXT("{\n    const PAGED_CODE: bool = true;\n");
    return TEXT("{\n    const PAGED_CODE: bool = false;\n");
}
