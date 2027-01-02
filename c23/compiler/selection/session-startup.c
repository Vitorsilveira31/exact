// session/src/startup.rs and session/src/lib.rs engine creation
#include "session-startup.h"
#include "contract-test.h"
#include "manifest.h"
#include "../driver/driver.h"
#include "../driver/forma-params.h"
#include "../core-plan/admit.h"
#include "../base/file.h"
#include "../core-engine/development-design.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-state.h"
#include "../model/verdict.h"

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

bool session_model_links(const struct plan *plan, const struct source_map *map,
                         struct session_model_options options, struct core_plan_links *links,
                         bool *unsupported, struct slice *error) {
    *unsupported = false;
    struct json manifest = map->sources && map->sources->manifest.some
                               ? map->sources->manifest.value.json
                               : json_object();
    struct slice writer = {};
    if (!select_clipboard_writer(plan, manifest, &writer, error)) {
        *error = format("the app refused: {}", *error);
        return false;
    }
    struct slice reasons[2] = {};
    for (unsigned ios = 0; ios <= (unsigned)options.verify; ios++) {
        enum metrics_column column = ios ? METRICS_COLUMN_IOS : METRICS_COLUMN_WEB;
        struct core_plan_links base = options.verify && !options.offline_images
                                          ? links_dynamic_images(column) : links_dynamic(column);
        struct core_plan_links built = development_split_readers(base, options.accounts);
        built.theme = (struct theme_link_option){true, development_dynamic_theme((struct theme_link){
            .colour = theme_any_token, .open = session_theme_open_true,
            .themed = theme_themed_full, .contextual = true})};
        built.property_mask = (built.property_mask & ~TABS) | panels_tabs(plan);
        if (!options.offline_images)
            built.property_mask |= IMAGES | IMAGE_ERRORS;
        built = core_plan_links_with_clipboard_writer(built, slice_is(writer, "1"));
        built = core_plan_links_with_wakelock(built, true);
        built = core_plan_links_with_orientationlock(built, true);
        if (ios) {
            built.native = &NATIVE_TABLES_UIKIT_TEST;
        } else {
            struct native_tables *portable = BOX(NATIVE_TABLES_PREVIEW);
            portable->host = (struct admission_host_option){true, ADMISSION_HOST_PORTABLE};
            portable->unpainted = options.verify;
            built.native = portable;
        }
        TRY(session_model_admit(plan, map, built, &reasons[ios], error));
        if (!reasons[ios].length) {
            *links = built;
            return true;
        }
    }
    *unsupported = true;
    *error = options.verify
        ? format("The app cannot run without a host.\nWith the web's rules: A test cannot run {}\nWith iOS's rules: A test cannot run {}\nTest it in a browser with `exact test web`.",
                 reasons[0], reasons[1])
        : format("The app cannot run without a host. A session cannot run {} Open it in a browser with `exact open web /`.",
                 reasons[0]);
    return false;
}

// A checkpoint cannot restore a session actor's JavaScript heap.
bool session_admit_hostless_calls(const struct source_map *map, struct slice *error) {
    if (!map->sources || !map->sources->manifest.some
        || !manifest_data_actor(&map->sources->manifest.value).count)
        return true;
    *error = TEXT("app.json/dataActor cannot run in `exact open` or `exact verify`. Run `exact test`, "
                  "or build the app with `exact build ios --sdk simulator` or `exact build macos`.");
    return false;
}

static bool create_engine(void *context, bool replay, struct core_engine_core_engine **out,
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
    TRY(session_admit_hostless_calls(map, error));
    struct core_plan_links links = {};
    bool unsupported;
    struct session_model_options options = {.verify = replay};
    TRY(session_model_links(plan, map, options, &links, &unsupported, error));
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

bool session_startup_create(void *context, struct core_engine_core_engine **out,
                            struct slice *error) {
    return create_engine(context, false, out, error);
}

bool session_replay_create(void *context, struct core_engine_core_engine **out,
                           struct slice *error) {
    return create_engine(context, true, out, error);
}

struct session_engine_factory session_startup_factory(struct slice app) {
    struct slice *held = NEW(struct slice);
    *held = app;
    return (struct session_engine_factory){.context = held, .create = session_startup_create};
}
