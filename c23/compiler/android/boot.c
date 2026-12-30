// android/session/src/lib.rs, boot.rs and android/hello/build.rs
#include "worker.h"
#include "../base/host.h"
#include "../core-plan/admit.h"
#include "../plan/decode.h"

struct android_app *android_app_create(struct u8_list bytes, struct slice files, struct slice cache,
                                       struct slice *error) {
    struct android_app *app = NEW(struct android_app);
    // The Android session has no capability responder. Refuse plans that need one at admission.
    app->links = native_android_target();
    app->links.data = nullptr;
    app->links.fetches = (struct fetch_link_option){};
    unsigned __int128 tables = core_plan_links_admitted_tables_mask(&app->links);
    if (!plan_input_decode(bytes, tables, &app->input, error)) {
        *error = format("load the app's baked plan: {}", *error);
        return nullptr;
    }
    app->files = files;
    app->cache = cache;
    return hold(app);
}

void android_app_destroy(struct android_app *app) {
    let_go(app);
    collect_soon();
}

static struct scene_metrics measured(void *, const struct text_measure_request *request) {
    float width = INFINITY;
    if (request->width.kind == AXIS_OFFER_DEFINITE)
        width = request->width.definite;
    else if (request->width.kind == AXIS_OFFER_MIN_CONTENT)
        width = 0;
    float size =
        request->runs.count ? request->runs.at[0].style.font_size : request->paragraph.strut.font_size;
    size_t characters = 0;
    EACH (run, request->runs)
        characters += slice_characters(run->text);
    float unwrapped = (float)characters * size * 0.5f;
    return (struct scene_metrics){fminf(unwrapped, width), size * fmaxf(ceilf(unwrapped / width), 1.f),
                                  size * 0.8f};
}

struct core_engine_core_engine *android_boot(const struct android_app *app, uint64_t id,
                                             struct api_viewport viewport, struct slice *error) {
    const struct plan *plan = app->input.plan;
    if (admission_support_needs_data(plan) || plan->mutations.count) {
        *error = TEXT("this Android session cannot deliver capability replies");
        return nullptr;
    }
    struct host_inputs host = {
        .viewport = viewport,
        .platform = BOX((struct styled_platform){.measure = measured,
                                                 .measure_single_line_field = measured,
                                                 .measure_field = measured,
                                                 .measure_bare_field = measured}),
        .column = METRICS_COLUMN_WEB,
    };
    struct core_engine_core_engine *engine = NEW(struct core_engine_core_engine);
    if (!core_engine_core_engine_product_with(app->input, id, host, app->links, boot_admitted_new, nullptr,
                                              engine, error))
        return nullptr;
    struct slice url = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(engine, TEXT("/"), &url, &refusal)) {
        *error = model_refusal_text(&refusal);
        return nullptr;
    }
    return engine;
}
