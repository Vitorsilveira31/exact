// apple/src/revision.rs
#include "apple.h"
#include "../base/host.h"

// revision.rs:5-7
const struct scene_header *exact_revision_header(const void *revision) {
    HOST_CALL;
    return &((const struct scene_revision *)revision)->header;
}

// revision.rs:13-22
const void *exact_revision_rows(const void *revision, uint32_t array, size_t *count) {
    HOST_CALL;
    const struct scene_revision *r = revision;
    struct u8_ref_size_pair rows = {};
    struct array_option known = array_of(array);
    if (known.some)
        rows = scene_revision_array(r, known.value);
    *count = rows.second;
    return rows.first;
}

// revision.rs:27-31
void exact_revision_release(void *revision) {
    HOST_CALL;
    if (revision)
        let_go(revision);
}
