// host/linux/src/host.rs, host/mount.rs and host/stage.rs (LLP 1231 D2).
#include "host.h"
#include "paint.h"
#include "../base/host.h"
#include "../core-engine/core-engine.h"
#include "../core-plan/admit.h"

struct linux_host {
    struct core_engine_core_engine engine;
    struct styled_platform platform;
    struct snapshot_snapshot scene;
    uint32_t width, height;
    bool unshown, stale, staged;
    struct linux_frame frame;
    uint32_t *pixels;
    size_t capacity;
};

static bool size_allowed(uint32_t width, uint32_t height, struct slice *error) {
    if (width && width <= 16384 && height && height <= 16384 && width * height <= 16777216)
        return true;
    *error = TEXT("Use 1 to 16384 pixels per side and at most 16777216 pixels in total");
    return false;
}

static struct api_viewport viewport(uint32_t width, uint32_t height) {
    return (struct api_viewport){(float)width, (float)height, LINUX_FONT_SIZE};
}

bool linux_host_boot(struct plan *plan, struct slice url, uint32_t width, uint32_t height,
                     struct linux_host **out, struct slice *error) {
    HOST_CALL;
    TRY(size_allowed(width, height, error));
    TRY(linux_host_admit(plan, error));
    struct core_plan_links links = development_dynamic_window(METRICS_COLUMN_NEUTRAL, true);
    routing_link(&links);
    struct boot_admitted admitted;
    TRY(boot_admitted_new(nullptr, (struct plan_input){.plan = plan}, links, &admitted, error));
    return linux_host_boot_admitted(&admitted, url, width, height, out, error);
}

static bool admitted_plan(void *context, struct boot_admitted *out, struct slice *) {
    *out = *(const struct boot_admitted *)context;
    return true;
}

bool linux_host_boot_admitted(const struct boot_admitted *admitted, struct slice url,
                              uint32_t width, uint32_t height, struct linux_host **out, struct slice *error) {
    HOST_CALL;
    TRY(size_allowed(width, height, error));
    struct linux_host *host = NEW(struct linux_host);
    host->width = width;
    host->height = height;
    host->platform = (struct styled_platform){
        .measure = linux_measure,
        .measure_field = linux_measure,
        .measure_bare_field = linux_measure,
        .measure_single_line_field = linux_measure,
    };
    struct host_inputs inputs = {viewport(width, height), &host->platform, METRICS_COLUMN_NEUTRAL};
    TRY(core_engine_core_engine_with_admission(admitted_plan, (void *)admitted, 1, inputs,
                                               &host->engine, error));
    core_engine_core_engine_set_drawn_bars(&host->engine, true);
    struct model_refusal refusal = {};
    struct slice location = {};
    if (!core_engine_core_engine_open(&host->engine, url, &location, &refusal)) {
        *error = model_refusal_text(&refusal);
        return false;
    }
    TRY(linux_host_settle(host, error));
    if (!host->unshown) {
        *error = TEXT("The session opened without publishing an initial frame");
        return false;
    }
    *out = hold(host);
    return true;
}

struct core_engine_core_engine *linux_host_engine(struct linux_host *host) {
    return &host->engine;
}

bool linux_host_resize(struct linux_host *host, uint32_t width, uint32_t height, struct slice *error) {
    HOST_CALL;
    TRY(size_allowed(width, height, error));
    if (width == host->width && height == host->height)
        return true;
    enum verdict verdict = core_engine_core_engine_resize(&host->engine, viewport(width, height));
    if (verdict != VERDICT_ACCEPTED) {
        *error = format("The engine refused the viewport (verdict {})", (unsigned)verdict);
        return false;
    }
    host->width = width;
    host->height = height;
    host->stale = true;
    return linux_host_settle(host, error);
}

bool linux_host_settle(struct linux_host *host, struct slice *error) {
    HOST_CALL;
    struct core_engine_core_engine *engine = &host->engine;
    for (;;) {
        enum verdict verdict = core_engine_core_engine_run(engine);
        if (verdict == VERDICT_IDLE)
            break;
        if (verdict != VERDICT_ACCEPTED && verdict != VERDICT_QUEUED && verdict != VERDICT_DELAYED
            && verdict != VERDICT_DROPPED) {
            *error = format("The engine refused an input (verdict {})", (unsigned)verdict);
            return false;
        }
    }
    core_engine_core_engine_forget_turns(engine, core_engine_core_engine_next_turn_index(engine));
    // Publishing again before the display accepts the frame would lose its acknowledgement.
    if (host->unshown || host->staged)
        return true;
    struct scene_revision_option next = {};
    TRY(core_engine_core_engine_take_revision(engine, &next, error));
    if (next.some) {
        TRY(snapshot_snapshot_apply(&host->scene, &next.value, error));
        host->unshown = true;
        host->stale = true;
    }
    return true;
}

bool linux_host_stale(const struct linux_host *host) {
    return host->stale || host->staged;
}

bool linux_host_stage(struct linux_host *host, struct linux_frame *out, struct slice *error) {
    HOST_CALL;
    if (!host->staged && host->stale) {
        size_t bytes = (size_t)host->width * host->height * sizeof *host->pixels;
        if (bytes > host->capacity) {
            host->pixels = allocate(bytes);
            host->capacity = bytes;
        }
        TRY(linux_paint(&host->scene, host->width, host->height, host->pixels, error));
        host->frame = (struct linux_frame){
            host->width, host->height, host->scene.header.revision, host->pixels};
        host->stale = false;
    }
    host->staged = true;
    *out = host->frame;
    return true;
}

bool linux_host_present(struct linux_host *host, uint64_t revision, struct slice *error) {
    HOST_CALL;
    if (!host->staged || host->frame.revision != revision) {
        *error = TEXT("Present the staged bitmap revision exactly once");
        return false;
    }
    if (host->unshown) {
        struct scene_header header = host->scene.header;
        struct acknowledgement shown = {header.session, revision, header.generation};
        if (core_engine_core_engine_acknowledge(&host->engine, shown) != VERDICT_ACCEPTED) {
            *error = TEXT("The engine refused the displayed bitmap revision");
            return false;
        }
        host->unshown = false;
    }
    host->staged = false;
    return linux_host_settle(host, error);
}

void linux_host_close(struct linux_host *host) {
    HOST_CALL;
    if (host) {
        let_go(host);
        collect_soon();
    }
}
