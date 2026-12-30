// plan/observe/src/lib.rs
#include "observe.h"

// lib.rs:175-184
struct slice_option observe_decode_string(struct u8_list text) {
    struct observe_reader r = {.b = text, .at = 0, .observed = {}};
    struct slice_option s = observe_reader_string(&r);
    if (!s.some)
        return (struct slice_option){};
    observe_reader_space(&r);
    return r.at == r.b.count ? s : (struct slice_option){};
}
