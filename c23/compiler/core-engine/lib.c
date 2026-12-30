// engine/core-engine/src/lib.rs
#include "core-engine.h"
#include "publisher.h"
#include "development-state.h"

// lib.rs:243-245
bool core_engine_edits(const struct core_plan_links *links) {
    return links->regions.some || links->routes.some;
}

// lib.rs:249-251
bool core_engine_routes(const struct core_plan_links *links) {
    return links->routes.some;
}

#if !EXACT_ANDROID
// lib.rs:369-382
// Default Apple list row-pair collector (`LLP 1251.000`). Kept out of `CoreEngine` publication
// paths and referenced only through `RowPairConfig` from Apple list entry points so `-dead_strip`
// eliminates both the matcher and row lookups from `apps/hello` and `apps/notes` (`P9`).
struct core_engine_row_lookup {
    const struct published_rows *rows;
    const struct node_numbers *numbers;
};

static struct size_option core_engine_row_lookup_index(void *context, uint32_t number) {
    const struct core_engine_row_lookup *lookup = context;
    struct slot_id_option id = node_numbers_id(lookup->numbers, number);
    if (!id.some)
        return (struct size_option){};
    return published_rows_index(lookup->rows, id.value);
}

static struct replace_list core_engine_collect_core_row_pairs(const struct scene_tables *held,
                                                              const struct published_rows *held_rows,
                                                              const struct node_numbers *held_numbers,
                                                              struct u32_list list_parents,
                                                              const struct scene_revision *rev) {
    if (!held_rows)
        return row_pairs_collect_from_revision(held, rev, list_parents, (struct u32_size_pair_list_option){});
    struct core_engine_row_lookup lookup = {held_rows, held_numbers};
    return row_pairs_collect_indexed(held, rev, list_parents, core_engine_row_lookup_index, &lookup);
}

// lib.rs:386-388
const struct row_pair_config ROW_PAIR_CONFIG_DEFAULT = {core_engine_collect_core_row_pairs};
#endif

// lib.rs:450-458
enum verdict core_engine_core_engine_refuse_input(struct core_engine_core_engine *self, enum verdict refused,
                                                  enum verdict due) {
    core_engine_core_engine_finish_timed_arrival(self, false);
    return due == VERDICT_ACCEPTED ? refused : due;
}

// The Debug text of a verdict, which the refusals name.
static struct slice core_engine_verdict_debug(enum verdict verdict) {
    switch (verdict) {
    case VERDICT_ACCEPTED:
        return TEXT("Accepted");
    case VERDICT_QUEUED:
        return TEXT("Queued");
    case VERDICT_IDLE:
        return TEXT("Idle");
    case VERDICT_DELAYED:
        return TEXT("Delayed");
    case VERDICT_DROPPED:
        return TEXT("Dropped");
    case VERDICT_WRONG_SESSION:
        return TEXT("WrongSession");
    case VERDICT_STALE_GENERATION:
        return TEXT("StaleGeneration");
    case VERDICT_SUSPENDED:
        return TEXT("Suspended");
    case VERDICT_OWNER_GONE:
        return TEXT("OwnerGone");
    case VERDICT_OWNER_PAUSED:
        return TEXT("OwnerPaused");
    case VERDICT_OWNER_INACTIVE:
        return TEXT("OwnerInactive");
    case VERDICT_UNKNOWN_CAPABILITY:
        return TEXT("UnknownCapability");
    case VERDICT_CONSUMED:
        return TEXT("Consumed");
    case VERDICT_OUT_OF_ORDER:
        return TEXT("OutOfOrder");
    case VERDICT_CANCELLED:
        return TEXT("Cancelled");
    case VERDICT_COMMIT_REFUSED:
        return TEXT("CommitRefused");
    case VERDICT_APP_REFUSED:
        return TEXT("AppRefused");
    case VERDICT_ENDED:
        return TEXT("Ended");
    case VERDICT_NOT_ENDED:
        return TEXT("NotEnded");
    case VERDICT_INVALID_OWNER:
        return TEXT("InvalidOwner");
    case VERDICT_QUEUE_FULL:
        return TEXT("QueueFull");
    case VERDICT_REPLY_REFUSED:
        return TEXT("ReplyRefused");
    }
    UNREACHABLE("verdict");
}

// The product's admission, called once by `with_admission` with the links it resolved.
struct core_engine_product_admit {
    bool (*admit)(void *context, struct plan_input, struct core_plan_links, struct boot_admitted *out,
                  struct slice *error);
    void *context;
    struct plan_input shared;
    struct core_plan_links links;
};

static bool core_engine_product_admit_once(void *context, struct boot_admitted *out, struct slice *error) {
    const struct core_engine_product_admit *call = context;
    return call->admit(call->context, call->shared, call->links, out, error);
}

// lib.rs:487-498
bool core_engine_core_engine_product_with(struct plan_input shared, uint64_t id, struct host_inputs host,
                                          struct core_plan_links links,
                                          bool (*admit)(void *context, struct plan_input,
                                                        struct core_plan_links, struct boot_admitted *out,
                                                        struct slice *error),
                                          void *context, struct core_engine_core_engine *out,
                                          struct slice *error) {
    // Explicit product metrics can differ from the host's typography.
    if (!links.style_column.some)
        links.style_column = (struct metrics_column_option){true, host.column};
    routing_link(&links);
    struct core_engine_product_admit call = {admit, context, shared, links};
    return core_engine_core_engine_with_admission(core_engine_product_admit_once, &call, id, host, out,
                                                  error);
}

// The viewport and body font that a window of this admission starts from.
struct core_engine_admission_viewport {
    struct api_viewport viewport;
    struct constraints_body_font_pair sample;
};

static struct window_state core_engine_admission_window(void *context, struct slice_size_map used) {
    const struct core_engine_admission_viewport *view = context;
    struct f32_x2_option points = {};
    if (slice_size_map_has(used, TEXT("resource.exactViewport")))
        points = (struct f32_x2_option){true, {{view->viewport.width, view->viewport.height}}};
    return window_state_new(view->sample.first, view->sample.second, points);
}

static struct f32_x3 core_engine_measure_platform(void *context, const struct text_request *request) {
    return viewport_measure_points(context, request);
}

// lib.rs:501-520
bool core_engine_core_engine_with_admission(bool (*admit)(void *context, struct boot_admitted *out,
                                                          struct slice *error),
                                            void *context, uint64_t id, struct host_inputs host,
                                            struct core_engine_core_engine *out, struct slice *error) {
    size_t column = metrics_column_index(host.column);
    struct constraints_body_font_pair_option sample = {};
    enum layout_refusal_key key;
    if (!viewport_sample(host.viewport, &sample, &key)) {
        *error = layout_refusal_key_key(key);
        return false;
    }
    if (!sample.some) {
        *error = TEXT("use a representable viewport and body font");
        return false;
    }
    struct boot_admitted admitted;
    if (!admit(context, &admitted, error))
        return false;
    struct core_engine_admission_viewport view = {host.viewport, sample.value};
    struct host_config config = host_config_new(core_engine_measure_platform, host.platform, column);
    return core_engine_core_engine_build_shell(admitted, id, core_engine_admission_window, &view, config, out,
                                               error);
}

// lib.rs:522-603
bool core_engine_core_engine_build_shell(struct boot_admitted admitted, uint64_t id,
                                         struct window_state (*make_window)(void *context,
                                                                            struct slice_size_map),
                                         void *context, struct host_config host,
                                         struct core_engine_core_engine *out, struct slice *error) {
    struct plan_shared_core_plan_links_pair selection = boot_admitted_selection(&admitted);
    struct plan *plan = selection.first;
    struct core_plan_links links = selection.second;
    struct slice_size_map used = boot_admitted_used(&admitted);
    // The location table refuses a routes table it cannot open, as the current engine's
    // constructor does; a product without a router links neither.
    if (links.routes.some && plan->router.some) {
        struct slice canonical;
        struct model_refusal refusal;
        if (!core_route_canonical_url(plan, (struct slice_option){}, &canonical, &refusal)) {
            *error = model_refusal_text(&refusal);
            return false;
        }
    }
    // Each construction has its own document generation, so no receipt, observation or
    // wrapped input another construction issued is admitted here.
    struct reply_epoch epoch = {};
    struct construction construction = reply_epoch_construction(&epoch, id);
    uint32_t generation;
    if (!reply_stamp_scene_generation(construction.stamp, &generation, error))
        return false;
#if EXACT_NATIVE
    struct producer scene;
    if (!producer_new(id, generation, &scene, error))
        return false;
#else
    struct publisher scene;
    TRY(publisher_new(id, generation, &scene, error));
    publisher_fold_behind(&scene);
#endif
    bool tabs = (links.property_mask & TABS) != 0;
    if (!tabs && panels_tabs(plan) != 0) {
        *error = TEXT("routes.tab: regenerate the product links with its tabs");
        return false;
    }
    struct window_state window = make_window(context, used);
    struct reply_epoch_option reply_epoch = {};
    if (admission_support_uses_data(plan, used))
        reply_epoch = (struct reply_epoch_option){true, reply_epoch_clone(&epoch)};
    struct publication_sites sites;
    if (!publication_sites_new(SHARE(plan), used, links, &sites, error))
        return false;
    struct publication_state view = publication_state_new(scene, generation, sites, used);
    struct turn_log log = {};
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    if (passwords_typed(UINT32_MAX) && slice_size_map_has(used, TEXT("prop.type")))
        log.passwords = passwords_declared(plan);
#endif
    *out = (struct core_engine_core_engine){
        .plan = SHARE(plan),
        .admitted = admitted,
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
        .shared_settings = nullptr,
#endif
        .receiver = submit_receiver_new(epoch),
        .reply_epoch = reply_epoch,
        .window = window,
        .host = host,
        .log = log,
        .view = view,
#if CORE_ENGINE_TYPED_DRAG
        .drag_owner = {},
#endif
#if EXACT_BACK_FENCE_ACTIVE
        .back_fences = {},
#endif
#if CORE_ENGINE_SSR
        .reply_failure = {},
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
        .wake = wake_holders_of(plan),
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
        .orientation = orientation_holders_of(plan),
#endif
    };
    return true;
}

// lib.rs:615-653
enum verdict core_engine_core_engine_enqueue(struct core_engine_core_engine *self, struct api_event event,
                                             bool _secure, bool _captured) {
    return core_engine_core_engine_push_input(self, event, _secure, _captured, (struct arrival_option){},
                                              (struct posted_order){.kind = POSTED_ORDER_ARRIVAL});
}

// lib.rs:672-674
void core_engine_core_engine_set_border_grid(struct core_engine_core_engine *self, struct border_grid grid) {
    self->host.border_grid = (struct border_grid_option){true, grid};
}

// lib.rs:679-684
void core_engine_core_engine_set_root_settings(struct core_engine_core_engine *self,
                                               struct root_settings *store) {
    boot_admitted_set_root_settings(&self->admitted, store);
}

#if EXACT_SWITCH_CONTROL
// The switch frame's side in device units: a positive whole number of points.
static bool core_engine_switch_units(float points, int32_t *out) {
    struct core_fault fault;
    return points_point_units(points, out, &fault) && *out > 0;
}

// lib.rs:688-698
bool core_engine_core_engine_set_switch_size(struct core_engine_core_engine *self, float width, float height,
                                             struct slice *error) {
    int32_t width_units, height_units;
    if (!core_engine_switch_units(width, &width_units) || !core_engine_switch_units(height, &height_units)) {
        *error = TEXT("supply a positive, finite switch frame in points");
        return false;
    }
    self->host.switch_size = (struct i32_x2_option){true, {{width_units, height_units}}};
    return true;
}
#endif

// lib.rs:701-706
void core_engine_core_engine_set_native_button_sizing(struct core_engine_core_engine *self, bool enabled) {
    self->host.native_button_sizing = enabled;
    if (self->session.some)
        state_session_set_native_button_sizing(&self->session.value, enabled);
}

// lib.rs:799-801
uint64_t core_engine_core_engine_recorded(struct core_engine_core_engine *self) {
    return turn_log_next_index(&self->log);
}

// lib.rs:803-805
enum verdict core_engine_core_engine_record(struct core_engine_core_engine *self, struct api_cause cause,
                                            enum verdict verdict, struct api_write_list writes) {
    return core_engine_core_engine_record_with_arrival(self, cause, verdict, writes,
                                                       (struct arrival_option){});
}

#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
// lib.rs:809-815
void core_engine_core_engine_set_wall_clock(struct core_engine_core_engine *self,
                                            bool (*sample)(struct host_facts *, struct f64_f64_pair *out,
                                                           struct slice *error)) {
    if (self->plan->locale.some
        || slice_size_map_has(boot_admitted_used(&self->admitted), TEXT("resource.exactTime")))
        self->timing.wall_clock = sample;
}
#endif

#if EXACT_INLINE_ATOMS
// The markdown runs of the atoms reader, as the session inputs call them.
static struct owned_text_run_list core_engine_markdown_runs(void *context, struct slice text,
                                                            const struct computed_style *style,
                                                            const struct atom_source *source) {
    return core_engine_atoms_reader_runs(context, text, style, source);
}
#endif

// Whether a node has a navigate handler in the session, for the ancestor search of a route change.
static bool core_engine_has_navigate_handler(void *context, struct slot_id id) {
    return state_session_handler(context, id, EVENT_KIND_NAVIGATE).some;
}

// lib.rs:817-993
bool core_engine_core_engine_open_with_seed(struct core_engine_core_engine *self, struct slice url,
                                            const struct kept_image *kept_seed, struct slice *out,
                                            struct model_refusal *error) {
    // Boot refuses a router the product does not link (`ROUTES` false), so such a
    // product opens no route and links no route code.
    bool routed = self->plan->router.some;
    struct slice canonical;
    if (routed) {
        if (!core_route_canonical_url(self->plan, (struct slice_option){true, url}, &canonical, error))
            return false;
    } else if (slice_is(url, "/")) {
        canonical = url;
    } else {
        *error = (struct model_refusal){REASON_UNKNOWN_ROUTE, url, TEXT("open / for a plan without routes")};
        return false;
    }
    if (self->session.some) {
        if (routed) {
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
            core_engine_core_engine_start_password_turn(self);
#endif
            struct api_write_list writes = {};
            struct slot_id_option root = {};
            if (self->view.sites.roots.count)
                root = (struct slot_id_option){true, self->view.sites.roots.at[0]};
            struct slot_id_option handler = {};
            if (root.some) {
                struct reader_projection reader = state_session_reader(&self->session.value);
                handler = reader_projection_ancestor(&reader, root.value, core_engine_has_navigate_handler,
                                                     &self->session.value);
            }
            enum verdict verdict;
            if (handler.some) {
                verdict = core_engine_core_engine_deliver_action(
                    self, handler.value, EVENT_KIND_NAVIGATE,
                    (struct plan_value_option){true, {.kind = PLAN_VALUE_STR, .str = canonical}}, &writes);
            } else {
                verdict = core_engine_core_engine_go(self, canonical, &writes);
            }
            uint64_t turn = core_engine_core_engine_recorded(self);
            verdict = core_engine_core_engine_record(
                self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = canonical}, verdict, writes);
            if (verdict != VERDICT_ACCEPTED) {
                struct slice_option detail = core_engine_core_engine_refusal(self, turn);
                struct layout_refusal_key_option refused = {};
                if (detail.some)
                    refused = layout_refusal_key_named(detail.value);
                if (refused.some) {
                    *error = viewport_layout_refusal(refused.value);
                } else {
                    *error = (struct model_refusal){REASON_TABLE, core_engine_verdict_debug(verdict),
                                                    verdict_fix(verdict)};
                }
                return false;
            }
        }
        *out = self->url;
        return true;
    }
#if EXACT_NATIVE
    struct session_inputs inputs =
        host_config_session_inputs(&self->host, producer_session(&self->view.scene), &self->window);
#else
    struct session_inputs inputs =
        host_config_session_inputs(&self->host, publisher_session(&self->view.scene), &self->window);
#endif
#if EXACT_INLINE_ATOMS
    inputs.markdown_runs = core_engine_markdown_runs;
    inputs.markdown_runs_context = SHARE(self->view.sites.atoms);
#endif
    struct viewport_geometry split_geom = window_state_split_geometry(&self->window);
    double boot_now = self->timing.boot_clock;
    if (self->timing.arm.before_open)
        boot_now = clock_arm_clamp_clock(self->timing.arm.before_open(self->timing.arm.before_open_context),
                                         self->timing.boot_clock);
    struct slice detail;
#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
    if (!core_engine_core_engine_sample_wall_clock(self, boot_now, &detail)) {
        *error = (struct model_refusal){REASON_MISSING, detail,
                                        TEXT("check the device date and time zone and reopen")};
        return false;
    }
#endif
    struct host_facts_option facts = {};
    if (self->host.facts)
        facts = (struct host_facts_option){true, host_facts_clone(self->host.facts)};
    struct state_session session;
    if (!boot_admitted_boot_with_kept(&self->admitted, inputs, self->window.viewport, canonical, boot_now,
                                      self->window.rooted ? LAUNCH_ROOTED : nullptr, split_geom, facts,
                                      kept_seed, &session, &detail)) {
        core_engine_core_engine_record(self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = canonical},
                                       VERDICT_COMMIT_REFUSED, (struct api_write_list){});
        struct layout_refusal_key_option key = layout_refusal_key_named(detail);
        if (key.some) {
            *error = viewport_layout_refusal(key.value);
        } else {
            *error = (struct model_refusal){
                REASON_TABLE, detail,
                TEXT("repair the plan or launch URL, or regenerate its evaluator links")};
        }
        return false;
    }
    // A launch the table spells is installed; one it refuses is refused before the
    // session is, so a host is never told a URL the table did not give.
    struct slice_routing_entries_pair_option projected = routing_projection(self->plan, &session, split_geom);
    if (!projected.some) {
        // The refused session's layout is the closing host's to release in steps.
        struct pending_step retirement = state_session_take_layout_retirement(&session);
        struct pending_step closed =
            viewport_after(self->closed, self->closed_context, retirement.call, retirement.context);
        self->closed = closed.call;
        self->closed_context = closed.context;
        core_engine_core_engine_record(self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = canonical},
                                       VERDICT_COMMIT_REFUSED, (struct api_write_list){});
        *error = (struct model_refusal){REASON_TABLE,
                                        format("{} launches at a location the table refuses", canonical),
                                        TEXT("open a URL the routes table spells")};
        return false;
    }
    canonical = projected.value.first;
    struct routing_entries entries = projected.value.second;
    struct api_write_list writes = journal_initial_writes(self->plan, &session);
    // A product without a router holds no entry, so it has none to replace.
    self->view.entries = entries;
    state_session_pane_requests_projected(&session);
    covered_covered_clear(&self->view.covered);
#if EXACT_NATIVE
    self->view.covered_headers.count = 0;
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    wake_holders_open(&self->wake);
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    orientation_holders_open(&self->orientation);
#endif
    struct page_page page = core_engine_core_engine_window_page(self);
    state_session_show_feeds(&session, page.hidden, page.has_focus);
    self->session = (struct state_session_option){true, session};
#if CORE_ENGINE_TYPED_DRAG
    self->drag_owner = (struct drag_owner_option){true, drag_owner_default()};
#endif
    self->host.image_intrinsics.count = 0;
    call_metrics_reset(&self->calls);
#if EXACT_ENGINE_DEVELOPMENT
    if (self->inspect.dev) {
        dev_state_opened(self->inspect.dev);
    }
#endif
#if EXACT_NATIVE
    core_engine_core_engine_sync_dialog_open(self);
#endif
    core_engine_core_engine_install_before_open_clock(self);
    self->url = canonical;
    core_engine_core_engine_sync_window_target(self);
    host_publication_changed(&self->view.status, false);
    enum verdict verdict = core_engine_core_engine_record(
        self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = canonical}, VERDICT_ACCEPTED, writes);
    if (verdict != VERDICT_ACCEPTED) {
        *error = (struct model_refusal){
            REASON_TABLE, format("opening viewport refused: {}", core_engine_verdict_debug(verdict)),
            TEXT("check resize, scroll and focus handlers")};
        return false;
    }
    *out = canonical;
    return true;
}
