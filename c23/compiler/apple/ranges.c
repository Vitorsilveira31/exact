// apple/src/ranges.rs
#include "apple.h"

static struct f64_x4_option ranges_range_reader(
    void *host, bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *),
    void (*release)(void *), struct u32_x2 arg3, struct u32_x2 arg4);

#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
// ranges.rs:28-31
void range_host_drop(struct range_host *self) {
    self->release(self->host);
}

// ranges.rs:56-63 the closure that `ranges` returns, with its one read
static struct f64_x4_option ranges_range_reader(
    void *host, bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *),
    void (*release)(void *), struct u32_x2 arg3, struct u32_x2 arg4) {
    (void)release;
    struct f64_x4 rect = {};
    bool known = read(host, arg3.at[0], arg3.at[1], arg4.at[0], arg4.at[1], rect.at);
    return known ? (struct f64_x4_option){true, rect} : (struct f64_x4_option){};
}

// ranges.rs:46-64
struct f64_x4_option ranges(void *host,
                            bool (*read)(void *, uint32_t, uint32_t, uint32_t, uint32_t, double *),
                            void (*release)(void *), struct u32_x2 arg3, struct u32_x2 arg4) {
    struct range_host owner = {host, read, release};
    struct f64_x4_option result = ranges_range_reader(owner.host, owner.read, owner.release, arg3, arg4);
    range_host_drop(&owner);
    return result;
}
#endif
