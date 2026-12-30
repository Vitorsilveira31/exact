// engine/core-engine/src/input.rs
#include "core-engine.h"

#if EXACT_NATIVE && EXACT_ANDROID_FRAMES
static const struct side *web_view_source_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_WEB_VIEW_SOURCE)
            return side;
    }
    UNREACHABLE("WebViewSource side");
}
#endif

#if EXACT_NATIVE
// `refused.binary_search(&revision).is_ok()` on a list sorted by value.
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

#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
// input.rs:342, the `mounted` closure of `admits_release`
static bool mounted_accepts(void *context, const struct snapshot_snapshot *scene, struct scene_target t) {
    (void)context;
    return core_engine_core_engine_mounted_item(scene, t) != nullptr;
}
#endif

// The values that `admitted`'s closure reads from its caller.
struct admitted_context {
    struct core_engine_core_engine *self;
    struct scene_target target;
    enum native_event kind;
    bool finish;
    bool reached;
};

// input.rs:359-412, the closure passed to `displayed`
static bool admitted_accepts(void *context, const struct snapshot_snapshot *scene, struct scene_target t) {
    struct admitted_context *a = context;
    struct core_engine_core_engine *self = a->self;
    const struct scene_item *item = core_engine_core_engine_mounted_item(scene, t);
    if (!item)
        return false;
    if (a->finish)
        return true;
#if EXACT_ANDROID_FRAMES
    // A page loads on behind other content.
    if (a->kind == NATIVE_EVENT_NAVIGATE && snapshot_snapshot_row(web_view_source_side(), scene, t.node))
        return true;
#endif
#if EXACT_MAC_FOCUS
    if (core_engine_core_engine_recorded_blur(self, a->target, a->kind).some)
        return true;
#endif
#if EXACT_TAB_IMAGES
    if (tab_bar_owns_image(scene, t.node, a->kind))
        return true;
#endif
    bool refused = item->node.kind != SCENE_KIND_NATIVE_VIEW
                   || !refused_contains(self->receiver.refused, a->target.revision);
    return refused && (a->reached || core_engine_core_engine_reachable(self, scene, t, a->kind));
}
#endif

#if EXACT_NATIVE
// input.rs:56-61. Bounds the key before it is decoded, even in a session without a key receiver.
bool input_check_key_bytes(enum native_event kind, size_t len, struct slice *error) {
    if (kind == NATIVE_EVENT_KEY && len > MAX_NATIVE_KEY_BYTES) {
        *error = TEXT("key input exceeds 256 UTF-8 bytes; send one keyboard record");
        return false;
    }
    return true;
}
#endif

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// input.rs:72-96. Compound key and composition payloads can supply several values.
enum secure_edit input_mask(struct api_event *event) {
    switch (event->kind) {
    case API_EVENT_TEXT:
        event->text.text = (struct slice){};
        return SECURE_EDIT_TEXT;
    case API_EVENT_PASTE:
        event->paste.text = (struct slice){};
        return SECURE_EDIT_TEXT;
    case API_EVENT_FIELD:
        if (event->field.action.kind == FIELD_ACTION_CHANGE) {
            event->field.action.change = (struct slice){};
            return SECURE_EDIT_TEXT;
        }
        break;
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY:
        event->key.key = (struct slice){};
        break;
#endif
    case API_EVENT_SHOWN:
        return input_mask(event->shown.input);
    case API_EVENT_OBSERVED:
        event->observed.record.value_offset = 0;
        event->observed.record.value_count = 0;
        event->observed.value.count = 0;
        break;
#if EXACT_NATIVE
    case API_EVENT_NATIVE:
        event->native.value = (struct slice){};
        break;
#endif
    default:
        break;
    }
    return SECURE_EDIT_COMPOUND;
}
#endif

// input.rs:113-142
struct verdict_option core_engine_core_engine_refused_at_posting(struct core_engine_core_engine *self,
                                                                 const struct api_event *event) {
    switch (event->kind) {
    case API_EVENT_MOUSE_PRESS:
        if (!mouse_release_valid(event->mouse_press.release))
            return (struct verdict_option){true, VERDICT_APP_REFUSED};
        return (struct verdict_option){};
    case API_EVENT_FIELD:
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
    case API_EVENT_SHOWN:
        return core_engine_core_engine_refused_at_posting(self, event->shown.input);
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        struct verdict_option payload =
            core_engine_core_engine_native_payload(self, event->native.kind, event->native.request,
                                                   event->native.value, (struct scene_target_option){});
        if (payload.some)
            return payload;
        if (!core_engine_core_engine_native_receiver(self, event->native.kind))
            return (struct verdict_option){true, VERDICT_WRONG_SESSION};
        if (event->native.kind == NATIVE_EVENT_REORDER_DROP
            && !reorder_payload_parse_reorder_drop_payload(event->native.value).some)
            return (struct verdict_option){true, VERDICT_APP_REFUSED};
        return (struct verdict_option){};
    }
#endif
#if EXACT_NATIVE
    case API_EVENT_SUBMIT:
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
#endif
    default:
        return (struct verdict_option){};
    }
}

// input.rs:144-148
struct state_session_ref_slot_id_pair_option core_engine_core_engine_mounted_node(
    struct core_engine_core_engine *self, uint32_t node) {
    if (!self->session.some)
        return (struct state_session_ref_slot_id_pair_option){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option id = node_numbers_resolve(&self->view.numbers, &reader, node);
    if (!id.some)
        return (struct state_session_ref_slot_id_pair_option){};
    return (struct state_session_ref_slot_id_pair_option){true, {session, id.value}};
}

// input.rs:150-158
struct state_session_ref_slot_id_pair_option core_engine_core_engine_shown_node(
    struct core_engine_core_engine *self, uint32_t node, uint32_t generation) {
    if (!self->session.some)
        return (struct state_session_ref_slot_id_pair_option){};
    struct state_session *session = &self->session.value;
    struct slot_id_option id = state_session_shown_target(session, &self->view.numbers, node, generation);
    if (!id.some)
        return (struct state_session_ref_slot_id_pair_option){};
    return (struct state_session_ref_slot_id_pair_option){true, {session, id.value}};
}

// Whether a binding of the node that declares `declaration` sets its semantic tag to "textarea".
static bool plan_binds_textarea(const struct plan *plan, uint32_t declaration) {
    struct nodes_row node = plan_node(plan, declaration);
    EACH (b_id, bindings_range_iter(node.bindings)) {
        struct bindings_row b = plan_binding(plan, *b_id);
        if (b.kind == BINDING_KIND_PROP && b.id == IDS_PROP_ID_SEMANTIC_TAG) {
            struct plan_value_option value = computed_literal_value(plan, b);
            struct slice_option text = value.some ? plan_value_as_str(&value.value) : (struct slice_option){};
            if (text.some && slice_is(text.value, "textarea"))
                return true;
        }
    }
    return false;
}

// input.rs:160-189
bool core_engine_core_engine_is_secure_slot(struct core_engine_core_engine *self,
                                            struct state_session *session, struct slot_id id,
                                            struct sites_site site) {
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, id);
    bool textarea = row.some
                    && properties_properties_string_eq(&row.value.properties, STRING_PROPERTY_SEMANTIC_TAG,
                                                       TEXT("textarea"));
    if (!textarea && site.declaration != VIEW)
        textarea = plan_binds_textarea(self->plan, site.declaration);
    if (textarea)
        return false;
    const struct properties_properties *properties = row.some ? &row.value.properties : nullptr;
    return carried_control_is(properties, publication_sites_control(&self->view.sites, site),
                              TEXT("password"));
}

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// input.rs:193-244. The event types into a password field.
bool core_engine_core_engine_secure(struct core_engine_core_engine *self, const struct api_event *event) {
    uint32_t node;
    switch (event->kind) {
    case API_EVENT_TEXT:
        node = event->text.node;
        break;
    case API_EVENT_PASTE:
        node = event->paste.node;
        break;
    case API_EVENT_FIELD:
        if (event->field.action.kind != FIELD_ACTION_CHANGE)
            return false;
        node = event->field.node;
        break;
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY:
        node = event->key.node;
        break;
#endif
    case API_EVENT_SHOWN:
        return core_engine_core_engine_secure(self, event->shown.input);
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        enum native_event kind = event->native.kind;
        bool change = kind == NATIVE_EVENT_CONTROL_CHANGE || kind == NATIVE_EVENT_MARKED_INPUT
                      || kind == NATIVE_EVENT_COMPOSITION_START || kind == NATIVE_EVENT_COMPOSITION_END;
        if (change && (event->native.request & 1) != 0)
            return true;
        bool input = change || kind == NATIVE_EVENT_KEY || kind == NATIVE_EVENT_SELECTION_CHANGE
                     || kind == NATIVE_EVENT_RANGE_REPLACEMENT || kind == NATIVE_EVENT_PASTE;
        if (!input)
            return false;
        node = event->native.target.node;
        break;
    }
#endif
#if EXACT_NATIVE
    case API_EVENT_OBSERVED: {
        struct scene_observed_option observed = scene_observed_of(event->observed.record.kind);
        if (!observed.some
            || (observed.value != SCENE_OBSERVED_VALUE && observed.value != SCENE_OBSERVED_COMPOSITION))
            return false;
        if (!core_engine_core_engine_shown_node(self, event->observed.record.node,
                                                event->observed.record.node_generation)
                 .some)
            return true;
        node = event->observed.record.node;
        break;
    }
#endif
    default:
        return false;
    }
    return core_engine_core_engine_secure_node(self, node);
}

// input.rs:247-255
bool core_engine_core_engine_secure_node(struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return false;
    struct state_session *session = mounted.value.first;
    struct slot_id id = mounted.value.second;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    return site.some && core_engine_core_engine_is_secure_slot(self, session, id, site.value.second);
}
#endif

#if EXACT_ENGINE_DEVELOPMENT
struct test_target_context {
    struct core_engine_core_engine *self;
    struct slot_id first;
    struct slice name;
    struct slot_id_option active;
};

// input.rs:257-277, the closure passed to `for_each_test_identifier`
static void test_target_visit(void *context, struct slot_id id, struct slice key) {
    struct test_target_context *c = context;
    if (!c->active.some && slice_equal(key, c->name) && !slot_id_equal(id, c->first)
        && core_engine_core_engine_visible_mount(c->self, id).some)
        c->active = (struct slot_id_option){true, id};
}
#endif

// input.rs:257-277
struct slot_id_option core_engine_core_engine_test_target(struct core_engine_core_engine *self,
                                                          struct slice name) {
    if (!self->session.some)
        return (struct slot_id_option){};
#if EXACT_ENGINE_DEVELOPMENT
    struct state_session *session = &self->session.value;
    struct slot_id_option first = state_session_target(session, name);
    if (!first.some)
        return (struct slot_id_option){};
    if (core_engine_core_engine_authored_test(self)
        && !core_engine_core_engine_visible_mount(self, first.value).some) {
        // Visits can repeat an ID. Keep a covered match for inspection and explicit refusal when the active
        // surface has no copy.
        struct test_target_context context = {self, first.value, name, {}};
        state_session_for_each_test_identifier(session, test_target_visit, &context);
        return context.active.some ? context.active : first;
    }
    return first;
#else
    return state_session_target(&self->session.value, name);
#endif
}

// The text query of each shown node, as `texts` asks the reader for it.
struct texts_context {
    struct core_engine_core_engine *self;
    struct state_session *session;
};

static struct text_query_option text_query_field(struct slice_option mask) {
    return (struct text_query_option){true, {.kind = TEXT_QUERY_FIELD, .field = {mask}}};
}

// input.rs:287-301, the closure passed to `shown_texts`
static struct text_query_option texts_role(void *context, struct slot_id id) {
    struct texts_context *c = context;
    struct core_engine_core_engine *self = c->self;
    struct state_session *session = c->session;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some)
        return (struct text_query_option){};
    switch (site.value.first) {
    case SCENE_KIND_TEXT: {
        struct bool_slice_option_pair_option role = state_session_role(session, id);
        if (!role.some || !role.value.first)
            return (struct text_query_option){};
        return (struct text_query_option){true, {.kind = TEXT_QUERY_TEXT}};
    }
    case SCENE_KIND_FIELD: {
        bool secure = core_engine_core_engine_is_secure_slot(self, session, id, site.value.second);
        return text_query_field(secure ? (struct slice_option){true, MASKED} : (struct slice_option){});
    }
    case SCENE_KIND_PROGRESS:
    case SCENE_KIND_SELECT:
        return text_query_field((struct slice_option){});
    case SCENE_KIND_COLOR:
        if (COLOR_WELLS)
            return text_query_field((struct slice_option){});
        return (struct text_query_option){};
#if !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT
    case SCENE_KIND_DATE:
    case SCENE_KIND_TIME:
    case SCENE_KIND_DATE_TIME_LOCAL:
        return text_query_field((struct slice_option){});
#endif
    default:
        return (struct text_query_option){};
    }
}

// input.rs:281-303. Each text and input value in the node's subtree, in displayed order. A text node
// without a text binding contributes nothing; a password field's value is masked.
bool core_engine_core_engine_texts(struct core_engine_core_engine *self, uint32_t node,
                                   struct slice_list *out, enum verdict *error) {
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option root = node_numbers_resolve(&self->view.numbers, &reader, node);
    struct texts_context context = {self, session};
    struct core_fault fault = {};
    *out = (struct slice_list){};
    if (!reader_projection_shown_texts(&reader, root, texts_role, &context, out, &fault)) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    return true;
}

// input.rs:305-307
void core_engine_core_engine_drain(struct core_engine_core_engine *self) {
    while (core_engine_core_engine_run(self) != VERDICT_IDLE) {
    }
}

#if EXACT_NATIVE
// input.rs:310-317
const struct scene_item *core_engine_core_engine_mounted_item(const struct snapshot_snapshot *scene,
                                                              struct scene_target t) {
    const struct scene_item *item = snapshot_snapshot_item(scene, t.node);
    if (!item)
        return nullptr;
    bool current = t.revision >= 1 && t.revision <= scene->header.revision;
    return current && item->node.generation == t.generation ? item : nullptr;
}

// input.rs:321-328. An app that hears a composition start hears its end, even if it disabled the field.
bool core_engine_core_engine_ends_composition(struct core_engine_core_engine *self,
                                              struct scene_target target, enum native_event kind) {
#if !EXACT_CORE_PRODUCT || EXACT_COMPOSITION
    if (kind != NATIVE_EVENT_COMPOSITION_END)
        return false;
#else
    return false;
#endif
    struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, false);
    if (!id.some)
        return false;
    if (!self->session.some)
        UNREACHABLE("mounted target");
    return state_session_handler(&self->session.value, id.value, EVENT_KIND_COMPOSITIONSTART).some;
}

// input.rs:332-338. The owner of a held key hears its release also when a sheet covers it or it is disabled.
struct slot_id_option core_engine_core_engine_key_slot(struct core_engine_core_engine *self,
                                                       struct scene_target target, bool up) {
    if (!up)
        return core_engine_core_engine_live_native_slot(self, target, true);
    if (!self->session.some)
        return (struct slot_id_option){};
    return state_session_shown_target(&self->session.value, &self->view.numbers, target.node,
                                      target.generation);
}
#endif

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
// input.rs:341-344
bool core_engine_core_engine_admits_release(struct core_engine_core_engine *self, struct scene_target target,
                                            struct slice value) {
    return payloads_released_key(value).some
           && core_engine_core_engine_displayed(self, target, mounted_accepts, nullptr).some;
}
#endif

#if EXACT_NATIVE
// input.rs:348-354. A navigation's target: as a shown input's, but a link need not take input.
struct slot_id_option core_engine_core_engine_navigable(struct core_engine_core_engine *self,
                                                        struct scene_target target, enum native_event kind) {
    return core_engine_core_engine_admitted(self, target, kind, false);
}

// input.rs:359-412. As `navigable`. `reached` says that the control took input when the event was posted,
// so only the mount and the revision are judged.
struct slot_id_option core_engine_core_engine_admitted(struct core_engine_core_engine *self,
                                                       struct scene_target target, enum native_event kind,
                                                       bool reached) {
    // A drag, hover, scroll or composition ends on its original mount even under a modal.
    struct event_kind_option finish = {};
    switch (kind) {
    case NATIVE_EVENT_DRAG_END:
    case NATIVE_EVENT_LOCAL_LEAVE:
    case NATIVE_EVENT_HOVER_LEAVE:
    case NATIVE_EVENT_SCROLL_DRAG_END:
    case NATIVE_EVENT_SCROLL_SNAP_CHANGE:
        finish = kinds_native_kind(kind);
        break;
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS
    // Sound goes on behind a modal.
    case NATIVE_EVENT_PLAY:
    case NATIVE_EVENT_PAUSE:
    case NATIVE_EVENT_ENDED:
    case NATIVE_EVENT_MEDIA_ERROR:
    case NATIVE_EVENT_TIME_UPDATE:
    case NATIVE_EVENT_DURATION_CHANGE:
        finish = kinds_native_kind(kind);
        break;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case NATIVE_EVENT_PICTURE_ENTER:
    case NATIVE_EVENT_PICTURE_LEAVE:
    case NATIVE_EVENT_PICTURE_ERROR:
        finish = kinds_native_kind(kind);
        break;
#endif
    // A disabled search still owes the end even though its native header covers it.
    case NATIVE_EVENT_COMPOSITION_END:
        if (core_engine_core_engine_ends_composition(self, target, kind))
            finish = kinds_native_kind(kind);
        break;
    default:
        break;
    }
    struct admitted_context context = {self, target, kind, finish.some, reached};
    struct slot_id_option id = core_engine_core_engine_displayed(self, target, admitted_accepts, &context);
    if (!id.some)
        return (struct slot_id_option){};
    if (finish.some) {
        if (!self->session.some)
            return (struct slot_id_option){};
        struct u32_option handler = state_session_handler(&self->session.value, id.value, finish.value);
        if (!handler.some)
            return (struct slot_id_option){};
    }
    return (struct slot_id_option){true, id.value};
}
#endif
