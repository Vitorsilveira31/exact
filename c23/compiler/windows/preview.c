// host/windows/src/preview.rs and lib.rs
#include "display.h"
#include "../core-engine/core-engine.h"
#include "../core-plan/admit.h"
#include "../plan/format.h"

struct windows_program {
    struct boot_admitted admitted;
    struct slice url;
};

bool windows_decode(struct u8_list bytes, struct slice url, struct windows_program **out,
                    struct slice *error) {
    struct windows_program *program = NEW(struct windows_program);
    struct plan *plan = NEW(struct plan);
    struct core_plan_links links = links_dynamic(METRICS_COLUMN_NEUTRAL);
    links.data = nullptr;
    links.fetches = (struct fetch_link_option){};
    struct plan_error problem;
    if (!plan_decode_admitted(bytes, core_plan_links_admitted_tables_mask(&links), plan, &problem)) {
        struct builder message = {};
        put_text(&message, "rebuild with contract build --target windows: ");
        plan_error_debug(&message, &problem);
        *error = built(&message);
        return false;
    }
    if (plan->modules.count) {
        *error = TEXT("Windows preview cannot load native modules");
        return false;
    }
    if (plan->handlers.count) {
        *error = TEXT("Use a page without event handlers in the Windows bitmap preview");
        return false;
    }
    routing_link(&links);
    TRY(boot_admitted_new(nullptr, (struct plan_input){.plan = plan}, links, &program->admitted, error));
    TRY(linux_host_admit(plan, error));
    program->url = url;
    *out = program;
    return true;
}

bool windows_boot(const struct windows_program *program, struct windows_size pixels, uint32_t dpi,
                  struct windows_display *out, struct slice *error) {
    struct windows_size layout;
    TRY(windows_layout(pixels, dpi, &layout, error));
    struct linux_host *host;
    TRY(linux_host_boot_admitted(&program->admitted, program->url, layout.width, layout.height, &host,
                                 error));
    *out = (struct windows_display){.host = host, .layout = layout, .pixels = pixels, .shown = pixels};
    return true;
}
