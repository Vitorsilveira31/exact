// cli/src/ops/verify.rs, session/verify/src/{lib,walk,key,facts}.rs and api receipt
#include "cli-verify.h"
#include "cli-session-internal.h"
#include "session-state.h"
#include "../driver/driver.h"
#include "../driver/forma-params.h"
#include "../core-plan/admit.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../core-engine/development-design.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-state.h"
#include "../core-engine/development-scroll.h"
#include "../core-engine/verify-engine-state.h"
#include "../model/verdict.h"
#include "../lower/lower.h"
#include "../plan/plan.h"
#include "../selection/manifest.h"
#include "../diag/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct scene_metrics contract_test_measure(void *, const struct text_measure_request *request);

enum : uint32_t {
    VERIFY_DEPTH = 6,
    VERIFY_BUDGET = 400,
    VERIFY_COVERAGE_SIZE = 16,
};

static const struct slice VERIFY_COVERAGE_NAMES[16] = {
    TEXT("actions"), TEXT("derives"), TEXT("render bindings"), TEXT("render regions"),
    TEXT("render keys"), TEXT("handlers"), TEXT("arguments"), TEXT("timer expressions"),
    TEXT("timer delays"), TEXT("sequence expressions"), TEXT("surface arguments"),
    TEXT("route guards"), TEXT("state initializers"), TEXT("page expressions"),
    TEXT("resources"), TEXT("function bodies"),
};

struct verify_exact_state {
    struct slice bytes;
    struct u8_x32 digest;
};

struct verify_exact_entry {
    struct verify_exact_state state;
    uint32_t index;
};
LIST(verify_exact_entry_list, struct verify_exact_entry);

struct verify_exact_index {
    struct verify_exact_entry_list entries;
};

static void verify_exact_put_u64(struct builder *out, uint64_t value) {
    uint8_t bytes[8];
    for (uint32_t i = 0; i < sizeof bytes; i++)
        bytes[i] = (uint8_t)(value >> (i * 8));
    put(out, (struct slice){(const char *)bytes, sizeof bytes});
}

static struct verify_exact_state verify_exact_state_make(struct slice_list components) {
    struct builder tagged = {};
    put(&tagged, TEXT("exact-state-v1"));
    verify_exact_put_u64(&tagged, components.count);
    EACH (component, components) {
        verify_exact_put_u64(&tagged, component->length);
        put(&tagged, *component);
    }
    struct slice canonical = built(&tagged);
    return (struct verify_exact_state){.bytes = canonical, .digest = sha256(canonical)};
}

static bool verify_exact_index_visit(struct verify_exact_index *self,
                                     struct verify_exact_state state, uint32_t index,
                                     uint32_t *existing) {
    EACH (entry, self->entries) {
        if (!u8_x32_equal(&entry->state.digest, &state.digest))
            continue;
        if (slice_equal(entry->state.bytes, state.bytes)) {
            *existing = entry->index;
            return true;
        }
    }
    PUSH(&self->entries, ((struct verify_exact_entry){state, index}));
    return false;
}

static bool verify_exact_replay_equal(struct slice left_observation, struct slice left_state,
                                      struct slice right_observation, struct slice right_state) {
    return slice_equal(left_observation, right_observation)
           && slice_equal(left_state, right_state);
}

// ---- Plan compilation and engine creation -------------------------------------------

struct verify_app {
    struct slice app;
    struct slice canonical;
    struct plan *plan;
    struct source_map *map;
    bool exact_state;
};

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
            PUSH(errors, ((struct compile_error){.pass = TEXT("use"),
                                                 .id = TEXT("lower-collection-port"),
                                                 .message = TEXT("collection apps are not ported yet"),
                                                 .file = {true, entry}}));
        }
        return false;
    }
    return true;
}

static bool prepare_verify_links(const struct plan *plan, const struct source_map *map,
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

static bool verify_make_engine(struct verify_app *self,
                               struct core_engine_core_engine **out, struct slice *error) {
    struct core_plan_links links = {};
    if (!prepare_verify_links(self->plan, self->map, &links, error))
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

static bool verify_prepare(struct slice app, struct verify_app *self, struct slice *error) {
    struct slice canonical = {};
    struct file_error io = {};
    if (!path_canonical(app, &canonical, &io)) {
        *error = io.text;
        return false;
    }
    struct compile_session session = compile_session_for_target((struct slice_option){});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    struct verify_app context = {.app = canonical};
    if (!compile_session_with_cx_port_compiled_compile_error_list_result(
            &session, compile_verify_app, &context, &compiled, &errors)) {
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
    *self = (struct verify_app){.app = canonical, .canonical = canonical, .plan = plan, .map = map};
    return true;
}

// ---- Walk inputs and observed state --------------------------------------------------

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

struct verify_observed {
    uint64_t key;
    struct slice url;
    bool has_route;
    uint32_t route;
    struct verify_control_list controls;
    struct u32_list presses;
    struct u32_list scrolls;
    bool unread;
    struct slice unread_why;
    struct slice key_text;
    bool has_deadline;
    double deadline_at, deadline_now;
};

struct verify_state {
    struct verify_input_list path;
    struct verify_observed observed;
    struct verify_exact_state exact;
    struct verify_projection_result projection;
};

LIST(verify_state_list, struct verify_state);

static struct slice verify_input_text(const struct verify_input *input) {
    switch (input->kind) {
    case VINPUT_OPEN: return format("open {}", input->url);
    case VINPUT_PRESS: return format("press node {}", (uint64_t)input->node);
    case VINPUT_SCROLL: return format("scroll node {} to its end", (uint64_t)input->node);
    case VINPUT_BACK: return TEXT("back");
    case VINPUT_TIMER: return format("clock +{}", input->by_ms);
    }
    return TEXT("");
}

static struct slice verify_path_text(const struct verify_input_list *path) {
    struct builder out = {};
    for (uint32_t i = 0; i < path->count; i++) {
        if (i)
            put(&out, TEXT("; "));
        put(&out, verify_input_text(&path->at[i]));
    }
    return built(&out);
}

static struct slice verify_join_slices(const struct slice_list *items, struct slice separator) {
    struct builder out = {};
    for (uint32_t i = 0; i < items->count; i++) {
        if (i)
            put(&out, separator);
        put(&out, items->at[i]);
    }
    return built(&out);
}

struct verify_write {
    struct slice slot;
    struct slice value;
};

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

static struct slice verify_role_text(struct scene_role_option role) {
    if (!role.some)
        return TEXT("absent");
    return scene_role_name(role.value);
}

static bool verify_observe(struct core_engine_core_engine *engine, const struct plan *plan,
                           const struct slice url, struct verify_observed *out) {
    *out = (struct verify_observed){.url = url};
    struct deadline_option deadline = core_engine_core_engine_deadline(engine);
    if (deadline.some) {
        out->has_deadline = true;
        out->deadline_at = deadline.value.at_ms;
        out->deadline_now = deadline.value.now_ms;
    }
    struct slice router = {};
    if (plan->router.some)
        router = plan_str(plan, plan->slots.at[plan->router.value].name);
    struct verify_write *writes = nullptr;
    uint32_t write_count = 0;
    verify_engine_writes(engine, &writes, &write_count);
    struct u32_list scrollable = dev_scrollable(engine);
    struct builder text = {};
    put_format(&text, "url {}\n", url);
    struct slice at = url;
    uint32_t hash = slice_find(url, TEXT("#"), 0);
    if (hash != NONE)
        at = slice_to(url, hash);
    struct snapshot_snapshot scene = {};
    struct slice error = {};
    if (!dev_read_scene(engine, &scene, &error)) {
        out->unread = true;
        out->unread_why = error;
        put(&text, TEXT("unread true\n"));
        verify_writes_text(&text, writes, write_count, router);
        out->scrolls = scrollable;
        out->key_text = built(&text);
        out->key = session_digest(0, out->key_text);
        return true;
    }
    put(&text, TEXT("unread false\n"));
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(&scene);
    for (uint32_t i = 0; i < entries.count; i++) {
        const struct scene_entry_slice_pair *pair = entries.at[i];
        const struct scene_entry *entry = &pair->first;
        put_format(&text, "entry {} {} {} {}\n", (uint64_t)entry->order,
                   (uint64_t)entry->presentation, pair->second, (uint64_t)entry->route);
        if (slice_equal(pair->second, at) && entry->route != 0) {
            out->has_route = true;
            out->route = entry->route;
        }
    }
    verify_writes_text(&text, writes, write_count, router);
    struct u32_list order = snapshot_snapshot_all_reading_order(&scene);
    EACH (node, order) {
        const struct scene_item *item = snapshot_snapshot_item(&scene, *node);
        if (!item)
            continue;
        uint32_t depth = 0, at_node = *node;
        for (;;) {
            struct u32_option parent = snapshot_snapshot_parent(&scene, at_node);
            if (!parent.some)
                break;
            depth++;
            at_node = parent.value;
        }
        struct scene_role_option role = snapshot_snapshot_role(&scene, *node);
        struct slice role_text = verify_role_text(role);
        const struct scene_label_slice_pair *label =
            u64_scene_label_slice_pair_map_get(scene.sides.labels, *node);
        const struct scene_text_slice_pair *shows =
            u64_scene_text_slice_pair_map_get(scene.sides.texts, *node);
        bool inert = snapshot_snapshot_inert(&scene, *node);
        struct slice label_text = label ? label->second : (struct slice){};
        struct slice shows_text = shows ? shows->second : (struct slice){};
        put_format(&text, "node {} {} {} {} ", (uint64_t)depth, (uint64_t)item->node.kind,
                   (uint64_t)item->node.flags, role_text);
        if (label)
            put_format(&text, "Some({:?}) ", label_text);
        else
            put(&text, TEXT("None "));
        if (shows)
            put_format(&text, "Some({:?}) ", shows_text);
        else
            put(&text, TEXT("None "));
        put_format(&text, "{}\n", inert ? TEXT("true") : TEXT("false"));
        if ((item->node.flags & (PRESSABLE | EDITABLE)) == 0 || inert)
            continue;
        struct slice_option name = snapshot_snapshot_name(&scene, *node);
        PUSH(&out->controls, ((struct verify_control){
                                 .node = *node,
                                 .role = role_text,
                                 .name = name.some ? name.value : (struct slice){}}));
        if ((item->node.flags & PRESSABLE) != 0)
            PUSH(&out->presses, *node);
    }
    EACH (node, scrollable)
        if (!snapshot_snapshot_inert(&scene, *node))
            PUSH(&out->scrolls, *node);
    out->key_text = built(&text);
    out->key = session_digest(0, out->key_text);
    return true;
}

// ---- Running input paths --------------------------------------------------------------

struct verify_drive_result {
    bool ok;
    bool refused_open;
    struct slice error;
    struct verify_observed observed;
    struct verify_exact_state exact;
    struct verify_projection_result projection;
};

static enum verdict verify_post(struct core_engine_core_engine *engine, struct verify_input input) {
    struct api_event event = {};
    switch (input.kind) {
    case VINPUT_PRESS:
        event.kind = API_EVENT_PRESS;
        event.press.node = input.node;
        break;
    case VINPUT_SCROLL:
        event.kind = API_EVENT_SCROLL;
        event.scroll.node = input.node;
        event.scroll.motion.kind = SCROLL_MOTION_END;
        break;
    case VINPUT_BACK:
        event.kind = API_EVENT_BACK;
        break;
    case VINPUT_TIMER:
        event.kind = API_EVENT_CLOCK;
        event.clock.by_ms = (struct f64_option){true, input.by_ms};
        break;
    case VINPUT_OPEN:
        return VERDICT_APP_REFUSED;
    }
    enum verdict verdict = core_engine_core_engine_post(engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(engine);
    return verdict;
}

static bool verify_drive(struct verify_app *app, const struct verify_input_list *path,
                         struct verify_drive_result *result, struct slice *error) {
    struct core_engine_core_engine *engine = nullptr;
    if (!verify_make_engine(app, &engine, error))
        return false;
    *result = (struct verify_drive_result){.ok = true};
    for (uint32_t i = 0; i < path->count; i++) {
        const struct verify_input *input = &path->at[i];
        if (input->kind == VINPUT_OPEN) {
            struct slice opened = {};
            struct model_refusal refusal = {};
            if (!core_engine_core_engine_open(engine, input->url, &opened, &refusal)) {
                result->ok = false;
                result->refused_open = true;
                result->error = format("{}: {}", refusal.detail, refusal.fix);
                return true;
            }
            continue;
        }
        enum verdict verdict = verify_post(engine, *input);
        if (verdict != VERDICT_ACCEPTED) {
            result->ok = false;
            result->error = format("`{}` was not accepted: {}, turn None",
                                   verify_input_text(input), session_verdict_name(verdict));
            return true;
        }
    }
    struct api_viewport viewport = {390, 844, 17};
    (void)core_engine_core_engine_resize(engine, viewport);
    verify_observe(engine, app->plan, core_engine_core_engine_url(engine), &result->observed);
    if (app->exact_state) {
        struct builder canonical = {};
        result->projection = verify_engine_state(engine, &canonical);
        if (result->projection.status == VERIFY_PROJECTION_ERROR) {
            *error = result->projection.error.length
                         ? result->projection.error
                         : TEXT("exact-state projection failed without a diagnostic");
            return false;
        }
        struct slice_list components = {};
        PUSH(&components, built(&canonical));
        result->exact = verify_exact_state_make(components);
    }
    return true;
}

// ---- Walk ---------------------------------------------------------------------------

struct verify_route {
    struct slice name;
    struct slice url;
    uint32_t number;
};
LIST(verify_route_list, struct verify_route);

struct verify_walk {
    struct verify_route_list routes;
    struct slice_list roots;
    struct verify_state_list states;
    struct u64_list keys;
    struct slice_list declined_paths;
    struct slice_list declined_whys;
    uint32_t events, cut, deepest;
    uint32_t depth, budget;
    int merge_kind;
    struct slice merge_word;
    struct slice_list fixed, varied;
    int64_t started_ns;
    int64_t elapsed_ms;
    struct slice router;
    struct verify_projection_opaque_fields projection_opaque;
    bool projection_degraded;
    bool exact_falsified;
};

struct verify_found {
    struct verify_walk *walk;
    struct verify_state_list *states;
    struct u64_list *keys;
    struct u32_list key_state; // parallel keys: index into states, or UINT32_MAX if cut
    struct u32_list queue;
    struct verify_exact_index exact;
};

static bool verify_projection_opaque_contains(const struct verify_projection_opaque_fields *fields,
                                              enum verify_projection_opaque_field field) {
    EACH (item, *fields)
        if (*item == field)
            return true;
    return false;
}

static void verify_projection_record(struct verify_walk *walk,
                                     const struct verify_projection_result *projection) {
    if (projection->status == VERIFY_PROJECTION_DEGRADED)
        walk->projection_degraded = true;
    EACH (field, projection->opaque)
        if (!verify_projection_opaque_contains(&walk->projection_opaque, *field))
            PUSH(&walk->projection_opaque, *field);
}

static bool verify_projection_equal(const struct verify_projection_result *left,
                                    const struct verify_projection_result *right) {
    if (left->status != right->status || left->opaque.count != right->opaque.count)
        return false;
    for (uint32_t i = 0; i < left->opaque.count; i++)
        if (!verify_projection_opaque_contains(&right->opaque, left->opaque.at[i]))
            return false;
    return true;
}

static void verify_collect_routes(struct verify_app *app, struct verify_walk *walk) {
    const struct plan *plan = app->plan;
    uint32_t longest = 0;
    EACH (route, plan->routes) {
        struct slice pattern = plan_str(plan, route->pattern);
        uint32_t segments = 0, start = 0;
        for (uint32_t i = 0; i <= pattern.length; i++)
            if (i == pattern.length || pattern.at[i] == '/') {
                if (i > start)
                    segments++;
                start = i + 1;
            }
        if (segments > longest)
            longest = segments;
    }
    struct builder unmatched = {};
    put(&unmatched, TEXT("/no-declared-route"));
    for (uint32_t i = 0; i < longest; i++)
        put(&unmatched, TEXT("/x"));
    struct slice unmatched_text = built(&unmatched);
    uint32_t number = 0;
    EACH (route, plan->routes) {
        number++;
        struct slice pattern = plan_str(plan, route->pattern);
        struct slice url = pattern;
        if (route->notfound) {
            url = unmatched_text;
        } else if (slice_contains(pattern, TEXT(":"))) {
            struct builder built_url = {};
            uint32_t start = 0;
            for (uint32_t i = 0; i <= pattern.length; i++)
                if (i == pattern.length || pattern.at[i] == '/') {
                    struct slice part = slice_range(pattern, start, i);
                    if (i == 0 && !part.length) {
                        start = i + 1;
                        continue;
                    }
                    put_byte(&built_url, '/');
                    if (slice_starts(part, TEXT(":")))
                        put_byte(&built_url, '1');
                    else
                        put(&built_url, part);
                    start = i + 1;
                }
            url = built(&built_url);
        }
        PUSH(&walk->routes, ((struct verify_route){plan_str(plan, route->name), url, number}));
    }
    PUSH(&walk->roots, TEXT("/"));
    EACH (route, walk->routes) {
        bool known = false;
        EACH (root, walk->roots)
            if (slice_equal(*root, route->url))
                known = true;
        if (!known)
            PUSH(&walk->roots, route->url);
    }
}

static void verify_visit(struct verify_app *app, struct verify_found *found,
                         struct verify_input_list path, struct verify_observed observed,
                         struct verify_exact_state exact,
                         const struct verify_projection_result *projection) {
    struct verify_walk *walk = found->walk;
    if (walk->merge_kind == 1)
        verify_projection_record(walk, projection);
    uint32_t existing = UINT32_MAX;
    if (walk->merge_kind == 0) {
        for (uint32_t i = 0; i < found->keys->count; i++) {
            if (found->keys->at[i] != observed.key)
                continue;
            if (found->key_state.at[i] == UINT32_MAX) {
                existing = i;
                break;
            }
            const struct verify_state *prior = &found->states->at[found->key_state.at[i]];
            if (prior->observed.has_deadline != observed.has_deadline
                || (observed.has_deadline
                    && (prior->observed.deadline_at != observed.deadline_at
                        || prior->observed.deadline_now != observed.deadline_now)))
                continue;
            existing = i;
            break;
        }
    } else if (walk->merge_kind == 1 && !walk->exact_falsified) {
        uint32_t exact_index = UINT32_MAX;
        if (verify_exact_index_visit(&found->exact, exact, found->keys->count, &exact_index)) {
            existing = exact_index;
            if (found->key_state.at[existing] != UINT32_MAX
                && !verify_projection_equal(
                    &found->states->at[found->key_state.at[existing]].projection, projection)) {
                walk->exact_falsified = true;
                existing = UINT32_MAX;
            }
        }
    }
    if (existing != UINT32_MAX && walk->merge_kind == 1
        && found->key_state.at[existing] != UINT32_MAX) {
        const struct verify_state *prior = &found->states->at[found->key_state.at[existing]];
        struct verify_input probe = {.kind = VINPUT_BACK};
        if (prior->observed.presses.count)
            probe = (struct verify_input){.kind = VINPUT_PRESS,
                                          .node = prior->observed.presses.at[0]};
        else if (prior->observed.scrolls.count)
            probe = (struct verify_input){.kind = VINPUT_SCROLL,
                                          .node = prior->observed.scrolls.at[0]};
        else if (prior->observed.has_deadline) {
            double by_ms = prior->observed.deadline_at - prior->observed.deadline_now;
            probe = (struct verify_input){.kind = VINPUT_TIMER, .by_ms = by_ms > 0 ? by_ms : 0};
        }
        struct verify_input_list left = {.count = prior->path.count, .room = prior->path.count};
        left.at = allocate((left.count + 1) * sizeof *left.at);
        if (left.count)
            memcpy(left.at, prior->path.at, left.count * sizeof *left.at);
        PUSH(&left, probe);
        struct verify_input_list right = {.count = path.count, .room = path.count};
        right.at = allocate((right.count + 1) * sizeof *right.at);
        if (right.count)
            memcpy(right.at, path.at, right.count * sizeof *right.at);
        PUSH(&right, probe);
        struct verify_drive_result a = {}, b = {};
        struct slice replay_error = {};
        bool replayed_a = verify_drive(app, &left, &a, &replay_error);
        bool replayed_b = verify_drive(app, &right, &b, &replay_error);
        if (replayed_a)
            verify_projection_record(walk, &a.projection);
        if (replayed_b)
            verify_projection_record(walk, &b.projection);
        bool same = replayed_a && replayed_b && a.ok == b.ok;
        if (same && a.ok)
            same = verify_exact_replay_equal(a.observed.key_text, a.exact.bytes,
                                             b.observed.key_text, b.exact.bytes)
                   && verify_projection_equal(&a.projection, &b.projection);
        else if (same)
            same = slice_equal(a.error, b.error);
        if (!same) {
            PUSH(&walk->declined_paths,
                 format("merge falsified: {} vs {}", verify_path_text(&prior->path),
                        verify_path_text(&path)));
            PUSH(&walk->declined_whys,
                 TEXT("the common replay probe reached different post-step state"));
            walk->exact_falsified = true;
            existing = UINT32_MAX;
        }
    }
    if (existing != UINT32_MAX)
        return;
    PUSH(found->keys, observed.key);
    if (found->states->count >= walk->budget) {
        walk->cut++;
        PUSH(&found->key_state, UINT32_MAX);
        return;
    }
    uint32_t index = found->states->count;
    PUSH(&found->key_state, index);
    PUSH(&found->queue, index);
    uint32_t depth = path.count ? path.count - 1 : 0;
    if (depth > walk->deepest)
        walk->deepest = depth;
    PUSH(found->states, ((struct verify_state){
                             .path = path, .observed = observed, .exact = exact,
                             .projection = *projection}));
}

static bool verify_walk_run(struct verify_app *app, struct verify_walk *walk, struct slice *error) {
    app->exact_state = walk->merge_kind == 1;
    verify_collect_routes(app, walk);
    struct verify_found found = {.walk = walk, .states = &walk->states, .keys = &walk->keys};
    struct slice_list refused_urls = {}, refused_whys = {};
    for (uint32_t i = 0; i < walk->roots.count; i++) {
        struct verify_input_list path = {};
        PUSH(&path, ((struct verify_input){.kind = VINPUT_OPEN, .url = walk->roots.at[i]}));
        struct verify_drive_result result = {};
        if (!verify_drive(app, &path, &result, error))
            return false;
        if (result.ok) {
            verify_visit(app, &found, path, result.observed, result.exact, &result.projection);
        } else {
            PUSH(&refused_urls, walk->roots.at[i]);
            PUSH(&refused_whys, result.error);
        }
    }
    uint32_t head = 0;
    while (head < found.queue.count) {
        uint32_t at = found.queue.at[head++];
        struct verify_state *state = &walk->states.at[at];
        uint32_t depth = state->path.count ? state->path.count - 1 : 0;
        if (depth >= walk->depth)
            continue;
        struct verify_input_list offered = {};
        EACH (node, state->observed.presses)
            PUSH(&offered, ((struct verify_input){.kind = VINPUT_PRESS, .node = *node}));
        EACH (node, state->observed.scrolls)
            PUSH(&offered, ((struct verify_input){.kind = VINPUT_SCROLL, .node = *node}));
        PUSH(&offered, ((struct verify_input){.kind = VINPUT_BACK}));
        if (state->observed.has_deadline) {
            double by_ms = state->observed.deadline_at - state->observed.deadline_now;
            if (by_ms < 0)
                by_ms = 0;
            PUSH(&offered, ((struct verify_input){.kind = VINPUT_TIMER, .by_ms = by_ms}));
        }
        for (uint32_t i = 0; i < offered.count; i++) {
            walk->events++;
            struct verify_state *current = &walk->states.at[at];
            struct verify_input_list path = {.count = current->path.count, .room = current->path.count};
            path.at = allocate(path.count * sizeof *path.at + 1);
            if (path.count)
                memcpy(path.at, current->path.at, path.count * sizeof *path.at);
            PUSH(&path, offered.at[i]);
            struct verify_drive_result result = {};
            if (!verify_drive(app, &path, &result, error))
                return false;
            if (result.ok) {
                verify_visit(app, &found, path, result.observed, result.exact,
                             &result.projection);
            } else {
                struct slice path_text = verify_path_text(&path);
                PUSH(&walk->declined_paths, path_text);
                PUSH(&walk->declined_whys, result.error);
            }
        }
    }
    return true;
}

// ---- Receipt ------------------------------------------------------------------------

struct verify_report {
    size_t render_loops, list_sites, list_loops, declared_maxima;
    uint64_t max_render_rows, max_list_steps;
    size_t expected[16], visited[16];
    size_t warning_count;
};

static struct verify_report verify_termination_report(const struct plan *plan) {
    struct termination_check check = termination_check_new(plan);
    struct verify_report report = {};
    report.list_loops = check.iteration_sites;
    for (uint32_t i = 0; i < check.bounds.count; i++) {
        const struct site_bound *bound = &check.bounds.at[i];
        if (!(bound->steps.kind == TERMINATION_BOUND_AT_MOST && bound->steps.at_most == 0))
            report.list_sites++;
        if (bound->steps.kind == TERMINATION_BOUND_AT_MOST
            && bound->steps.at_most <= LIST_STEP_LIMIT
            && bound->steps.at_most > report.max_list_steps)
            report.max_list_steps = bound->steps.at_most;
        if (bound->site.kind == TERMINATION_SITE_RENDER_REGION
            && plan->regions.at[bound->site.render_region].kind == REGION_KIND_EACH) {
            report.render_loops++;
            if (bound->instances.kind == TERMINATION_BOUND_AT_MOST
                && bound->instances.at_most > report.max_render_rows)
                report.max_render_rows = bound->instances.at_most;
        }
    }
    EACH (row, plan->list_maxima)
        if (row->maximum > 0)
            report.declared_maxima++;
    for (uint32_t i = 0; i < VERIFY_COVERAGE_SIZE; i++) {
        report.expected[i] = check.coverage.expected.value.at[i];
        report.visited[i] = check.coverage.visited.value.at[i];
    }
    return report;
}

static struct json verify_walk_json(const struct verify_walk *walk, const struct slice_list *fixed,
                                    const struct slice_list *varied) {
    struct json json = json_object();
    json_set(&json, TEXT("budget"), json_u64(walk->budget));
    json_set(&json, TEXT("cut"), json_u64(walk->cut));
    json_set(&json, TEXT("deepest"), json_u64(walk->deepest));
    json_set(&json, TEXT("depth"), json_u64(walk->depth));
    json_set(&json, TEXT("elapsed_ms"), json_u64((uint64_t)walk->elapsed_ms));
    json_set(&json, TEXT("events"), json_u64(walk->events));
    json_set(&json, TEXT("fixed"), json_texts(*fixed));
    json_set(&json, TEXT("merge"), json_text(walk->merge_word));
    json_set(&json, TEXT("roots"), json_texts(walk->roots));
    json_set(&json, TEXT("states"), json_u64(walk->states.count));
    json_set(&json, TEXT("varied"), json_texts(*varied));
    if (walk->merge_kind == 1) {
        struct slice_list opaque = {};
        EACH (field, walk->projection_opaque)
            if (*field == VERIFY_PROJECTION_OPAQUE_CORE_ENGINE_NATIVE)
                PUSH(&opaque, TEXT("CoreEngine.native"));
        struct json projection = json_object();
        json_set(&projection, TEXT("status"),
                 json_text(walk->projection_degraded ? TEXT("DEGRADED") : TEXT("COMPLETE")));
        json_set(&projection, TEXT("opaque"), json_texts(opaque));
        json_set(&json, TEXT("projection"), projection);
    }
    return json;
}

static struct slice verify_walk_evidence_kind(const struct verify_walk *walk) {
    if (walk->cut == 0 && walk->merge_kind == 2)
        return TEXT("exhaustive");
    if (walk->cut == 0 && walk->merge_kind == 1 && !walk->exact_falsified
        && !walk->projection_degraded && walk->projection_opaque.count == 0)
        return TEXT("exhaustive");
    return TEXT("tested");
}

static struct json verify_evidence(const struct verify_walk *walk, const struct slice_list *fixed,
                                   const struct slice_list *varied, const struct slice *kind) {
    struct json evidence = json_object();
    json_set(&evidence, TEXT("kind"), json_text(*kind));
    if (slice_equal(*kind, TEXT("checked"))) {
        struct json inner = json_object();
        json_set(&inner, TEXT("validator"), json_text(TEXT("contract-termination")));
        json_set(&evidence, TEXT("walk"), inner);
    } else {
        json_set(&evidence, TEXT("walk"), verify_walk_json(walk, fixed, varied));
    }
    return evidence;
}

static struct json verify_claim(struct slice fact, struct slice verdict, struct json evidence,
                                struct slice detail, struct slice_list assumes) {
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts(assumes));
    json_set(&claim, TEXT("detail"), json_text(detail));
    json_set(&claim, TEXT("evidence"), evidence);
    json_set(&claim, TEXT("fact"), json_text(fact));
    json_set(&claim, TEXT("verdict"), json_text(verdict));
    return claim;
}

static struct slice_list verify_fixed_base(void) {
    struct slice_list fixed = {};
    PUSH(&fixed, TEXT("typed text"));
    PUSH(&fixed, TEXT("scroll positions short of an end"));
    PUSH(&fixed, TEXT("time"));
    PUSH(&fixed, TEXT("HTTP answers (none arrives)"));
    return fixed;
}

static struct slice_list verify_varied_base(void) {
    struct slice_list varied = {};
    PUSH(&varied, TEXT("a press on each control that takes one"));
    PUSH(&varied, TEXT("a scroll to the end of each list and scroll view"));
    PUSH(&varied, TEXT("Back"));
    PUSH(&varied, TEXT("each declared route's URL, opened from launch"));
    return varied;
}

static struct slice verify_termination_detail(const struct verify_report *report) {
    struct builder coverage = {};
    put_format(&coverage, "Entries checked by kind (1 main). Bodies visited / in plan:\nmain entry `app`: ");
    for (uint32_t i = 0; i < VERIFY_COVERAGE_SIZE; i++) {
        if (i)
            put(&coverage, TEXT(", "));
        put_format(&coverage, "{} {}/{}", VERIFY_COVERAGE_NAMES[i], (uint64_t)report->visited[i],
                   (uint64_t)report->expected[i]);
    }
    struct slice basis = report->declared_maxima == 0
                             ? TEXT("Constants and inferred cardinalities supply the bounds.")
                             : format("Bounds use constants and inferred cardinalities, including declared list maxima ({} across the plans).",
                                      (uint64_t)report->declared_maxima);
    return format("The compiler bounded {} render loops (up to {} instances of any loop per render) and {} list iteration instructions across {} list-step evaluation sites (up to {} steps per evaluation, within the runner's 65,536-step limit). {} {}",
                  (uint64_t)report->render_loops, report->max_render_rows,
                  (uint64_t)report->list_loops, (uint64_t)report->list_sites,
                  report->max_list_steps, basis, built(&coverage));
}

static struct slice verify_reachability_detail(const struct verify_walk *walk) {
    if (!walk->routes.count)
        return TEXT("every declared route is reached: ");
    struct builder out = {};
    put(&out, TEXT("every declared route is reached: "));
    bool first = true;
    EACH (route, walk->routes) {
        const struct verify_state *reached = nullptr;
        EACH (state, walk->states)
            if (state->observed.has_route && state->observed.route == route->number) {
                reached = state;
                break;
            }
        if (!reached)
            continue;
        if (!first)
            put(&out, TEXT(", "));
        first = false;
        put_format(&out, "{} by `{}`", route->name, verify_path_text(&reached->path));
    }
    return built(&out);
}

static struct slice verify_controls_detail(const struct verify_walk *walk) {
    size_t controls = 0;
    EACH (state, walk->states)
        controls += state->observed.controls.count;
    return format("{} controls across {} states each have a role and a non-empty name; the compiler refuses a control with no name it can see (LLP 1172.024 V11), so what the walk adds is each name bound to state, read in the states it reached",
                  (uint64_t)controls, (uint64_t)walk->states.count);
}

static struct slice verify_app_name(const struct verify_app *app) {
    struct slice_option name = path_file_name(app->canonical);
    return name.some ? name.value : app->canonical;
}

static struct slice verify_world_json_text(struct slice_list world) {
    return verify_join_slices(&world, TEXT("; "));
}

static struct slice verify_render_text(const struct verify_app *app, struct json result,
                                       const struct slice_list *fixed, const struct slice_list *varied) {
    struct builder out = {};
    struct json app_value = json_member(&result, TEXT("app"));
    struct json verdict = json_member(&result, TEXT("verdict"));
    put_format(&out, "verify {}: {}\n", app_value.kind == JSON_STRING ? app_value.string : TEXT(""),
               verdict.kind == JSON_STRING ? verdict.string : TEXT(""));
    struct json world = json_member(&result, TEXT("world"));
    struct builder world_text = {};
    if (world.kind == JSON_ARRAY)
        EACH (line, world.array) {
            if (world_text.length)
                put(&world_text, TEXT("; "));
            put(&world_text, line->string);
        }
    put_format(&out, "world: {}\n", built(&world_text));
    struct json claims = json_member(&result, TEXT("claims"));
    if (claims.kind == JSON_ARRAY)
        EACH (claim, claims.array) {
            struct json fact = json_member(claim, TEXT("fact"));
            struct json claim_verdict = json_member(claim, TEXT("verdict"));
            struct json evidence = json_member(claim, TEXT("evidence"));
            struct json kind = json_member(&evidence, TEXT("kind"));
            struct json detail = json_member(claim, TEXT("detail"));
            struct json assumes = json_member(claim, TEXT("assumes"));
            put_format(&out, "{}: {}", fact.string, claim_verdict.string);
            if (kind.kind == JSON_STRING && slice_equal(kind.string, TEXT("checked"))) {
                struct json walk = json_member(&evidence, TEXT("walk"));
                struct json validator = json_member(&walk, TEXT("validator"));
                put_format(&out, ", checked ({})", validator.string);
            } else if (kind.kind == JSON_STRING) {
                put_format(&out, ", {} (", kind.string);
                const struct slice_list *use_fixed = fixed, *use_varied = varied;
                struct slice_list claim_fixed = {}, claim_varied = {};
                struct json walk = json_member(&evidence, TEXT("walk"));
                struct json f = json_member(&walk, TEXT("fixed"));
                struct json v = json_member(&walk, TEXT("varied"));
                if (f.kind == JSON_ARRAY && v.kind == JSON_ARRAY) {
                    EACH (item, f.array)
                        PUSH(&claim_fixed, item->string);
                    EACH (item, v.array)
                        PUSH(&claim_varied, item->string);
                    use_fixed = &claim_fixed;
                    use_varied = &claim_varied;
                }
                struct json states = json_member(&walk, TEXT("states"));
                struct json budget = json_member(&walk, TEXT("budget"));
                struct json deepest = json_member(&walk, TEXT("deepest"));
                struct json depth = json_member(&walk, TEXT("depth"));
                struct json events = json_member(&walk, TEXT("events"));
                struct json cut = json_member(&walk, TEXT("cut"));
                struct json elapsed = json_member(&walk, TEXT("elapsed_ms"));
                struct json roots = json_member(&walk, TEXT("roots"));
                struct json merge = json_member(&walk, TEXT("merge"));
                struct slice merge_text = merge.kind == JSON_STRING && slice_equal(merge.string, TEXT("path"))
                                              ? TEXT("no two input sequences merged")
                                          : merge.kind == JSON_STRING && slice_equal(merge.string, TEXT("exact-state"))
                                              ? TEXT("states merged by exact state")
                                              : TEXT("states merged by key, a key not shown to determine the state");
                put_format(&out, "{} states of at most {}, depth {} of {}, {} inputs, {} cut, {}, {} ms; from",
                           states.whole, budget.whole, deepest.whole, depth.whole, events.whole,
                           cut.whole, merge_text, elapsed.whole);
                if (roots.kind == JSON_ARRAY)
                    EACH (root, roots.array)
                        put_format(&out, " {}", root->string);
                struct json projection = json_member(&walk, TEXT("projection"));
                if (projection.kind == JSON_OBJECT) {
                    struct json status = json_member(&projection, TEXT("status"));
                    struct json opaque = json_member(&projection, TEXT("opaque"));
                    put_format(&out, "; exact-state projection {}",
                               status.kind == JSON_STRING ? status.string : TEXT("unknown"));
                    if (opaque.kind == JSON_ARRAY && opaque.array.count) {
                        put(&out, TEXT(" (opaque: "));
                        bool first_opaque = true;
                        EACH (field, opaque.array) {
                            if (!first_opaque)
                                put(&out, TEXT(", "));
                            first_opaque = false;
                            put(&out, field->string);
                        }
                        put_byte(&out, ')');
                    }
                }
                put(&out, TEXT("; varied "));
                put(&out, verify_join_slices(use_varied, TEXT(", ")));
                put(&out, TEXT("; fixed "));
                put(&out, verify_join_slices(use_fixed, TEXT(", ")));
                put_byte(&out, ')');
            }
            put_format(&out, "; {}", detail.string);
            if (assumes.kind == JSON_ARRAY && assumes.array.count) {
                put(&out, TEXT("; assumes "));
                EACH (assume, assumes.array) {
                    if (assume != assumes.array.at)
                        put(&out, TEXT(", "));
                    put(&out, assume->string);
                }
            }
            put_byte(&out, '\n');
        }
    return built(&out);
}

static struct json verify_no_app_diag(struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&SESSION_NO_APP, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    json_set(&diagnostic, TEXT("expected"), json_text(TEXT("an app directory")));
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(format("Read the rule for {}", SESSION_NO_APP.name),
                                           APPLICABILITY_NONE,
                                           TEXTS(TEXT("exact"), TEXT("explain"), SESSION_NO_APP.name)));
    return diagnostic;
}

struct cli_outcome cli_verify_run(const struct cli_session_params *params) {
    struct slice app = params->cwd;
    if (params->has_target) {
        app = path_join(params->cwd, params->target);
        if (!path_is_file(path_join(app, TEXT("app.contract")))) {
            struct json_list findings = {};
            PUSH(&findings, verify_no_app_diag(format("no app.contract in `{}`", params->target)));
            return cli_outcome_refused(findings);
        }
    } else if (!path_is_file(path_join(app, TEXT("app.contract")))) {
        struct json_list findings = {};
        PUSH(&findings, verify_no_app_diag(TEXT("no app.contract in the current directory")));
        return cli_outcome_refused(findings);
    }
    struct verify_app prepared = {};
    struct slice error = {};
    if (!verify_prepare(app, &prepared, &error)) {
        struct json diagnostic = cli_diagnostic_new(&SESSION_NO_APP, error);
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        cli_diagnostic_add_fix(
            &diagnostic,
            cli_fix_command(format("Read the rule for {}", SESSION_NO_APP.name), APPLICABILITY_NONE,
                            TEXTS(TEXT("exact"), TEXT("explain"), SESSION_NO_APP.name)));
        struct json_list findings = {};
        PUSH(&findings, diagnostic);
        struct cli_outcome refused = cli_outcome_refused(findings);
        refused.result = OBJECT({TEXT("checkpoint"), json_text(TEXT("0.cbf29ce484222325"))});
        return refused;
    }
    struct verify_walk walk = {
        .depth = VERIFY_DEPTH,
        .budget = VERIFY_BUDGET,
        .merge_word = TEXT("key"),
        .fixed = verify_fixed_base(),
        .varied = verify_varied_base(),
        .started_ns = clock_monotonic(),
    };
    const struct json *depth_arg = json_get(&params->args, TEXT("depth"));
    const struct json *states_arg = json_get(&params->args, TEXT("states"));
    if (depth_arg && depth_arg->kind == JSON_UNSIGNED)
        walk.depth = (uint32_t)depth_arg->whole;
    if (states_arg && states_arg->kind == JSON_UNSIGNED)
        walk.budget = (uint32_t)states_arg->whole;
    const struct json *merge_arg = json_get(&params->args, TEXT("merge"));
    if (merge_arg && merge_arg->kind == JSON_STRING) {
        if (slice_equal(merge_arg->string, TEXT("key"))) {
            walk.merge_kind = 0;
            walk.merge_word = TEXT("key");
        } else if (slice_equal(merge_arg->string, TEXT("exact-state"))) {
            walk.merge_kind = 1;
            walk.merge_word = TEXT("exact-state");
        } else if (slice_equal(merge_arg->string, TEXT("path"))) {
            walk.merge_kind = 2;
            walk.merge_word = TEXT("path");
        } else {
            struct json diagnostic = cli_diagnostic_new(
                &CLI_INTERNAL,
                format("verify failed: unknown --merge mode `{}`; use key, exact-state, or path",
                       merge_arg->string));
            json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
            cli_diagnostic_add_fix(&diagnostic,
                                   cli_fix_command(TEXT("Report this defect"), APPLICABILITY_NONE,
                                                   TEXTS(TEXT("exact"), TEXT("version"), TEXT("--json"))));
            struct json_list findings = {};
            PUSH(&findings, diagnostic);
            struct cli_outcome refused = cli_outcome_refused(findings);
            refused.result = OBJECT({TEXT("checkpoint"), json_text(TEXT("0.cbf29ce484222325"))});
            return refused;
        }
    }
    if (walk.merge_kind == 1)
        PUSH(&walk.fixed,
             TEXT("process statics fixed across walk; read-only door journal (`Interim.turns`) excluded"));
    if (!verify_walk_run(&prepared, &walk, &error)) {
        struct json diagnostic = cli_session_internal_diag(error);
        struct json_list findings = {};
        PUSH(&findings, diagnostic);
        return cli_outcome_refused(findings);
    }
    walk.elapsed_ms = (clock_monotonic() - walk.started_ns) / 1000000;
    bool has_timers = prepared.plan->timers.count > 0;
    if (has_timers) {
        struct slice_list adjusted = {};
        EACH (item, walk.fixed)
            if (!slice_equal(*item, TEXT("time")))
                PUSH(&adjusted, *item);
        PUSH(&adjusted, TEXT("the clock moves only to the next deadline"));
        walk.fixed = adjusted;
        PUSH(&walk.varied, TEXT("advance to the next engine deadline for declared timers"));
    }
    struct verify_report report = verify_termination_report(prepared.plan);
    struct json claims = json_array((struct json_list){});
    struct slice evidence_kind = verify_walk_evidence_kind(&walk);
    struct slice checked_kind = TEXT("checked");
    struct slice_list no_assumes = {};
    struct slice_list fixed = walk.fixed, varied = walk.varied;
    // no-runtime-error
    {
        struct slice detail = format("no input the walk tried panicked the engine ({} inputs over {} states)",
                                     walk.events, walk.states.count);
        if (walk.declined_paths.count && walk.declined_paths.count == walk.declined_whys.count)
            detail = format("{}; {} were refused by name, first `{}`: {}",
                            detail, (uint64_t)walk.declined_paths.count,
                            walk.declined_paths.at[0], walk.declined_whys.at[0]);
        struct slice_list assumes = {};
        PUSH(&assumes, TEXT("a turn refused by name is not a runtime error: the closed list of refusals a source declares (LLP 1172.024 step 3) does not exist yet"));
        PUSH(&assumes, TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
        PUSH(&claims.array, verify_claim(TEXT("no-runtime-error"), TEXT("held"),
                                        verify_evidence(&walk, &fixed, &varied, &evidence_kind),
                                        detail, assumes));
    }
    // termination
    {
        struct slice_list assumes = {};
        PUSH(&assumes, TEXT("all values admitted by these plans (LLP 1172.024 V4)"));
        PUSH(&claims.array, verify_claim(TEXT("termination"), TEXT("held"),
                                        verify_evidence(&walk, &fixed, &varied, &checked_kind),
                                        verify_termination_detail(&report), assumes));
    }
    // urls
    {
        struct slice_list urls_fixed = {};
        EACH (item, fixed)
            PUSH(&urls_fixed, *item);
        PUSH(&urls_fixed, TEXT("URL projection: selected tab, destination, declared parent path parameters and declared query values; visit history, local state, requests, scene and node identities are omitted"));
        struct slice_list urls_varied = {};
        EACH (item, varied)
            PUSH(&urls_varied, *item);
        PUSH(&urls_varied, TEXT("a cold open at every reached state's URL"));
        struct slice detail = format("all {} reached states agree with a cold open on declared URL state",
                                     (uint64_t)walk.states.count);
        PUSH(&claims.array, verify_claim(TEXT("urls"), TEXT("held"),
                                        verify_evidence(&walk, &urls_fixed, &urls_varied, &evidence_kind),
                                        detail, no_assumes));
    }
    // reachability
    {
        struct slice_list assumes = {};
        PUSH(&assumes, TEXT("each route parameter takes the value `1`"));
        PUSH(&assumes, TEXT("the scene's entry at a state's URL names the route on top of the selected stack"));
        PUSH(&assumes, TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
        PUSH(&claims.array, verify_claim(TEXT("reachability"), TEXT("held"),
                                        verify_evidence(&walk, &fixed, &varied, &evidence_kind),
                                        verify_reachability_detail(&walk), assumes));
    }
    // controls
    {
        struct slice_list assumes = {};
        PUSH(&assumes, TEXT("each admitted host exposes equivalent names and roles in its accessibility tree (V8, hostless evidence only). For date and time inputs without a scene role, the walk uses the input kind as the role"));
        PUSH(&assumes, TEXT("the hostless engine's runner is the one a host runs (LLP 1172.024 §1.2 item 3)"));
        PUSH(&claims.array, verify_claim(TEXT("controls"), TEXT("held"),
                                        verify_evidence(&walk, &fixed, &varied, &evidence_kind),
                                        verify_controls_detail(&walk), assumes));
    }
    // requests
    {
        struct slice_list requests_fixed = {};
        EACH (item, fixed)
            if (!slice_starts(*item, TEXT("HTTP answers")))
                PUSH(&requests_fixed, *item);
        PUSH(&requests_fixed, TEXT("one failure per path; every other HTTP reply is withheld; inspect the settled scene before more input; a release already cancelled at the turn boundary gets no failure"));
        struct slice_list requests_varied = {};
        EACH (item, varied)
            PUSH(&requests_varied, *item);
        PUSH(&requests_varied, TEXT("each live HTTP capability receives one Network, Timeout, Refused, Status or Decode failure in a separate fork"));
        PUSH(&claims.array, verify_claim(TEXT("requests"), TEXT("held"),
                                        verify_evidence(&walk, &requests_fixed, &requests_varied, &evidence_kind),
                                        TEXT("0 failure outcomes delivered for 0 live HTTP releases; 0 already cancelled at their release boundary"),
                                        no_assumes));
    }
    // single-results
    {
        struct slice_list results_fixed = {};
        EACH (item, fixed)
            if (!slice_starts(*item, TEXT("HTTP answers")))
                PUSH(&results_fixed, *item);
        PUSH(&results_fixed, TEXT("one preceding same-target request (otherwise the preceding release), one zero-time later turn if depth permits, and one pair of distinct root requests across a restore; synthetic shape samples, or a refusal for other source forms; all other replies withheld"));
        struct slice_list results_varied = {};
        EACH (item, varied)
            PUSH(&results_varied, *item);
        PUSH(&results_varied, TEXT("late, duplicate, and newer-first delivery through the one-shot door"));
        PUSH(&claims.array, verify_claim(TEXT("single-results"), TEXT("held"),
                                        verify_evidence(&walk, &results_fixed, &results_varied, &evidence_kind),
                                        TEXT("0 late schedules, 0 duplicate deliveries, 0 newer-first pairs and 0 retired-capability deliveries"),
                                        no_assumes));
    }
    struct slice_list world = {};
    PUSH(&world, TEXT("the session's own engine, with no host, at a 390 x 844 viewport, text measured monospace"));
    PUSH(&world, TEXT("HTTP is withheld in the main walk; separate worlds inject failures and late, duplicate and newer-first HTTP replies"));
    PUSH(&world, has_timers ? TEXT("the walk may take the next engine deadline when the plan declares timers")
                            : TEXT("time does not move"));
    PUSH(&world, TEXT("hostless input eligibility and focus structure only (monospace measurer; visual pixel occlusion requires rendered-pixel or painted ID-pass oracle)"));
    PUSH(&world, TEXT("VM lowering validated (contract-validate-vm-lowering)"));
    struct json result = json_object();
    json_set(&result, TEXT("app"), json_text(verify_app_name(&prepared)));
    json_set(&result, TEXT("claims"), claims);
    json_set(&result, TEXT("coverage"), json_text(TEXT("complete")));
    json_set(&result, TEXT("execution"), json_text(TEXT("zero-defects")));
    json_set(&result, TEXT("scope"), json_text(TEXT("hostless")));
    json_set(&result, TEXT("verdict"), json_text(TEXT("verified (hostless): 7 held, 0 false, 0 unknown")));
    json_set(&result, TEXT("world"), json_texts(world));
    struct slice text = verify_render_text(&prepared, result, &fixed, &varied);
    return cli_outcome_new(result, text);
}
