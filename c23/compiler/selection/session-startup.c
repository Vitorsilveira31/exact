// session/src/startup.rs and session/src/lib.rs engine creation
#include "session-startup.h"
#include "manifest.h"
#include "../driver/driver.h"
#include "../driver/forma-params.h"
#include "../core-plan/admit.h"
#include "../base/file.h"
#include "../core-engine/development-design.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-state.h"
#include "../model/verdict.h"

struct scene_metrics contract_test_measure(void *, const struct text_measure_request *request);

uint64_t session_startup_identity(struct slice app) {
    return (session_digest(0, app) >> 1) | 1;
}

bool session_startup_default_dir(struct slice app, struct slice *out, struct slice *error) {
    struct slice canonical = {};
    struct file_error io = {};
    if (!path_canonical(app, &canonical, &io)) {
        *error = format("{}: {}", app, io.text);
        return false;
    }
    uint32_t id = (uint32_t)session_digest(0, canonical);
    *out = path_join(path_join(canonical, TEXT(".exact")), format("{:08x}", id));
    return true;
}

static struct slice compile_errors_text(struct compile_error_list errors) {
    if (!errors.count)
        return TEXT("The app did not compile.");
    struct builder out = {};
    EACH (error, errors) {
        if (error != errors.at)
            put_byte(&out, '\n');
        if (error->file.some)
            put_format(&out, "{}:", error->file.value);
        put_format(&out, "{}:{} [{}] {}", error->span.line, error->span.col, error->id,
                   error->message);
    }
    return built(&out);
}

static bool compile_app(void *context, struct compile_cx *cx, struct port_compiled *out,
                        struct compile_error_list *errors) {
    struct slice app = *(const struct slice *)context;
    struct slice entry = path_join(app, TEXT("app.contract"));
    struct slice source = {};
    struct file_error read = {};
    if (!file_read_text(entry, &source, &read)) {
        PUSH(errors, ((struct compile_error){
                         .pass = TEXT("use"),
                         .id = TEXT("contract-unreadable"),
                         .message = read.text,
                         .file = {true, entry},
                     }));
        return false;
    }
    if (!lowered_compile_mapped_in(cx, entry, source, false, out, errors)) {
        if (errors->count && slice_is(errors->at[0].id, "lower-collection-port")) {
            errors->count = 0;
            PUSH(errors, ((struct compile_error){.pass = TEXT("use"),
                                                 .id = TEXT("lower-collection-port"),
                                                 .message = TEXT("collection apps are not ported yet"),
                                                 .file = {true, entry}}));
        }
        return false;
    }
    return true;
}

static bool prepare_links(const struct plan *plan, const struct source_map *map,
                          struct core_plan_links *links, struct slice *error) {
    struct json manifest = map->sources && map->sources->manifest.some
                               ? map->sources->manifest.value.json
                               : json_object();
    struct slice writer = {};
    if (!select_clipboard_writer(plan, manifest, &writer, error)) {
        *error = format("the app refused: {}", *error);
        return false;
    }
    struct core_plan_links built = development_dynamic_window(METRICS_COLUMN_WEB, false);
    built.property_mask = (built.property_mask & ~TABS) | panels_tabs(plan) | IMAGES | IMAGE_ERRORS;
    built = core_plan_links_with_clipboard_writer(built, slice_is(writer, "1"));
    built = core_plan_links_with_wakelock(built, true);
    built = core_plan_links_with_orientationlock(built, true);
    built.native = &NATIVE_TABLES_PREVIEW;
    *links = built;
    return true;
}

bool session_startup_create(void *context, struct core_engine_core_engine **out,
                            struct slice *error) {
    struct slice app = *(const struct slice *)context;
    struct compile_session session = compile_session_for_target((struct slice_option){});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_with_cx_port_compiled_compile_error_list_result(
            &session, compile_app, &app, &compiled, &errors)) {
        *error = compile_errors_text(errors);
        return false;
    }
    if (compiled.kind != PORT_COMPILED_ORDINARY) {
        *error = TEXT("collection apps are not ported yet");
        return false;
    }
    struct plan *plan = NEW(struct plan);
    *plan = compiled.ordinary.first;
    struct source_map *map = NEW(struct source_map);
    *map = compiled.ordinary.second;
    struct core_plan_links links = {};
    TRY(prepare_links(plan, map, &links, error));
    struct api_viewport viewport = {390, 844, 17};
    struct styled_platform platform = {
        .measure = contract_test_measure,
        .measure_field = contract_test_measure,
        .measure_bare_field = contract_test_measure,
        .measure_single_line_field = contract_test_measure,
    };
    struct host_inputs host = {viewport, BOX(platform), METRICS_COLUMN_WEB};
    if (links.style_column.some)
        host.column = links.style_column.value;
    struct core_engine_core_engine *engine = NEW(struct core_engine_core_engine);
    if (!core_engine_core_engine_product_with((struct plan_input){.plan = plan},
                                              session_startup_identity(app), host, links,
                                              boot_admitted_new, nullptr, engine, error))
        return false;
    struct locations *locations = NEW(struct locations);
    struct u8_list encoded = plan_encode(plan);
    TRY(dev_locations_read(map, encoded, locations, error));
    struct dev_state dev = dev_state_new(locations, viewport);
    dev.map = map;
    dev.directory = app;
    TRY(dev_install_state(engine, &dev, false, (struct unlaid_list){}, error));
    *out = engine;
    return true;
}

struct session_engine_factory session_startup_factory(struct slice app) {
    struct slice *held = NEW(struct slice);
    *held = app;
    return (struct session_engine_factory){.context = held, .create = session_startup_create};
}
