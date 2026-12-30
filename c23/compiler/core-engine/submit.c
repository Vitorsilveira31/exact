// engine/core-engine/src/submit.rs
#include "core-engine.h"

#define FOCUS_PAIRS true

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_KEY_ROUTES)
static bool submit_opens_keyboard(const struct properties_properties *props);
#endif
#if EXACT_NATIVE
static uint32_t submit_field_flags(const struct plan *plan, struct sites_site site,
                                   const struct properties_properties *props, bool submit);
#endif

// `refused.binary_search(&revision).is_ok()` on a list sorted by value.
#if EXACT_NATIVE
static bool refused_contains(struct u64_list refused, uint64_t revision) {
    uint32_t low = 0, high = refused.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (refused.at[mid] == revision)
            return true;
        if (refused.at[mid] < revision)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

// The side of the scene's text table.
static const struct side *text_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_TEXT)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// `Cow::to_mut` of the tables: the first change copies them, as the Rust does.
static void tables_to_mut(struct scene_tables *tables, bool *owned) {
    if (!*owned) {
        *tables = scene_tables_clone(tables);
        *owned = true;
    }
}
#endif

// submit.rs:8-14
struct event_kind_event_kind_pair submit_focus_events(bool entering) {
    if (entering)
        return (struct event_kind_event_kind_pair){EVENT_KIND_FOCUS, EVENT_KIND_FOCUSIN};
    return (struct event_kind_event_kind_pair){EVENT_KIND_BLUR, EVENT_KIND_FOCUSOUT};
}

#if EXACT_NATIVE
// submit.rs:18-21
struct u32_u32_pair_option submit_focus_wire(struct slice value) {
    struct slice node, generation;
    if (!FOCUS_PAIRS || !slice_split_once(value, TEXT(" "), &node, &generation))
        return (struct u32_u32_pair_option){};
    uint32_t node_number, generation_number;
    if (!slice_u32(node, &node_number) || !slice_u32(generation, &generation_number))
        return (struct u32_u32_pair_option){};
    return (struct u32_u32_pair_option){true, {node_number, generation_number}};
}
#endif

// submit.rs:74-99
struct submit_receiver submit_receiver_new(struct reply_epoch epoch) {
    return (struct submit_receiver){
#if EXACT_GEOMETRY_OBSERVERS
        .readings = {},
#endif
#if EXACT_MAC_FOCUS
        .focus_out = {},
#endif
#if EXACT_DISPATCH_RECEIPT
        .dispatched = VERDICT_IDLE,
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS
        .pan = {},
#endif
        .epoch = epoch};
}

#if EXACT_NATIVE
// submit.rs:102-104
bool submit_receiver_needs_text_comparison(const struct submit_receiver *self) {
    return self->held_text || self->composing.count > 0;
}

// submit.rs:108-129
struct u32_list submit_receiver_hold_text(struct submit_receiver *self, struct scene_tables *tables,
                                          const struct node_numbers *numbers, struct state_session *session) {
    struct u32_list retired = {};
    bool owned = false;
    EACH (entry, self->composing) {
        uint32_t node = entry->key;
        if (!state_session_shown_target(session, numbers, node, entry->value.first).some) {
            PUSH(&retired, node);
        } else if (entry->value.third.some) {
            tables_to_mut(tables, &owned);
            struct scene_text row = scene_text_new(node);
            publication_insert(text_side(), &tables->sides, &row, entry->value.third.value);
        } else {
            tables_to_mut(tables, &owned);
            u64_scene_text_slice_pair_map_remove(&tables->sides.texts, node, nullptr);
        }
    }
    return retired;
}

// submit.rs:131-136
void submit_receiver_retire(struct submit_receiver *self, struct u32_list retired) {
    EACH (node, retired)
        u32_u32_u32_slice_option_triple_map_remove(&self->composing, *node, nullptr);
    self->held_text = self->composing.count > 0;
}

// submit.rs:140-161
uint32_t submit_selectable(struct publication_sites *sites, struct sites_site site) {
    uint32_t id = site.declaration;
    if (!sites->selectable_paragraphs || site.node_type != GENERATED_NODE_TYPE_TEXT
        || site.declaration == VIEW
        || !style_selection_selectable_text(sites->plan, id, ADMISSION_HOST_CURRENT))
        return 0;
    bool vetoes = false;
    if (EXACT_HOST_APPKIT && PARAGRAPH_MENUS) {
        struct nodes_row node = plan_node(sites->plan, id);
        struct bool_option veto = style_selection_paragraph_menu_veto(sites->plan, &node);
        if (!veto.some)
            UNREACHABLE("conditional context menu veto refused at admission");
        vetoes = veto.value;
    }
    return 1 + vetoes;
}

// submit.rs:164-171
struct scene_text submit_text_record(struct publication_sites *sites, struct sites_site site,
                                     struct scene_text text) {
    text.selectable = submit_selectable(sites, site);
    return text;
}
#endif

// The focus flags of the ancestors of one element, walked until one has both focus flags.
struct focus_flags_walk {
    struct publication_sites *sites;
    const struct core_session *core;
    uint32_t flags;
};

#if EXACT_NATIVE
static bool submit_focus_flags_accepts(void *context, struct slot_id slot) {
    struct focus_flags_walk *walk = context;
    struct scene_kind_sites_site_pair_option found = publication_sites_site(walk->sites, walk->core, slot);
    if (found.some && found.value.second.declaration != VIEW) {
        struct nodes_row node = plan_node(walk->sites->plan, found.value.second.declaration);
        EACH (handler, handlers_range_iter(node.handlers)) {
            switch (plan_handler(walk->sites->plan, *handler)->event) {
            case EVENT_KIND_FOCUSIN:
                walk->flags |= FIELDFOCUS;
                break;
            case EVENT_KIND_FOCUSOUT:
                // A surviving listener needs the original route if the target retires.
                walk->flags |= (EXACT_MAC_FOCUS ? (FIELDFOCUS | FIELDBLUR) : FIELDBLUR);
                break;
            default:
                break;
            }
        }
    }
    uint32_t both = FIELDFOCUS | FIELDBLUR;
    return (walk->flags & both) == both;
}
#endif

#if EXACT_NATIVE
// submit.rs:185-214
uint32_t submit_focus_flags(struct publication_sites *sites, const struct core_session *core,
                            struct slot_id id, uint32_t flags) {
    if (sites->focus_bubbles) {
        struct focus_flags_walk walk = {sites, core, flags};
        struct reader_projection reader = core_session_reader(core);
        reader_projection_ancestor(&reader, id, submit_focus_flags_accepts, &walk);
        flags = walk.flags;
    }
    return flags;
}

// submit.rs:217-275
struct u32_u32_x3_pair submit_native_flags(struct publication_sites *sites, struct sites_site site,
                                           const struct text_node *row, uint32_t flags) {
    struct u32_x3 preview = {};
    if (sites->field_policy && (flags & EDITABLE) != 0)
        flags |= submit_field_flags(sites->plan, site, &row->properties, sites->submit);
    if (site.declaration != VIEW) {
        struct nodes_row node = plan_node(sites->plan, site.declaration);
#if EXACT_HOST_APPKIT
        if (style_selection_suppress_focus_ring(sites->plan, &node))
            flags |= SUPPRESSFOCUSRING;
#endif
        // Emit `FIELDKEY`, `FIELDFOCUS`, and `FIELDBLUR` for any node declaring those handlers
        // (not only `EDITABLE` fields) so desktop/native hosts can dispatch shortcuts and
        // focus/blur on buttons, controls, and containers (`LLP 1258.001` D3).
#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
        bool release = false;
#endif
        EACH (id, handlers_range_iter(node.handlers)) {
            const struct handlers_row *handler = plan_handler(sites->plan, *id);
            switch (handler->event) {
            case EVENT_KIND_PRESS:
                if (site.node_type == GENERATED_NODE_TYPE_VIEW)
                    flags |= PRESSABLE | FOCUSABLE;
                break;
            case EVENT_KIND_HOVER:
                if (sites->hover)
                    flags |= NATIVEHOVER;
                break;
            case EVENT_KIND_DRAGENTER:
                preview.at[0] = 1;
                break;
            case EVENT_KIND_DRAGOVER:
                preview.at[1] = 1;
                break;
            case EVENT_KIND_DRAGLEAVE:
                preview.at[2] = 1;
                break;
#if EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS
            case EVENT_KIND_CONTEXTMENU:
                flags |= NATIVECONTEXTMENU;
                break;
#endif
#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
            case EVENT_KIND_KEYCAPTURE:
                flags |= FIELDKEY | KEYCAPTURE;
                break;
            case EVENT_KIND_KEYUP:
                release = true;
                break;
#endif
            case EVENT_KIND_KEY:
                flags |= FIELDKEY;
                break;
            case EVENT_KIND_FOCUS:
                flags |= FIELDFOCUS;
                break;
            case EVENT_KIND_BLUR:
                flags |= FIELDBLUR;
                break;
            default:
                break;
            }
        }
        // `KEYCAPTURE` alone marks an element that hears a release and no press.
#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
        if (release && (flags & FIELDKEY) == 0)
            flags |= KEYCAPTURE;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_KEY_ROUTES
        if (site.node_type == GENERATED_NODE_TYPE_CANVAS
            && (sites_handles(sites->plan, &node, EVENT_KIND_KEY)
                || sites_handles(sites->plan, &node, EVENT_KIND_KEYUP))
            && submit_opens_keyboard(&row->properties))
            flags |= FIELDEDITABLE;
#endif
    }
    return (struct u32_u32_x3_pair){flags, preview};
}
#endif

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_KEY_ROUTES)
// submit.rs:279-282
// A focused canvas asks for the software keyboard with `inputmode="text"`.
static bool submit_opens_keyboard(const struct properties_properties *props) {
    struct slice_option mode = carried_owned_text(props, GENERATED_PROP_ID_INPUT_MODE);
    return mode.some && slice_equal_ignore_case(mode.value, TEXT("text"));
}
#endif

#if EXACT_NATIVE
// submit.rs:285-325
static uint32_t submit_field_flags(const struct plan *plan, struct sites_site site,
                                   const struct properties_properties *props, bool submit) {
    struct nodes_row node = plan_node(plan, site.declaration);
    uint32_t flags = FIELDPOLICY;
    bool bound = false;
    struct bindings_row value = {};
    EACH (id, bindings_range_iter(node.bindings)) {
        struct bindings_row b = plan_binding(plan, *id);
        if (b.kind == BINDING_KIND_PROP && b.id == GENERATED_PROP_ID_VALUE) {
            value = b;
            bound = true;
            break;
        }
    }
    if (bound)
        flags |= unsettled_is_literal(plan, plan_code_at(plan, value.expr)) ? FIELDLITERAL : FIELDCOMPUTED;
    struct bool_option editable = properties_properties_flag(props, GENERATED_PROP_ID_EDITABLE);
    if (!editable.some)
        flags |= site.composition_end ? FIELDEDITABLE : 0;
    else
        flags |= editable.value ? FIELDEDITABLE : FIELDREADONLY;
    EACH (id, handlers_range_iter(node.handlers)) {
        switch (plan_handler(plan, *id)->event) {
        case EVENT_KIND_FOCUS:
            flags |= FIELDFOCUS;
            break;
        case EVENT_KIND_BLUR:
            flags |= FIELDBLUR;
            break;
        case EVENT_KIND_INPUT:
            flags |= FIELDINPUT;
            break;
        case EVENT_KIND_CHANGE:
            flags |= FIELDCHANGE;
            break;
        case EVENT_KIND_KEY:
            flags |= FIELDKEY;
            break;
        case EVENT_KIND_SUBMIT:
            if (submit && site.node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
                flags |= FIELDSUBMIT;
            break;
        default:
            break;
        }
    }
    return flags;
}
#endif

// The scope of a native size: the revision and target it is for, and the refused revisions.
struct native_size_scope {
    struct u64_list refused;
    struct scene_target target;
};

#if EXACT_NATIVE
// The displayed element a native size applies to: a revision of the scene's own that the host did not
// refuse, and a native view node of the same generation.
static bool native_size_accepts(void *context, const struct snapshot_snapshot *scene, struct scene_target t) {
    struct native_size_scope *scope = context;
    if (t.revision == 0 || t.revision != scene->header.revision
        || refused_contains(scope->refused, scope->target.revision))
        return false;
    const struct scene_item *item = snapshot_snapshot_item(scene, t.node);
    return item && item->node.generation == t.generation && item->node.kind == SCENE_KIND_NATIVE_VIEW;
}
#endif

#if EXACT_NATIVE
// submit.rs:352-378
// A disabled or covered native view still contributes to layout. Its measurement belongs to this mount,
// independently of input eligibility.
enum verdict core_engine_core_engine_dispatch_native_size(struct core_engine_core_engine *self,
                                                          struct scene_target target, uint64_t request,
                                                          struct slice value) {
    if (request != 0 || value.length > 64)
        return VERDICT_APP_REFUSED;
    // A width and a height, and a baseline that may follow them; every part must read as a number.
    struct slice_list parts = slice_split(value, TEXT(","));
    if (parts.count < 2 || parts.count > 3)
        return VERDICT_APP_REFUSED;
    float width, height;
    if (!slice_f32(parts.at[0], &width) || !slice_f32(parts.at[1], &height))
        return VERDICT_APP_REFUSED;
    struct f32_option baseline = {};
    if (parts.count == 3) {
        float third;
        if (!slice_f32(parts.at[2], &third))
            return VERDICT_APP_REFUSED;
        baseline = (struct f32_option){true, third};
    }
    struct f32_f32_pair_option size = {};
    if (width != 0.f || height != 0.f) {
        if (!(isfinite(width) && isfinite(height) && width > 0.f && height > 0.f))
            return VERDICT_APP_REFUSED;
        size = (struct f32_f32_pair_option){true, {width, height}};
    }
    return core_engine_core_engine_apply_native_size(self, target, size, baseline);
}

// submit.rs:381-414
enum verdict core_engine_core_engine_apply_native_size(struct core_engine_core_engine *self,
                                                       struct scene_target target,
                                                       struct f32_f32_pair_option size,
                                                       struct f32_option baseline) {
    struct native_size_scope scope = {self->receiver.refused, target};
    struct slot_id_option id = core_engine_core_engine_displayed(self, target, native_size_accepts, &scope);
    if (!id.some)
        return VERDICT_DROPPED;
    if (size.some
        && !(isfinite(size.value.first) && isfinite(size.value.second) && size.value.first > 0.f
             && size.value.second > 0.f))
        return VERDICT_APP_REFUSED;
    // A baseline belongs to the size it was reported with.
    if (baseline.some && !(size.some && 0.f <= baseline.value && baseline.value <= size.value.second))
        return VERDICT_APP_REFUSED;
    if (!self->session.some)
        return VERDICT_ENDED;
    struct core_verdict error = {};
    if (!state_session_set_native_measurement(&self->session.value, id.value, size, baseline, &error))
        return VERDICT_APP_REFUSED;
    host_publication_changed(&self->view.status, false);
    return VERDICT_ACCEPTED;
}
#endif
