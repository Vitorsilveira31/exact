// contract/cli/src/properties.rs
#include "driver.h"

// properties.rs:146-149
struct slice_option properties_enclosing_app(struct slice dir) {
    struct slice_list ancestors = path_ancestors(dir);
    EACH (d, ancestors) {
        if (path_is_file(path_join(*d, TEXT("app.contract"))))
            return (struct slice_option){true, *d};
    }
    return (struct slice_option){};
}
