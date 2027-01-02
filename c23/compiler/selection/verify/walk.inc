// Source-to-source port of session/verify/src/walk.rs (LLP 1196 D1a).
// Walk state and callbacks are session-owned; no process-wide mutable state is introduced.
// ---- Plan compilation and engine creation -------------------------------------------
#include "symmetry_inputs.h"
#include "canonical.h"
#include "../cli-verify-collection.h"

struct verify_app;
typedef bool (*verify_walk_engine_factory)(
    void *context, struct verify_app *app, struct core_engine_core_engine **engine,
    struct verify_collection_engine **collection, struct slice *error);

struct verify_app {
    struct slice app;
    struct slice canonical;
    struct plan *plan;
    struct source_map *map;
    struct ast_file *file;
    struct expanded *expanded;
    struct compiled_collection *collection;
    struct json_list preflight_findings;
    struct verify_symmetry_inputs symmetry;
    void *token;
    bool offline_images;
    bool exact_state;
    verify_walk_engine_factory engine_factory;
    void *engine_factory_context;
};

static void verify_ios_collection_findings(struct verify_app *self, struct slice entry,
                                           struct slice source,
                                           struct compile_error_list errors) {
    struct compile_session session =
        compile_session_for_target((struct slice_option){true, TEXT("ios")});
    struct check_report report = compile_session_check_path_source_for_target(
        &session, entry, source, (struct slice_option){true, TEXT("ios")});
    EACH (diagnostic, report.diagnostics) {
        const struct compile_error *error = &diagnostic->error;
        if (slice_is(error->pass, "warning") && slice_is(error->id, "lower-field-invisible"))
            PUSH(&self->preflight_findings,
                 cli_diagnostic_new(&LOWER_FIELD_INVISIBLE, format("[ios] {}", error->message)));
    }
    EACH (error, errors) {
        if (!slice_is(error->id, "apple.check-failed"))
            continue;
        struct json finding = cli_diagnostic_new(&CHECK_FINDING, format("[ios] {}", error->message));
        json_set(&finding, TEXT("id"), json_text(TEXT("apple.check-failed")));
        json_set(&finding, TEXT("doc"), json_text(TEXT("diag/REFERENCE.md#apple.check-failed")));
        PUSH(&self->preflight_findings, finding);
    }
}

static bool verify_cancelled(const struct verify_app *app) {
    return app->token
           && atomic_load_explicit((const atomic_bool *)app->token, memory_order_acquire);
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

static bool compile_verify_app(void *context, struct compile_cx *cx, struct port_compiled *out,
                               struct compile_error_list *errors) {
    struct verify_app *self = context;
    struct slice entry = path_join(self->app, TEXT("app.contract"));
    struct slice source = {};
    struct file_error read = {};
    if (!file_read_text(entry, &source, &read)) {
        PUSH(errors, ((struct compile_error){.pass = TEXT("use"),
                                             .id = TEXT("contract-unreadable"),
                                             .message = read.text,
                                             .file = {true, entry}}));
        return false;
    }
    if (!lowered_compile_mapped_in(cx, entry, source, true, out, errors)) {
        if (errors->count && slice_is(errors->at[0].id, "lower-collection-port")) {
            errors->count = 0;
            struct manifest manifest = {};
            struct slice manifest_error = {};
            if (manifest_read(self->app, &manifest, &manifest_error)) {
                struct json host = json_member(&manifest.json, TEXT("host"));
                struct json ios = json_member(&host, TEXT("ios"));
                if (ios.kind == JSON_OBJECT) {
                    struct port_compiled admitted = {};
                    if (!collection_ported_in(cx, entry,
                                              (struct capture_sites){.kind = CAPTURE_SITES_WITH_OMISSIONS},
                                              (struct slice_option){true, TEXT("ios")},
                                              &admitted, errors)) {
                        verify_ios_collection_findings(self, entry, source, *errors);
                        return false;
                    }
                    errors->count = 0;
                }
            }
            if (collection_ported_in(cx, entry,
                                     (struct capture_sites){.kind = CAPTURE_SITES_WITH_OMISSIONS},
                                     (struct slice_option){}, out, errors))
                return true;
        }
        return false;
    }
    return true;
}

static bool prepare_verify_links(const struct plan *plan, const struct source_map *map,
                                 bool offline_images, struct core_plan_links *links,
                                 struct slice *error) {
    struct json manifest = map->sources && map->sources->manifest.some
                               ? map->sources->manifest.value.json
                               : json_object();
    struct slice writer = {};
    if (!select_clipboard_writer(plan, manifest, &writer, error)) {
        *error = format("the app refused: {}", *error);
        return false;
    }
    struct core_plan_links built =
        development_dynamic_window(METRICS_COLUMN_WEB, !offline_images);
    built.property_mask = (built.property_mask & ~TABS) | panels_tabs(plan);
    if (!offline_images)
        built.property_mask |= IMAGES | IMAGE_ERRORS;
    built = core_plan_links_with_clipboard_writer(built, slice_is(writer, "1"));
    built = core_plan_links_with_wakelock(built, true);
    built = core_plan_links_with_orientationlock(built, true);
    struct native_tables *native = allocate(sizeof *native);
    *native = NATIVE_TABLES_PREVIEW;
    native->unpainted = true;
    built.native = native;
    *links = built;
    return true;
}

#include "../cli-verify-collection.inc"

static bool verify_make_engine_default(struct verify_app *self,
                               struct core_engine_core_engine **out,
                               struct verify_collection_engine **collection_out,
                               struct slice *error) {
    *collection_out = nullptr;
    if (self->collection) {
        struct verify_collection_engine *collection = nullptr;
        if (!verify_collection_engine_new(self->collection, self->app, self->offline_images,
                                          &collection, error))
            return false;
        *collection_out = collection;
        *out = collection->engine;
        return true;
    }
    struct core_plan_links links = {};
    if (!prepare_verify_links(self->plan, self->map, self->offline_images, &links, error))
        return false;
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
    if (!core_engine_core_engine_product_with((struct plan_input){.plan = self->plan},
                                              session_digest(0, self->app) >> 1 | 1, host,
                                              links, boot_admitted_new, nullptr, engine, error))
        return false;
    struct locations *locations = NEW(struct locations);
    struct u8_list encoded = plan_encode(self->plan);
    if (!dev_locations_read(self->map, encoded, locations, error))
        return false;
    struct dev_state dev = dev_state_new(locations, viewport);
    dev.map = self->map;
    dev.directory = self->app;
    if (!dev_install_state(engine, &dev, false, (struct unlaid_list){}, error))
        return false;
    *out = engine;
    return true;
}

static bool verify_make_engine(struct verify_app *self,
                               struct core_engine_core_engine **out,
                               struct verify_collection_engine **collection_out,
                               struct slice *error) {
    if (verify_cancelled(self)) {
        *error = TEXT("the walk was cancelled");
        return false;
    }
    if (self->engine_factory)
        return self->engine_factory(self->engine_factory_context, self, out, collection_out,
                                    error);
    return verify_make_engine_default(self, out, collection_out, error);
}

static bool verify_prepare(struct slice app, void *token, bool offline_images,
                           struct verify_app *self, struct slice *error) {
    struct verify_app context = {
        .token = token,
        .offline_images = offline_images,
    };
    if (verify_cancelled(&context))
        return false;
    struct slice canonical = {};
    struct file_error io = {};
    if (!path_canonical(app, &canonical, &io)) {
        *error = io.text;
        return false;
    }
    struct compile_session session = compile_session_for_target((struct slice_option){});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    context.app = canonical;
    if (!compile_session_with_cx_port_compiled_compile_error_list_result(
            &session, compile_verify_app, &context, &compiled, &errors)) {
        self->preflight_findings = context.preflight_findings;
        *error = compile_errors_text(errors);
        return false;
    }
    if (verify_cancelled(&context))
        return false;
    struct plan *plan = NEW(struct plan);
    struct source_map *map = NEW(struct source_map);
    struct compiled_collection *collection = nullptr;
    if (compiled.kind == PORT_COMPILED_COLLECTION) {
        collection = NEW(struct compiled_collection);
        *collection = compiled_collection_clone(&compiled.collection);
        *plan = collection->plan.plan;
        *map = collection->map;
    } else {
        *plan = compiled.ordinary.first;
        *map = compiled.ordinary.second;
    }
    struct ast_file *file = NEW(struct ast_file);
    struct slice entry = path_join(canonical, TEXT("app.contract"));
    struct slice source = {};
    struct file_error read = {};
    if (!file_read_text(entry, &source, &read)) {
        *error = read.text;
        return false;
    }
    struct ast_file_sources_sources_pair loaded = {};
    struct compile_error_list load_errors = {};
    if (!sources_load(entry, source, canonical, &loaded, &load_errors)) {
        *error = compile_errors_text(load_errors);
        return false;
    }
    *file = loaded.first;
    struct expanded_syntax_error_list_pair expansion =
        inline_expand_checked_for_verification(file);
    if (expansion.second.count) {
        const struct syntax_error *first = &expansion.second.at[0];
        *error = format("expansion failed: [{}] {}", first->id, first->message);
        return false;
    }
    struct expanded *expanded = NEW(struct expanded);
    *expanded = expansion.first;
    *self = (struct verify_app){.app = canonical, .canonical = canonical,
                                .plan = plan, .map = map, .file = file,
                                .expanded = expanded, .collection = collection, .token = token,
                                .offline_images = offline_images};
    self->symmetry = verify_symmetry_inputs_make(file, plan);
    return true;
}

// ---- Walk inputs and observed state --------------------------------------------------

// verify-world.h is included at the translation unit boundary. Its opaque world handle keeps
// the type dependency acyclic; world.c is included after this file.

enum verify_input_kind : uint8_t {
    VINPUT_OPEN,
    VINPUT_PRESS,
    VINPUT_SCROLL,
    VINPUT_BACK,
    VINPUT_TIMER,
};

struct verify_input {
    enum verify_input_kind kind;
    uint32_t node;
    double by_ms;
    struct slice url;
};
LIST(verify_input_list, struct verify_input);

struct verify_control {
    uint32_t node;
    struct slice role;
    struct slice name;
};
LIST(verify_control_list, struct verify_control);

// Rust walk::Actions: the two action names attached to the last recorded turn.
struct verify_action_provenance {
    struct slice_option handler;
    struct slice_option change_handler;
};

struct verify_work {
    uint64_t ticket;
    struct data_capability capability;
    struct slice method, url, target;
    struct slice body;
    struct u8_list body_bytes;
    struct slice_slice_pair_list headers;
    bool forced, cacheable;
};
LIST(verify_work_list, struct verify_work);

struct verify_call {
    uint64_t ticket;
    struct data_capability capability;
    struct slice target, source;
    struct u8_list args;
};
LIST(verify_call_list, struct verify_call);
LIST(verify_call_option_list, struct verify_call *);

struct verify_ticket_pair {
    uint64_t ticket, earlier;
};
LIST(verify_ticket_pair_list, struct verify_ticket_pair);

struct verify_target_ticket {
    struct slice target;
    uint64_t ticket;
};
LIST(verify_target_ticket_list, struct verify_target_ticket);

struct verify_calls_release {
    struct verify_call_list all;
    struct u64_list latest, cancelled, cancelled_at_release, held, withheld;
    struct verify_ticket_pair_list earlier;
    struct verify_target_ticket_list last_by_target;
    uint64_t stop_at, hold;
    bool has_stop_at, has_hold, stopped;
};

struct verify_settle_opts {
    bool has_stop_at, has_hold;
    uint64_t stop_at, hold;
};



struct verify_release {
    struct verify_work_list pending, retired;
    struct u64_list latest;
    struct verify_ticket_pair_list earlier;
    struct verify_target_ticket_list last_by_target;
    uint64_t last;
    bool has_last;
    struct verify_calls_release calls;
};

struct verify_write {
    struct slice slot;
    struct slice value;
};
LIST(verify_write_list, struct verify_write);

struct verify_observed {
    uint64_t key;
    struct slice url;
    bool has_route;
    uint32_t route;
    struct verify_control_list controls;
    struct verify_occluded_control_list occluded;
    struct verify_action_provenance actions;
    struct u32_list presses;
    struct u32_list scrolls;
    bool unread;
    struct slice unread_why;
    struct slice key_text;
    bool has_deadline;
    double deadline_at, deadline_now;
    struct verify_write_list writes;
};

struct verify_state {
    struct verify_input_list path;
    struct verify_observed observed;
    struct verify_canonical_state exact;
    struct verify_projection_result projection;
};

LIST(verify_state_list, struct verify_state);

struct verify_arrival {
    uint32_t parent, target;
    struct verify_input input;
    uint64_t key;
    struct verify_action_provenance actions;
};
LIST(verify_arrival_list, struct verify_arrival);

#include "walk_actions.c"

struct verify_replay_gap {
    struct slice why;
    struct slice target;
};
LIST(verify_replay_gap_list, struct verify_replay_gap);

#include "failure-candidate.h"

struct verify_request_checks {
    uint64_t requests, outcomes, cancelled;
    uint64_t app_releases, app_outcomes, app_cancelled, app_unnamed;
    struct verify_replay_gap_list gaps;
    struct verify_candidate_list candidates;
    struct slice fail_gap, app_gap;
};

struct verify_restart {
    bool some;
    struct slice older, newer, target;
    uint64_t ticket;
};
struct verify_result_root {
    uint64_t ticket;
    struct slice target;
    struct slice older_url, newer_url;
};
LIST(verify_result_root_list, struct verify_result_root);

struct verify_call_root {
    uint64_t ticket;
    struct slice target, source, url;
    struct u8_list args;
};
LIST(verify_call_root_list, struct verify_call_root);

struct verify_unpaired {
    struct slice target;
    uint64_t count;
};
LIST(verify_unpaired_list, struct verify_unpaired);

struct verify_result_checks {
    uint64_t late, duplicates, pairs, retired;
    uint64_t app_schedules, app_late, app_duplicates, app_pairs, app_superseded;
    bool app_tried_restore;
    struct slice gap, violation, app_gap, app_violation, app_restore;
    struct verify_restart restart;
    struct verify_result_root_list roots;
    struct verify_call_root_list call_roots;
    struct verify_unpaired_list unpaired;
};

static struct slice verify_join_slices(const struct slice_list *items, struct slice separator) {
    struct builder out = {};
    for (uint32_t i = 0; i < items->count; i++) {
        if (i)
            put(&out, separator);
        put(&out, items->at[i]);
    }
    return built(&out);
}

static int verify_write_order(const void *a, const void *b) {
    return slice_order(&((const struct verify_write *)a)->slot,
                       &((const struct verify_write *)b)->slot);
}

static bool verify_engine_writes(struct core_engine_core_engine *engine,
                                 struct verify_write **out, uint32_t *count) {
    struct api_turn_list turns = core_engine_core_engine_turns(engine, 0);
    struct verify_write *writes = nullptr;
    uint32_t n = 0;
    EACH (turn, turns) {
        EACH (write, turn->writes) {
            bool found = false;
            for (uint32_t i = 0; i < n; i++)
                if (slice_equal(writes[i].slot, write->slot)) {
                    writes[i].value = write->value;
                    found = true;
                    break;
                }
            if (!found) {
                if (!writes)
                    writes = allocate(0);
                struct verify_write *grown = allocate((n + 1) * sizeof *grown);
                if (n)
                    memcpy(grown, writes, n * sizeof *grown);
                grown[n++] = (struct verify_write){write->slot, write->value};
                writes = grown;
            }
        }
    }
    if (n > 1)
        qsort(writes, n, sizeof *writes, verify_write_order);
    *out = writes;
    *count = n;
    return true;
}

static void verify_writes_text(struct builder *out, struct verify_write *writes, uint32_t count,
                               struct slice router) {
    for (uint32_t i = 0; i < count; i++) {
        if (router.length && slice_equal(writes[i].slot, router))
            continue;
        put_format(out, "write {} = {}\n", writes[i].slot, writes[i].value);
    }
}

static void verify_slice_list_add_unique(struct slice_list *list, struct slice item) {
    EACH (existing, *list)
        if (slice_equal(*existing, item))
            return;
    PUSH(list, item);
}

static int verify_slice_compare(const void *a, const void *b) {
    return slice_order(a, b);
}

static bool verify_u64_contains(const struct u64_list *list, uint64_t value) {
    EACH (item, *list)
        if (*item == value)
            return true;
    return false;
}

static void verify_u64_add_unique(struct u64_list *list, uint64_t value) {
    if (!verify_u64_contains(list, value))
        PUSH(list, value);
}

static void verify_u64_remove(struct u64_list *list, uint64_t value) {
    for (uint32_t i = 0; i < list->count; i++)
        if (list->at[i] == value) {
            memmove(list->at + i, list->at + i + 1, (list->count - i - 1) * sizeof *list->at);
            list->count--;
            return;
        }
}

static void verify_work_remove(struct verify_work_list *pending, uint64_t ticket) {
    for (uint32_t i = 0; i < pending->count; i++)
        if (pending->at[i].ticket == ticket) {
            memmove(pending->at + i, pending->at + i + 1,
                    (pending->count - i - 1) * sizeof *pending->at);
            pending->count--;
            return;
        }
}

static struct verify_work *verify_release_find(struct verify_release *rel, uint64_t ticket) {
    for (uint32_t i = 0; i < rel->pending.count; i++)
        if (rel->pending.at[i].ticket == ticket)
            return &rel->pending.at[i];
    for (uint32_t i = 0; i < rel->retired.count; i++)
        if (rel->retired.at[i].ticket == ticket)
            return &rel->retired.at[i];
    return nullptr;
}

static bool verify_release_is_pending(struct verify_release *rel, uint64_t ticket) {
    for (uint32_t i = 0; i < rel->pending.count; i++)
        if (rel->pending.at[i].ticket == ticket)
            return true;
    return false;
}

static struct u8_list verify_bytes_copy(struct u8_list bytes) {
    struct u8_list out = {};
    if (!bytes.count)
        return out;
    out.at = allocate(bytes.count);
    memcpy(out.at, bytes.at, bytes.count);
    out.count = out.room = bytes.count;
    return out;
}

static struct slice_slice_pair_list verify_headers_copy(struct slice_slice_pair_list headers) {
    struct slice_slice_pair_list out = {};
    for (uint32_t i = 0; i < headers.count; i++) {
        struct slice key = headers.at[i].first, value = headers.at[i].second;
        struct slice key_copy = {}, value_copy = {};
        if (key.length) {
            char *p = allocate(key.length);
            memcpy(p, key.at, key.length);
            key_copy = (struct slice){p, key.length};
        }
        if (value.length) {
            char *p = allocate(value.length);
            memcpy(p, value.at, value.length);
            value_copy = (struct slice){p, value.length};
        }
        PUSH(&out, ((struct slice_slice_pair){key_copy, value_copy}));
    }
    return out;
}

static void verify_release_add(struct verify_release *rel, struct verify_work work, uint64_t ticket) {
    work.ticket = ticket;
    bool found = false;
    uint64_t earlier = 0;
    for (uint32_t i = 0; i < rel->last_by_target.count; i++)
        if (slice_equal(rel->last_by_target.at[i].target, work.target)) {
            earlier = rel->last_by_target.at[i].ticket;
            rel->last_by_target.at[i].ticket = ticket;
            found = true;
            break;
        }
    if (!found) {
        if (rel->has_last)
            earlier = rel->last;
        PUSH(&rel->last_by_target, ((struct verify_target_ticket){work.target, ticket}));
    } else if (rel->has_last) {
        // same-target: use the target's previous ticket, not the previous release
    }
    // Rust: last_by_target.insert returns previous same-target; or(sibling last)
    bool has_earlier = false;
    if (found)
        has_earlier = true;
    else if (rel->has_last) {
        has_earlier = true;
        earlier = rel->last;
    }
    if (has_earlier)
        PUSH(&rel->earlier, ((struct verify_ticket_pair){ticket, earlier}));
    rel->last = ticket;
    rel->has_last = true;
    PUSH(&rel->latest, ticket);
    PUSH(&rel->pending, work);
}

static void verify_release_cancel(struct verify_release *rel, uint64_t ticket) {
    for (uint32_t i = 0; i < rel->pending.count; i++)
        if (rel->pending.at[i].ticket == ticket) {
            struct verify_work work = rel->pending.at[i];
            memmove(rel->pending.at + i, rel->pending.at + i + 1,
                    (rel->pending.count - i - 1) * sizeof *rel->pending.at);
            rel->pending.count--;
            PUSH(&rel->retired, work);
            return;
        }
}

static struct verify_call *verify_call_find(struct verify_calls_release *calls, uint64_t ticket) {
    for (uint32_t i = 0; i < calls->all.count; i++)
        if (calls->all.at[i].ticket == ticket)
            return &calls->all.at[i];
    return nullptr;
}

static void verify_calls_record(struct verify_calls_release *calls, uint64_t ticket,
                                const struct api_call_data_capability *call, bool has_sibling,
                                uint64_t sibling) {
    uint64_t earlier = 0;
    bool found = false;
    for (uint32_t i = 0; i < calls->last_by_target.count; i++)
        if (slice_equal(calls->last_by_target.at[i].target, call->target)) {
            earlier = calls->last_by_target.at[i].ticket;
            calls->last_by_target.at[i].ticket = ticket;
            found = true;
            break;
        }
    if (!found)
        PUSH(&calls->last_by_target, ((struct verify_target_ticket){call->target, ticket}));
    if (found)
        PUSH(&calls->earlier, ((struct verify_ticket_pair){ticket, earlier}));
    else if (has_sibling)
        PUSH(&calls->earlier, ((struct verify_ticket_pair){ticket, sibling}));
    if (verify_u64_contains(&calls->cancelled, ticket))
        verify_u64_add_unique(&calls->cancelled_at_release, ticket);
    PUSH(&calls->latest, ticket);
    struct verify_call entry = {
        .ticket = ticket,
        .capability = call->capability,
        .target = call->target,
        .source = call->source,
        .args = verify_bytes_copy(call->args),
    };
    for (uint32_t i = 0; i < calls->all.count; i++)
        if (calls->all.at[i].ticket == ticket) {
            calls->all.at[i] = entry;
            return;
        }
    PUSH(&calls->all, entry);
}

// Settlement belongs to verify_world. All path replays pass the same world instance;
// its arena-backed cache, carrier, unanswered-call evidence and state key remain coherent.
static bool verify_settle_with(struct verify_world *world,
                               struct core_engine_core_engine *engine,
                               struct verify_collection_engine *collection,
                               struct verify_release *released,
                               struct slice_list *unanswered,
                               const struct verify_settle_opts *opts, struct slice *error) {
    if (!verify_world_settle(world, engine, collection, released, opts, error))
        return false;
    verify_world_merge_unanswered(world, unanswered);
    return true;
}

static bool verify_settle(struct verify_world *world,
                          struct core_engine_core_engine *engine,
                          struct verify_collection_engine *collection,
                          struct verify_release *released, struct slice_list *unanswered,
                          struct slice *error) {
    return verify_settle_with(world, engine, collection, released, unanswered, nullptr, error);
}

static struct slice verify_work_body_bytes(const struct verify_work *work) {
    if (work->body_bytes.count)
        return (struct slice){(const char *)work->body_bytes.at, work->body_bytes.count};
    return work->body;
}

static int verify_work_order(const void *a, const void *b) {
    const struct verify_work *x = a, *y = b;
    int order = slice_order(&x->method, &y->method);
    if (!order)
        order = slice_order(&x->url, &y->url);
    if (!order)
        order = slice_order(&x->target, &y->target);
    if (!order) {
        struct slice x_body = verify_work_body_bytes(x), y_body = verify_work_body_bytes(y);
        order = slice_order(&x_body, &y_body);
    }
    return order;
}

static void verify_work_body_debug(struct builder *out, struct slice bytes) {
    put_byte(out, '[');
    for (uint32_t i = 0; i < bytes.length; i++) {
        if (i)
            put(out, TEXT(", "));
        put_format(out, "{}", (uint64_t)(uint8_t)bytes.at[i]);
    }
    put_byte(out, ']');
}

static void verify_work_text(struct builder *out, struct verify_work_list *pending) {
    if (pending->count > 1)
        qsort(pending->at, pending->count, sizeof *pending->at, verify_work_order);
    for (uint32_t i = 0; i < pending->count; i++) {
        struct verify_work *work = &pending->at[i];
        put_format(out, "work {} {} for {} ", work->method, work->url, work->target);
        verify_work_body_debug(out, verify_work_body_bytes(work));
        put_byte(out, '\n');
    }
}

static struct slice verify_role_text(struct scene_role_option role) {
    if (!role.some)
        return TEXT("absent");
    return scene_role_name(role.value);
}

#include "../../core-engine/verify-engine-state.h"
#include "../../core-engine/verify-engine-image-nodes.h"
#include "verify-key-port.inc"

static struct verify_action_provenance
verify_last_action_provenance(struct core_engine_core_engine *engine) {
    struct verify_action_provenance out = {};
    struct api_turn_list turns = core_engine_core_engine_turns(engine, 0);
    if (!turns.count || !engine->inspect.dev)
        return out;
    const struct development_detail *detail = u64_development_detail_map_get(
        engine->inspect.dev->details, turns.at[turns.count - 1].index);
    if (detail)
        out = (struct verify_action_provenance){
            .handler = detail->handler,
            .change_handler = detail->change_handler,
        };
    return out;
}

#include "key.c"
// Keep existing same-TU consumers on the single key.c observation implementation.
#define verify_observe verify_key_observe

// ---- Running input paths --------------------------------------------------------------
#include "walk_drive.c"

// ---- Walk ---------------------------------------------------------------------------

struct verify_route {
    struct slice name;
    struct slice url;
    uint32_t number;
};
LIST(verify_route_list, struct verify_route);

// `unanswered` is a final projection of world->unanswered for existing claims/requests
// consumers. The world itself is passed through all main and counterexample replays.
struct verify_slot_scope {
    uint32_t instance;
    struct slice component;
    struct slice_list slots;
};
LIST(verify_slot_scope_list, struct verify_slot_scope);

struct verify_walk_panic {
    struct verify_input_list path;
    struct slice message;
};
LIST(verify_walk_panic_list, struct verify_walk_panic);

struct verify_walk {
    struct verify_world *world;
    struct verify_url_checks urls;
    const struct verify_url_engine_ops *url_ops;
    void *url_context;
    struct verify_route_list routes;
    struct verify_slot_scope_list slot_scopes;
    struct slice_list roots;
    struct verify_state_list states;
    struct verify_arrival_list arrivals;
    struct verify_walk_panic_list panicked;
    struct u64_list keys;
    struct slice_list declined_paths;
    struct slice_list declined_whys;
    uint32_t events, cut, deepest;
    uint32_t depth, budget;
    int merge_kind;
    struct slice merge_word;
    struct slice_list fixed, varied;
    struct slice orbit_scope;
    struct slice_list unanswered;
    int64_t started_ns;
    int64_t elapsed_ms;
    struct slice router;
    // Exact-state evidence stays non-exhaustive while the engine projection has opaque fields.
    struct verify_projection_opaque_fields projection_opaque;
    bool projection_degraded;
    struct verify_request_checks requests;
    struct verify_result_checks results;
    bool cancelled;
    bool exact_falsified;
    void (*offer_seed)(void *context, struct verify_input_list *offered);
    void *offer_seed_context;
};

// Rust properties::eval_over_walk builds this table from Expanded.instances,
// Expanded.root.states and Expanded.state_instances. Keep one row per instance, including
// repeated component instances; dynamic `after` evaluation still refuses ambiguity exactly as
// Rust does rather than guessing which component instance ran an action.
#include "verify-walk-exact.inc"

#include "walk.c"
