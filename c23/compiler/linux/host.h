// host/linux/src/host.rs and host/stage.rs
#ifndef EXACT_LINUX_HOST_H
#define EXACT_LINUX_HOST_H
#include "frame.h"
#include "../base/base.h"

struct linux_host;
struct boot_admitted;
struct plan;
struct core_engine_core_engine;

// The bitmap host takes a decoded plan and borrows its storage until close.
bool linux_host_admit(struct plan *plan, struct slice *error);
bool linux_host_boot(struct plan *plan, struct slice url, uint32_t width, uint32_t height,
                     struct linux_host **out, struct slice *error);
// For a caller that already checked linux_host_admit and admitted the plan with its own links.
bool linux_host_boot_admitted(const struct boot_admitted *admitted, struct slice url,
                              uint32_t width, uint32_t height, struct linux_host **out, struct slice *error);
struct core_engine_core_engine *linux_host_engine(struct linux_host *host);
bool linux_host_resize(struct linux_host *host, uint32_t width, uint32_t height, struct slice *error);
bool linux_host_settle(struct linux_host *host, struct slice *error);
bool linux_host_stale(const struct linux_host *host);

// Pixels stay valid until the next changed frame is staged or the host closes.
// Present only after the display has accepted this frame. Retry a failed submission with stage.
bool linux_host_stage(struct linux_host *host, struct linux_frame *out, struct slice *error);
bool linux_host_present(struct linux_host *host, uint64_t revision, struct slice *error);
void linux_host_close(struct linux_host *host);
#endif
