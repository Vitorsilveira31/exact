// apple/src/core_product.rs
#include "session-product.h"
#include "../base/host.h"
#include "../core-plan/admit.h"
#include "../plan/decode.h"
#include <stdlib.h>
#include <time.h>

static void core_product_prepare_apple(struct core_engine_core_engine *engine);

#if EXACT_TEXT_ROOT
static bool literal_admits(struct u8_list) {
    return false;
}

static bool literal_lower(struct u8_list, struct core_eval_step_list *, struct slice *error) {
    *error = TEXT("a literal text root cannot run a body");
    return false;
}

static bool literal_opcode(struct slice) {
    return true;
}
#endif

// core_product.rs:19-85. Only the fixed archive names a plan-specific link table.
struct core_plan_links session_product_links(void) {
#if EXACT_TEXT_ROOT
    return (struct core_plan_links){
        .product = {.some = true},
        .property_mask = TEXT_ROOT,
        .decoder = decoder_new(TEXT_ROOT, false),
        .body = {literal_admits, literal_lower},
        .opcodes = literal_opcode,
        .layout = session_text_root,
    };
#elif EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD && !EXACT_CORE_DYNAMIC
#ifdef EXACT_CORE_LINKS
    return
#include EXACT_CORE_LINKS
        ;
#else
    extern const struct core_plan_links CORE_PRODUCT_LINKS;
    return CORE_PRODUCT_LINKS;
#endif
#else
    bool dynamic = EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD;
    struct core_plan_links links = development_dynamic_window(COLUMN, !dynamic || EXACT_CANVAS_IMAGES);
    links = core_plan_links_with_clipboard_writer(links, APPLE_SESSION_CLIPBOARD_WRITER);
    links = core_plan_links_with_wakelock(links, EXACT_WAKELOCK);
    if (dynamic) {
#if EXACT_HOST_APPKIT
        links.columns = BOX(column_link_with_status_items(*LINKS_DYNAMIC.columns));
#endif
#if APPLE_SESSION_TIER2_TEXT
        links.layout = drivers_driver_all_tier2;
#endif
    } else {
        links = core_plan_links_with_orientationlock(links, false);
#if !EXACT_CORE_PRODUCT
        links.native = &NATIVE_TABLES_COMMAND_OBSERVER;
#endif
    }
    return links;
#endif
}

unsigned __int128 session_inspection_tables(void) {
    struct core_plan_links links = session_product_links();
    return core_plan_links_inspection_tables(core_plan_links_selection(&links), &links);
}

bool session_page_linked(void) {
    struct core_plan_links links = session_product_links();
    return links.data && source_links_reads_page(links.data);
}

bool session_routes_linked(void) {
    struct core_plan_links links = session_product_links();
    return EXACT_APPLE_CANVAS || core_engine_routes(&links);
}

// core_product.rs:99-110
const enum metrics_column COLUMN =
    (!EXACT_CORE_PRODUCT && (EXACT_BUTTON_METRICS || (EXACT_KEY_ROUTES && !EXACT_IOS))) ? METRICS_COLUMN_IOS
                                                                                        : METRICS_COLUMN_WEB;

// core_product.rs:179-270
bool core_product_product(struct plan_input plan, uint64_t id, struct measurer *measure,
                          struct api_viewport viewport,
                          bool (*admit)(void *context, struct plan_input, struct core_plan_links,
                                        struct boot_admitted *out, struct slice *error),
                          void *context, struct core_engine_core_engine *out, struct slice *error) {
    struct core_plan_links links = core_plan_links_in_column(session_product_links(), COLUMN);
    struct host_inputs host = {
        .viewport = viewport,
        .platform = measure->for_plan(measure->self, plan.plan),
        .column = EXACT_IOS ? METRICS_COLUMN_IOS : COLUMN,
    };
#if EXACT_GROUPED_ROWS && EXACT_IOS
    struct f32_option card_floor = {};
    if ((EXACT_CORE_PRODUCT && !EXACT_CORE_DYNAMIC) || presentation_has_grouped_rows(plan.plan)) {
        // The host resolves both immutable metrics before starting a layout worker.
        bool exact_uikit_grouped_insets(float *row, float *floor);
        float inset = 0, floor = 0;
        if (exact_uikit_grouped_insets(&inset, &floor))
            card_floor = (struct f32_option){true, floor};
        int32_t units = 0;
        struct core_fault fault = {};
        if (!points_point_units(inset, &units, &fault)) {
            *error = TEXT("invalid UIKit grouped row inset");
            return false;
        }
        links.uikit_row_inset = (struct i32_option){true, units};
    }
#endif
#if EXACT_SWITCH_CONTROL
    bool switches = (EXACT_CORE_PRODUCT && !EXACT_CORE_DYNAMIC) || sites_needs_switch(plan.plan);
#endif
#if EXACT_APPLE && (EXACT_ROOT_SETTINGS || EXACT_CORE_DYNAMIC)
    bool settings = !EXACT_CORE_DYNAMIC || plan_root_settings_required(plan.plan);
#endif
#if EXACT_APPLE && (EXACT_CORE_DYNAMIC || EXACT_BUNDLE_VERSION)
    bool reads_version = host_facts_reads_bundle_version(plan.plan);
#endif
#if EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD
#if EXACT_CORE_DYNAMIC
    bool row_pairs = apple_plan_has_list(plan.plan);
#else
    bool row_pairs = (core_plan_links_selection(&links) & LINKS_WINDOWS) != 0;
#endif
#endif
    if (!core_engine_core_engine_product_with(plan, id, host, links, admit, context, out, error))
        return false;
#if EXACT_APPLE && (EXACT_CORE_DYNAMIC || EXACT_BUNDLE_VERSION)
    if (reads_version)
        core_engine_core_engine_set_delivery(out, core_product_bundle_delivery());
#endif
    core_product_prepare_apple(out);
#if EXACT_GROUPED_ROWS && EXACT_IOS
    if (card_floor.some
        && !core_engine_core_engine_set_grouped_card_floor(true, true, true, UINT32_MAX, out,
                                                           card_floor.value, error))
        return false;
#endif
#if EXACT_SWITCH_CONTROL
    if (switches) {
        // Switch products construct sessions on the main actor. Only the size enters layout.
        void exact_uikit_switch_metrics(struct scene_metrics * frame);
        struct scene_metrics frame = {};
        exact_uikit_switch_metrics(&frame);
        if (!core_engine_core_engine_set_switch_size(out, frame.width, frame.height, error))
            return false;
    }
#endif
#if EXACT_APPLE && (EXACT_ROOT_SETTINGS || EXACT_CORE_DYNAMIC)
    if (settings)
        settings_install(out);
#endif
#if EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD
    if (row_pairs)
        core_engine_core_engine_set_row_pairs(
            out, (struct row_pair_config_option){true, apple_default_row_pairs()});
#endif
#if EXACT_TIER2_TEXT && APPLE_SESSION_TIER2_TEXT
    tier2_text_install(out, core_engine_core_engine_plan(out));
#endif
    return true;
}

// core_product.rs:276-292
struct scene_metrics plain_measure(const struct plain *self, const struct text_measure_request *request) {
    float width = 0;
    switch (request->width.kind) {
    case AXIS_OFFER_DEFINITE:
        width = request->width.definite;
        break;
    case AXIS_OFFER_MIN_CONTENT:
        width = 0.f;
        break;
    case AXIS_OFFER_MAX_CONTENT:
        width = INFINITY;
        break;
    }
    float size = request->runs.at[0].style.font_size;
    struct api_platform *value = self->value;
    if (request->runs.count == 1)
        return value->measure(value->self, request->runs.at[0].text, size, width);
    struct builder text = {};
    EACH (run, request->runs)
        put(&text, run->text);
    return value->measure(value->self, built(&text), size, width);
}

// core_product.rs:295-312
bool core_product_decode(unsigned __int128 tables, struct u8_list bytes, bool check_seek,
                         struct plan_input *out, struct slice *error) {
    struct plan_input input = {};
    struct u8_list_option bundle = apple_bundled_plan(bytes);
    if (bundle.some)
        TRY(plan_input_decode_bundled(bundle.value, tables, &input, error));
    else
        TRY(plan_input_decode(bytes, tables, &input, error));
    if (check_seek && queries_list_seek_required(input.plan)) {
        *error = TEXT("missing links: seek; supply these capability links");
        return false;
    }
    *out = input;
    return true;
}

// core_product.rs:354-380
static bool session_load_styled(void *, struct u8_list bytes, bool check_seek, struct plan_input *out,
                                struct slice *error) {
    return core_product_decode(session_inspection_tables(), bytes, check_seek, out, error);
}

static bool session_load_plain(void *self, struct u8_list bytes, bool check_seek, struct plan_input *out,
                               struct slice *error) {
#if EXACT_CORE_DYNAMIC
    return session_load_styled(self, bytes, check_seek, out, error);
#else
    (void)self;
    struct core_plan_links links = session_product_links();
    return core_product_decode(core_plan_links_admitted_tables_mask(&links), bytes, check_seek, out, error);
#endif
}

static struct styled_platform *session_plain_for_plan(void *platform, const struct plan *) {
    struct plain *plain = BOX((struct plain){platform});
    return BOX(plain_as_styled_platform(plain));
}

static struct styled_platform *session_styled_for_plan(void *platform, const struct plan *plan) {
#if EXACT_HOST_APPKIT
    return mac_text_for_plan(platform, plan);
#else
    (void)plan;
    return platform;
#endif
}

struct measurer *session_plain_platform(struct api_platform *platform) {
    return BOX((struct measurer){platform, session_load_plain, session_plain_for_plan});
}

struct measurer *session_styled_platform(struct styled_platform *platform) {
    return BOX((struct measurer){platform, session_load_styled, session_styled_for_plan});
}

// core_product.rs:382-396
bool apple_session_engine(struct u8_list bytes, uint64_t id, struct measurer *measure,
                           struct api_viewport viewport, bool check_seek,
                           struct core_engine_core_engine *out, struct slice *error) {
    struct plan_input input = {};
    TRY(measure->load(measure->self, bytes, check_seek, &input, error));
    return core_product_product(input, id, measure, viewport, boot_admitted_new, nullptr, out, error);
}

bool core_product_engine_api_platform_mut(struct u8_list bytes, uint64_t id, struct api_platform *measure,
                                          struct api_viewport viewport, bool check_seek,
                                          struct core_engine_core_engine *out, struct slice *error) {
    return apple_session_engine(bytes, id, session_plain_platform(measure), viewport, check_seek, out, error);
}

bool core_product_engine_styled_platform_mut(struct u8_list bytes, uint64_t id,
                                             struct styled_platform *measure, struct api_viewport viewport,
                                             bool check_seek, struct core_engine_core_engine *out,
                                             struct slice *error) {
    return apple_session_engine(bytes, id, session_styled_platform(measure), viewport, check_seek, out, error);
}

#if EXACT_WALL_CLOCK
// core_product.rs:411-438
bool core_product_wall_clock(struct host_facts *facts, struct f64_f64_pair *out, struct slice *error) {
    struct timespec now = {};
    if (clock_gettime(CLOCK_REALTIME, &now) != 0) {
        *error = TEXT("the system date is unavailable");
        return false;
    }
    if (now.tv_sec < 0) {
        *error = TEXT("the system date precedes the Unix epoch");
        return false;
    }
    uint64_t seconds = (uint64_t)now.tv_sec;
    double epoch = (double)seconds * 1000. + (double)now.tv_nsec / 1000000.;
    double offset = 0;
    if (!local_utc_offset(seconds, &offset, error))
        return false;
#if EXACT_APPLE
    struct slice_slice_pair place = cf_device();
    ptrdiff_t weekday = cf_first_weekday();
    clock_place_apply(facts, (struct slice_slice_offset_triple){place.first, place.second, weekday});
    if (facts->seed == 0.)
        facts->seed = (double)arc4random();
#else
    (void)facts;
#endif
    *out = (struct f64_f64_pair){epoch, offset};
    return true;
}
#endif

// core_product.rs:483-495
static void core_product_prepare_apple(struct core_engine_core_engine *engine) {
#if EXACT_WALL_CLOCK
    core_engine_core_engine_set_wall_clock(engine, core_product_wall_clock);
#endif
    core_engine_core_engine_set_native_button_sizing(engine, true);
#if EXACT_IOS && !EXACT_NO_SYSTEM_SPACING
    core_engine_core_engine_set_display_scale(true, true, true, UINT32_MAX, engine, display_scale());
#endif
#if EXACT_HOST_APPKIT
    if (session_page_linked())
        (void)core_engine_core_engine_set_window_focus(engine, false);
#endif
}

#if EXACT_WALL_CLOCK && !EXACT_APPLE_CANVAS
// core_product.rs:501-510
bool exact_session_refresh_wall_clock(void *raw) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(session, &loaded, &error)
              && core_engine_core_engine_refresh_wall_clock(&loaded->engine, &error);
    if (ok)
        session_state_core_engine_core_engine_settler(session, loaded);
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return session_state_core_engine_core_engine_record(session, result);
}
#endif
