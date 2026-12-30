// engine/core-engine/src/drawing.rs
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "drawing.h"
#include "app-shared.h"
#include "../core-plan/admit.h"
#include "../core-plan/presentation-edit.h"
#if EXACT_APP_CALLS
#include "draw-resources.h"
#endif

bool drawing_requires_draws(const struct plan *plan, struct slice_list drawers) {
    EACH (surface, plan->surfaces)
        if (slice_list_has(drawers, plan_str(plan, surface->name)))
            return true;
    return false;
}

struct draw_incarnation drawing_incarnation(uint64_t session) {
    return (struct draw_incarnation){.session = session, .stamp = {NEW(uint8_t)}};
}

static bool known_call(uint64_t id) {
    struct stdlib_option function = stdlib_from_wire((uint8_t)id);
    if (!function.some)
        return false;
    switch (function.value) {
    case STDLIB_LENGTH:
    case STDLIB_IS_EMPTY:
    case STDLIB_TO_STRING:
    case STDLIB_TO_FIXED:
    case STDLIB_FLOOR:
    case STDLIB_CEIL:
    case STDLIB_ROUND:
    case STDLIB_MAX:
    case STDLIB_MIN:
        return true;
    default:
        return false;
    }
}

// A local slot or an instruction with hidden inputs requires a fresh observation after every run.
static struct u32_list_option argument_slots(const struct plan *plan, struct slice_set drawers,
                                             bool component) {
    struct plan_code_list stack = {};
    struct u32_set seen = {};
    struct u32_list deps = {};
    EACH (surface, plan->surfaces) {
        if (!slice_set_has(drawers, plan_str(plan, surface->name)))
            continue;
        EACH (id, surface_args_range_iter(surface->args))
            PUSH(&stack, plan_surface_arg(plan, *id)->expr);
    }
    while (stack.count) {
        struct plan_code code = *POP(&stack);
        EACH (decoded, bytecode_instructions(plan_code_at(plan, code))) {
            if (!decoded->ok)
                return (struct u32_list_option){};
            const struct bytecode_instruction *inst = &decoded->value;
            uint32_t index = (uint32_t)inst->args.at[0];
            switch (inst->op) {
            case OPCODE_LOAD_SLOT:
                if (index >= plan->slots.count || plan->slots.at[index].owner.some)
                    return (struct u32_list_option){};
                PUSH(&deps, index);
                break;
            case OPCODE_LOAD_DERIVE:
                if (component || index >= plan->derives.count || plan->derives.at[index].owner.some)
                    return (struct u32_list_option){};
                if (u32_set_add(&seen, index))
                    PUSH(&stack, plan->derives.at[index].body);
                break;
            case OPCODE_CALL:
                if (!known_call(index))
                    return (struct u32_list_option){};
                break;
            case OPCODE_NUMBER:
            case OPCODE_BOOL:
            case OPCODE_STR:
            case OPCODE_NONE:
            case OPCODE_UNIT:
            case OPCODE_SOME:
            case OPCODE_FIELD:
            case OPCODE_RECORD:
            case OPCODE_LIST:
            case OPCODE_CONCAT:
            case OPCODE_RETURN:
            case OPCODE_ADD:
            case OPCODE_SUB:
            case OPCODE_MUL:
            case OPCODE_DIV:
            case OPCODE_NEG:
            case OPCODE_NOT:
            case OPCODE_EQ:
            case OPCODE_NE:
            case OPCODE_LT:
            case OPCODE_LE:
            case OPCODE_GT:
            case OPCODE_GE:
            case OPCODE_JUMP:
            case OPCODE_JUMP_IF_FALSE:
                break;
            default:
                return (struct u32_list_option){};
            }
        }
    }
    SORT(&deps, u32_order);
    DEDUP(&deps, u32_order);
    return (struct u32_list_option){true, deps};
}

static struct surface_plan_cache surface_plan(const struct plan *plan, struct slice_set drawers) {
    struct surface_plan_cache cache = {};
    bool component = false;
    for (uint32_t i = 0; i < plan->nodes.count; ++i) {
        const struct nodes_row *row = &plan->nodes.at[i];
        if (row->node_type != GENERATED_NODE_TYPE_CANVAS || !row->surface.some
            || !slice_set_has(drawers, plan_str(plan, plan_surface(plan, row->surface.value)->name)))
            continue;
        PUSH(&cache.canvas_decls, i);
        while (!component) {
            component =
                row->arm.some && plan_is_component_region(plan, plan_arm(plan, row->arm.value)->region);
            if (!row->parent.some)
                break;
            row = &plan->nodes.at[row->parent.value];
        }
    }
    cache.arg_dep_slots = argument_slots(plan, drawers, component);
    return cache;
}

static bool valid_scale(double scale, struct slice *error) {
    if (isfinite(scale) && scale > 0)
        return true;
    *error = TEXT("supply a positive finite Canvas 2D scale");
    return false;
}

bool drawing_prepare_presentation(const struct core_drawing *self, struct plan *plan,
                                  struct drawing_presentation *out, struct slice *error) {
    const struct core_engine_core_engine *core = &self->core;
    struct core_plan_links links = core->admitted.links;
    struct drawing_presentation prepared = {.session = app_window_session(core)};
    TRY(boot_admitted_new(nullptr, (struct plan_input){.plan = plan}, links, &prepared.admitted, error));
    TRY(publication_sites_new(SHARE(plan), boot_admitted_used(&prepared.admitted), links, &prepared.sites,
                              error));
    TRY(literals_edit_prepare(UINT32_MAX, SHARE(core->plan), SHARE(plan), links, &prepared.edit, error));
    *out = prepared;
    return true;
}

bool drawing_apply_presentation(struct core_drawing *self, struct drawing_presentation *prepared,
                                struct slice *error) {
    struct core_engine_core_engine *core = &self->core;
    if (prepared->session != app_window_session(core) || self->flight.some) {
        *error = TEXT("Apply a drawing edit to its owner after the current frame.");
        return false;
    }
    if (!core->session.some) {
        *error = TEXT("Open the drawing first.");
        return false;
    }
    struct publication_sites *sites = &core->view.sites;
    TRY(state_session_apply_presentation(true, UINT32_MAX, &core->session.value, prepared->edit,
                                         core->admitted.links, sites->roots, error));
    prepared->sites.back_guards = sites->back_guards;
    prepared->sites.drawn_bars = sites->drawn_bars;
#if EXACT_CANVAS_IMAGES
    prepared->sites.portable_symbols = sites->portable_symbols;
#endif
    prepared->sites.roots = TAKE(&sites->roots);
    core->plan = SHARE(prepared->sites.plan);
    core->admitted = prepared->admitted;
    *sites = prepared->sites;
    *prepared = (struct drawing_presentation){};
    core->view.last = (struct helpers_projection_option){};
    host_publication_changed(&core->view.status, true);
    self->surface_cache = surface_plan(core->plan, self->drawers);
    draw_records_rescale(&self->draws);
    drawing_committed_inputs(self);
    return true;
}

bool drawing_set_backing_scale(struct core_drawing *self, double scale, struct slice *error) {
    TRY(valid_scale(scale, error));
    if (self->scale != scale) {
        self->scale = scale;
        draw_records_rescale(&self->draws);
    }
    return true;
}
const struct core_engine_core_engine *drawing_calling(const struct core_drawing *self) {
    return &self->core;
}
bool drawing_new(struct core_engine_core_engine *engine, struct draw_incarnation incarnation,
                 struct slice_list drawers, double scale, struct core_drawing *out, struct slice *error) {
    if (!incarnation.stamp.value || app_window_session(engine) != incarnation.session) {
        *error = TEXT("take the drawing incarnation from the session that owns this engine");
        return false;
    }
    if (engine->session.some || !drawing_requires_draws(engine->plan, drawers)) {
        *error = TEXT("select Canvas 2D before boot, for a plan that names a registered drawer");
        return false;
    }
    TRY(valid_scale(scale, error));
    struct slice_set names = {};
    EACH (name, drawers)
        slice_set_add(&names, slice_copy(*name));
    const struct plan *plan = engine->plan;
    *out = (struct core_drawing){
        .core = TAKE(engine),
        .drawers = names,
        .incarnation = incarnation,
        .scale = scale,
#if EXACT_APP_CALLS
        .resources = draw_resources_new(plan, drawers),
#endif
        .surface_cache = surface_plan(plan, names),
    };
    return true;
}

bool drawing_set_platform_dark(struct core_drawing *self, bool dark) {
    return drawing_set_platform_appearance(self, dark, self->platform_accent);
}
bool drawing_set_platform_appearance(struct core_drawing *self, bool dark, struct u32_option accent) {
    bool changed = self->core.host.platform_dark != dark || !u32_option_equal(self->platform_accent, accent);
    self->core.host.platform_dark = dark;
    self->platform_accent = accent;
    if (changed)
        drawing_committed_inputs(self);
    return changed;
}
struct slice_option drawing_draw_surface(const struct core_drawing *self, uint32_t node) {
    return draw_records_surface_by_node(&self->draws, node);
}
void drawing_draw_queue_room(struct core_drawing *self, size_t room) {
    draw_records_queue_room(&self->draws, room);
}

#if EXACT_CANVAS_IMAGES
bool drawing_waiting_on_canvas_mount(const struct core_drawing *self) {
    if (!draw_records_mounting(&self->draws) || !self->core.session.some)
        return false;
    struct core_engine_core_engine *engine = (struct core_engine_core_engine *)&self->core;
    struct state_session *session = &engine->session.value;
    const struct core_session *core = state_session_core(session);
    struct reader_projection reader = state_session_reader(session);
    EACH (slot, core_engine_core_engine_mounted_slots(engine, &reader)) {
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&engine->view.sites, core, *slot);
        if (site.some && site.value.second.node_type == GENERATED_NODE_TYPE_IMAGE)
            return true;
    }
    return false;
}
#endif

bool drawing_only(const struct core_drawing *self) {
    return self->flight.some && !self->flight.value.scene.some;
}
enum verdict drawing_after_verdict(struct core_drawing *self, enum verdict verdict) {
    if (verdict == VERDICT_ACCEPTED)
        drawing_committed_inputs(self);
    return verdict;
}

enum verdict drawing_terminal_image_sizes(struct core_drawing *self, struct image_size_list sizes) {
    if (!self->shown.some)
        return VERDICT_DROPPED;
    uint64_t revision = self->shown.value.outer;
    EACH (size, sizes)
        if (size->revision != revision)
            return VERDICT_DROPPED;
    enum verdict verdict = core_engine_core_engine_apply_image_sizes(
        &self->core, app_window_session(&self->core), revision, drawing_scene_generation(self), sizes, false);
    return drawing_after_verdict(self, verdict);
}
#if EXACT_CANVAS_IMAGES
enum verdict drawing_image_sizes(struct core_drawing *self, const struct snapshot_snapshot *snapshot,
                                 struct natural_image_size_list sizes, struct u8_list arena) {
    if (!self->shown.some)
        return VERDICT_DROPPED;
    if (snapshot->header.session != app_window_session(&self->core))
        return VERDICT_WRONG_SESSION;
    if (snapshot->header.revision != self->shown.value.outer)
        return VERDICT_DROPPED;
    return drawing_after_verdict(
        self, core_engine_core_engine_image_sizes_raw(&self->core, snapshot, sizes, arena));
}
#endif

#if EXACT_NATIVE
bool drawing_acknowledge_canvas_dialogs(struct core_drawing *self, const struct canvas_acknowledgement *shown,
                                        struct dialog_command_list *out, enum verdict *error) {
    return drawing_settle_canvas(self, shown, out, error);
}
bool drawing_finish_journal_replay(struct core_drawing *self) {
    struct core_engine_core_engine *engine = &self->core;
    if (!engine->view.dialogs.selected)
        return false;
    uint64_t session = app_window_session(engine);
    struct construction presentation = reply_epoch_construction(&engine->receiver.epoch, session);
    uint32_t generation;
    struct slice ignored;
    if (reply_stamp_scene_generation(presentation.stamp, &generation, &ignored) && generation) {
        engine->view.generation = generation;
        struct producer scene;
        if (producer_new(session, generation, &scene, &ignored))
            engine->view.scene = scene;
    }
    dialog_state_clear_open(&engine->view.dialogs);
    struct host_publication *status = &engine->view.status;
    if (status->flight.some) {
        status->recovery = (struct u64_option){true, status->flight.value.second};
        status->flight = (struct u64_u64_pair_option){};
    }
    status->acknowledged = 0;
    host_publication_changed(status, true);
    engine->view.last = (struct helpers_projection_option){};
    self->flight = (struct flight_option){};
    self->shown = (struct publication_stamp_option){};
    self->previous = (struct publication_stamp_option){};
    self->observe.observed = (struct core_stamp_option){};
    draw_records_repaint(&self->draws);
    return true;
}
#endif

uint32_t drawing_scene_generation(const struct core_drawing *self) {
#if EXACT_NATIVE
    if (self->scene.some)
        return self->scene.value.header.generation;
#endif
    return 1;
}

bool drawing_for_incarnation(const struct canvas_acknowledgement *shown,
                             const struct draw_incarnation *incarnation, struct acknowledgement *out,
                             enum verdict *error) {
    if (shown->shown.session != incarnation->session) {
        *error = VERDICT_WRONG_SESSION;
        return false;
    }
    if (!draw_stamp_equal(&shown->incarnation, &incarnation->stamp)) {
        *error = VERDICT_STALE_GENERATION;
        return false;
    }
    *out = shown->shown;
    return true;
}
bool drawing_check_ack(const struct core_drawing *self, struct acknowledgement shown, struct flight *out,
                       enum verdict *error) {
    if (shown.session != app_window_session(&self->core))
        *error = VERDICT_WRONG_SESSION;
    else if (shown.generation != drawing_scene_generation(self))
        *error = VERDICT_STALE_GENERATION;
    else if (!self->flight.some || shown.revision != self->flight.value.stamp.outer)
        *error = VERDICT_OUT_OF_ORDER;
    else {
        *out = self->flight.value;
        return true;
    }
    return false;
}

bool drawing_settle_canvas(struct core_drawing *self, const struct canvas_acknowledgement *shown,
                           struct dialog_command_list *dialogs, enum verdict *error) {
    struct acknowledgement ack;
    TRY(drawing_for_incarnation(shown, &self->incarnation, &ack, error));
    if (dialogs)
        *dialogs = (struct dialog_command_list){};
    bool same =
        ack.session == app_window_session(&self->core) && ack.generation == drawing_scene_generation(self);
    if (same && self->shown.some && ack.revision == self->shown.value.outer)
        return true;
    struct flight flight;
    TRY(drawing_check_ack(self, ack, &flight, error));
    if (flight.scene.some) {
#if EXACT_NATIVE
        if (dialogs) {
            TRY(core_engine_core_engine_acknowledge_dialogs(&self->core, flight.scene.value, dialogs, error));
        } else
#endif
        {
            enum verdict verdict = core_engine_core_engine_acknowledge(&self->core, flight.scene.value);
            if (verdict != VERDICT_ACCEPTED) {
                *error = verdict;
                return false;
            }
        }
    }
    self->flight = (struct flight_option){};
#if EXACT_NATIVE
    self->previous = self->shown;
#endif
    self->shown = (struct publication_stamp_option){true, flight.stamp};
    return true;
}

struct core_stamp_option drawing_current_stamp(const struct core_drawing *self) {
    if (!self->core.session.some)
        return (struct core_stamp_option){};
    struct core_engine_core_engine *engine = (struct core_engine_core_engine *)&self->core;
    struct state_session *session = &engine->session.value;
    const struct core_session *core = state_session_core(session);
    struct reader_projection reader = core_session_reader(core);
    struct core_stamp stamp = {
        .plan = (uintptr_t)engine->plan,
        .clocks = core_session_clocks(core),
        .epoch = reader_projection_epoch(&reader),
        .turn = core_engine_core_engine_next_turn_index(engine),
        .time = double_bits(state_session_now(session)),
        .font = float_bits(body_font_points(core_session_body_font(core))),
        .dark = engine->host.platform_dark,
        .accent = self->platform_accent,
        .viewport = engine->window.viewport,
        .insets = engine->window.insets,
    };
    return (struct core_stamp_option){true, stamp};
}

bool drawing_stamp_equal(const struct core_stamp_option *a, const struct core_stamp_option *b) {
    return core_stamp_option_equal(*a, *b);
}

struct canvas_binding_list drawing_evaluate_bindings(const struct core_drawing *self, struct slice_set names,
                                                     struct slot_id_u32_u32_triple_list *tracked,
                                                     bool *unnumbered) {
    struct canvas_binding_list live = {};
    if (unnumbered)
        *unnumbered = false;
    if (!self->core.session.some)
        return live;
    struct core_engine_core_engine *engine = (struct core_engine_core_engine *)&self->core;
    struct state_session *session = &engine->session.value;
    struct slot_id_slice_slice_list_plan_value_list_tuple_list evaluated =
        state_session_evaluate_canvas_surfaces(session, engine->view.sites.roots, names);
    struct reader_projection reader = state_session_reader(session);
    EACH (binding, evaluated) {
        struct slot_id slot = binding->first;
        struct u32_option node = node_numbers_held(&engine->view.numbers, slot);
        if (!node.some) {
            if (unnumbered)
                *unnumbered = true;
            node = reader_projection_number(&reader, slot);
            if (!node.some)
                continue;
        }
        struct u32_option generation = core_engine_core_engine_node_generation(engine, node.value);
        if (!generation.some) {
            if (unnumbered)
                *unnumbered = true;
            continue;
        }
        if (tracked)
            PUSH(tracked, {slot, node.value, generation.value});
        PUSH(&live, {node.value, generation.value, binding->second, binding->third, binding->fourth});
    }
    return live;
}

void drawing_wake_ready([[maybe_unused]] struct core_drawing *self) {
#if EXACT_APP_CALLS
    if (self->resources.ready.count)
        draw_records_wake(&self->draws, TAKE(&self->resources.ready));
#endif
}
struct drawing_capability drawing_wrap_ordinary(struct core_drawing *self, struct data_capability cap,
                                                [[maybe_unused]] struct slice target) {
#if EXACT_APP_CALLS
    draw_resources_issued(&self->resources, data_capability_ticket(&cap), target);
#endif
    return (struct drawing_capability){
        .value = {.kind = DRAWING_DOOR_ORDINARY, .ordinary = {cap, self->incarnation.stamp}}};
}
bool drawing_accepts_reply(const struct core_drawing *self, const struct drawing_capability *capability) {
    const struct drawing_door *door = &capability->value;
    enum verdict ignored;
    return door->kind == DRAWING_DOOR_ORDINARY
           && draw_stamp_equal(&door->ordinary.second, &self->incarnation.stamp)
           && core_engine_core_engine_check_reply_admitted((struct core_engine_core_engine *)&self->core,
                                                           &door->ordinary.first, &ignored);
}

void drawing_committed_inputs(struct core_drawing *self) {
    struct observe_cache *observe = &self->observe;
    observe->laid_out = false;
    if (!self->core.session.some) {
        observe->observed = (struct core_stamp_option){};
        return;
    }
    struct state_session *session = &self->core.session.value;
    double now = state_session_now(session);
    // Clear retained values as well as the length. The collector scans the list's full capacity.
    if (observe->arg_values.count)
        memset(observe->arg_values.at, 0, sizeof *observe->arg_values.at * observe->arg_values.count);
    observe->arg_values.count = 0;
    const struct u32_list_option *deps = &self->surface_cache.arg_dep_slots;
    if (deps->some) {
        EACH (slot, deps->value) {
            const struct plan_value *value = state_session_slot(session, *slot);
            struct plan_value_option copy = {};
            if (value)
                copy = (struct plan_value_option){true, plan_value_clone(value)};
            PUSH(&observe->arg_values, copy);
        }
    }
    struct slot_id_u32_u32_triple_list *tracked = &observe->tracked;
    tracked->count = 0;
    bool unnumbered;
    struct canvas_binding_list live = drawing_evaluate_bindings(self, self->drawers, tracked, &unnumbered);
    if (tracked->room > 64 && (uint64_t)tracked->count * 4 < tracked->room) {
        uint32_t room = tracked->count < 8 ? 16 : tracked->count * 2;
        struct slot_id_u32_u32_triple *at = allocate(room * sizeof *at);
        memcpy(at, tracked->at, tracked->count * sizeof *at);
        tracked->at = at;
        tracked->room = room;
    }
    draw_records_observe(&self->draws, live, now);
    drawing_wake_ready(self);
    // Revisit a recycled slot after publication installs its host number.
    observe->observed = unnumbered ? (struct core_stamp_option){} : drawing_current_stamp(self);
}

static bool pending_unchanged(void *context, struct pending_item item) {
    struct core_drawing *self = context;
    if (item.kind == PENDING_ITEM_CREATED) {
        const struct core_session *core = state_session_core(&self->core.session.value);
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->core.view.sites, core, item.created->id);
        struct u32_list decls = self->surface_cache.canvas_decls;
        return site.some
               && sorted_find(decls.at, decls.count, sizeof *decls.at, &site.value.second.declaration,
                              u32_order)
                      == NONE;
    }
    if (item.kind == PENDING_ITEM_REMOVED) {
        EACH (tracked, self->observe.tracked)
            if (slot_id_equal(tracked->first, item.removed))
                return false;
    }
    return true;
}

bool drawing_try_skip_observe_after_run(const struct core_drawing *self) {
    const struct u32_list_option *deps = &self->surface_cache.arg_dep_slots;
    if (!deps->some || !self->core.session.some || deps->value.count != self->observe.arg_values.count)
        return false;
    struct core_engine_core_engine *engine = (struct core_engine_core_engine *)&self->core;
    struct state_session *session = &engine->session.value;
    for (uint32_t i = 0; i < deps->value.count; ++i) {
        const struct plan_value *value = state_session_slot(session, deps->value.at[i]);
        const struct plan_value_option *previous = &self->observe.arg_values.at[i];
        if (previous->some != (value != nullptr) || (value && !plan_value_equal(value, &previous->value)))
            return false;
    }
    struct bool_option clean =
        core_session_visit_pending(state_session_core(session), pending_unchanged, (void *)self);
    if (!clean.some || !clean.value)
        return false;
    struct reader_projection reader = state_session_reader(session);
    EACH (tracked, self->observe.tracked) {
        struct u32_option node = node_numbers_held(&engine->view.numbers, tracked->first);
        if (!node.some)
            node = reader_projection_number(&reader, tracked->first);
        if (!node.some || node.value != tracked->second)
            return false;
        struct u32_option generation = core_engine_core_engine_node_generation(engine, node.value);
        if (!generation.some || generation.value != tracked->third)
            return false;
    }
    return true;
}

static bool display_p3(const struct plan *plan, uint32_t declaration) {
    if (declaration >= plan->nodes.count)
        return false;
    EACH (id, bindings_range_iter(plan->nodes.at[declaration].bindings)) {
        struct bindings_row binding = plan_binding(plan, *id);
        if (!bindings_row_is_prop(binding, GENERATED_PROP_ID_COLOR_SPACE))
            continue;
        struct u8_list body = plan_read_code_at(plan, binding.expr).first;
        struct u32_option value = bytecode_direct(body, OPCODE_STR);
        if (value.some && slice_is(plan_str(plan, (struct str_id){value.value}), "display-p3"))
            return true;
    }
    return false;
}

#if !EXACT_IOS && !EXACT_NO_SCENE_COLOURS
// engine/core-engine/src/terminal_companion/facts.rs
static struct u32_option neutral_role(enum colour_role role, bool dark, struct u32_option accent) {
    const struct color_role *row = role ? metrics_role_of((uint8_t)role - 1) : nullptr;
    if (!row)
        return (struct u32_option){};
    uint32_t value = dark ? row->neutral_dark : row->neutral_light;
    if (accent.some) {
        switch (role) {
        case COLOUR_ROLE_ACCENT_COLOR:
        case COLOUR_ROLE_LINK_TEXT:
        case COLOUR_ROLE_LINK:
        case COLOUR_ROLE_SYMBOL:
        case COLOUR_ROLE_BUTTON_TEXT:
            value = accent.value;
            break;
        case COLOUR_ROLE_HIGHLIGHT:
            value = (accent.value & ~255u) | (((accent.value & 255) * (value & 255) + 127) / 255);
            break;
        case COLOUR_ROLE_ACCENT_COLOR_TEXT:
            value = border_contrast_ink(accent.value, dark);
            break;
        default:
            break;
        }
    }
    return (struct u32_option){true, value};
}
#endif

static bool resolve_scope(struct publication_sites *sites, const struct core_plan_paint_reader *styles,
                          const struct reader_projection *reader, struct slot_id slot, bool role,
                          struct bool_option *scheme, struct scope_color *accent) {
    struct slot_id_option at = {true, slot};
    while (at.some) {
        struct text_node_option ancestor = reader_projection_get(reader, at.value);
        if (!ancestor.some)
            return false;
        struct scene_kind_sites_site_pair_option site = publication_sites_site(sites, styles->core, at.value);
        if (site.some) {
            struct f32_x4 frame = core_session_host_frame(styles->core, &ancestor.value);
            struct paint_inputs_option paint =
                core_plan_paint_reader_paint(styles, site.value.second.declaration, &ancestor.value,
                                             (struct f32_x2){{frame.at[2], frame.at[3]}});
            if (paint.some) {
                struct colour_scope_option scope = paint_inputs_colour_scope(&paint.value);
                if (scope.some) {
                    if (!scheme->some)
                        *scheme = scope.value.dark;
                    if (accent->kind == SCOPE_COLOR_INHERIT)
                        *accent = scope.value.accent;
                    if (scheme->some && (!role || accent->kind != SCOPE_COLOR_INHERIT))
                        break;
                }
            }
        }
        at = ancestor.value.layout.some ? ancestor.value.layout.value.parent : (struct slot_id_option){};
    }
    return true;
}

bool drawing_inputs_for(const struct core_engine_core_engine *engine, struct u32_u32_pair key,
                        [[maybe_unused]] struct u32_option system_accent, struct draw_layout *out) {
    if (!engine->session.some)
        return false;
    struct state_session *session = (struct state_session *)&engine->session.value;
    struct slot_id_option slot =
        state_session_shown_target(session, &engine->view.numbers, key.first, key.second);
    if (!slot.some)
        return false;
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, slot.value);
    if (!row.some || !row.value.layout.some)
        return false;
    const struct core_session *core = state_session_core(session);
    struct core_plan_paint_reader styles = state_session_style_reader(session);
    struct publication_sites *sites = (struct publication_sites *)&engine->view.sites;
    struct layout_output layout = row.value.layout.value;
    struct accented_option accented = publication_sites_accent(sites, &styles, &row.value, nullptr);
    if (accented.some) {
        if (!accented.value.row.layout.some)
            return false;
        layout = accented.value.row.layout.value;
    }
    struct f32_x4 frame = core_session_host_frame(core, &row.value);
    struct metrics_column_option column = engine->admitted.links.style_column;
    bool role =
        text_presentation_role_ink(layout.text) && column.some && column.value == METRICS_COLUMN_NEUTRAL;
    struct bool_option scheme = {};
    struct scope_color accent = {.kind = SCOPE_COLOR_INHERIT};
    if (styles.paint && styles.paint->scoped && (role || text_presentation_paired_ink(layout.text)))
        TRY(resolve_scope(sites, &styles, &reader, slot.value, role, &scheme, &accent));
    bool dark = scheme.some ? scheme.value : engine->host.platform_dark;
    struct u32_option color = {};
    if (role) {
#if !EXACT_IOS && !EXACT_NO_SCENE_COLOURS
        struct colour_role_option current = colour_role_of(layout.color);
        if (!current.some)
            return false;
        struct u32_option tint = {};
        if (accent.kind == SCOPE_COLOR_PAIR)
            tint = (struct u32_option){true, accent.pair.at[dark]};
        else if (accent.kind == SCOPE_COLOR_AUTO || accent.kind == SCOPE_COLOR_ROLE)
            tint = system_accent;
        color = neutral_role(current.value, dark, tint);
#endif
    } else if (text_presentation_paired_ink(layout.text)) {
        color = (struct u32_option){true, dark ? layout.dark : layout.color};
    } else if (text_presentation_colour(layout.text)) {
        color = (struct u32_option){true, layout.color};
    }

    struct scene_kind_sites_site_pair_option site = publication_sites_site(sites, core, slot.value);
    *out = (struct draw_layout){
        .content = {.width = frame.at[2], .height = frame.at[3]},
        .environment = {.rtl = layout.direction == VALUE_DIRECTION_RTL,
                        .p3 = site.some && display_p3(engine->plan, site.value.second.declaration)},
    };
    if (color.some) {
        out->environment.current_color.some = true;
        for (unsigned i = 0; i < 4; ++i)
            out->environment.current_color.value.at[i] = (uint8_t)(color.value >> (24 - 8 * i));
    }
    return true;
}

void drawing_refresh(struct core_drawing *self) {
    struct core_stamp_option stamp = drawing_current_stamp(self);
    if (!stamp.some)
        return;
    if (!drawing_stamp_equal(&self->observe.observed, &stamp))
        drawing_committed_inputs(self);
    else
        drawing_wake_ready(self);
    if (!self->observe.laid_out) {
        draw_records_laid_out(&self->draws, &self->core, self->platform_accent, drawing_inputs_for);
        self->observe.laid_out = true;
    }
}
#endif
