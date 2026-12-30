// engine/core-engine/src/orientation.rs
#include "core-engine.h"

static void core_engine_core_engine_revise_orientation(struct core_engine_core_engine *self,
                                                       struct orientation_holders *holders,
                                                       struct slice_list *lines);

// The lock word: `current`, `natural`, or the orientations that `types` names.
static struct orientation_request_option orientation_request_word(void *context, struct slice word) {
    (void)context;
    if (slice_is(word, "current"))
        return (struct orientation_request_option){true, {.kind = ORIENTATION_REQUEST_CURRENT}};
    if (slice_is(word, "natural"))
        return (struct orientation_request_option){true, {.kind = ORIENTATION_REQUEST_NATURAL}};
    struct u8_option mask = orientation_types(word);
    if (!mask.some)
        return (struct orientation_request_option){};
    return (struct orientation_request_option){true,
                                               {.kind = ORIENTATION_REQUEST_FIXED, .fixed = mask.value}};
}

// The `{:?}` of the constraint sites: `[(1, 2), (3, 4)]`.
static struct slice orientation_sites_debug(struct u32_u8_pair_list sites) {
    struct builder b = {};
    put(&b, TEXT("["));
    for (uint32_t i = 0; i < sites.count; i++) {
        if (i)
            put(&b, TEXT(", "));
        put_format(&b, "({}, {})", sites.at[i].first, sites.at[i].second);
    }
    put(&b, TEXT("]"));
    return built(&b);
}

// A single orientation bit that the plan knows.
static bool orientation_single(uint8_t bit) {
    return bit != 0 && (bit & (bit - 1)) == 0 && (bit & ORIENTATION_ALL) != 0;
}

#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
// orientation.rs:36-46
struct orientation_request_option orientation_request(const struct text_node *row) {
    struct set *columns = properties_properties_carried(&row->properties);
    const struct columns_value *word =
        columns ? columns->get(columns->self, GENERATED_PROP_ID_ORIENTATIONLOCK) : nullptr;
    if (!word || word->kind != COLUMNS_VALUE_STR)
        return (struct orientation_request_option){};
    return scene_delta_text_with_str_orientation_request_option(&word->str, orientation_request_word,
                                                                nullptr);
}

// orientation.rs:100-106
struct orientation_holders orientation_holders_of(const struct plan *plan) {
    return (struct orientation_holders){
        .bound = core_plan_orientationlock_required(plan),
        .base = ORIENTATION_ALL,
    };
}

// orientation.rs:108-125
void orientation_holders_open(struct orientation_holders *self) {
    uint64_t incarnation = self->state.incarnation + 1;
    *self = (struct orientation_holders){
        .bound = self->bound,
        .cold = true,
        .base = self->base,
        .natural = self->natural,
        .observed = self->observed,
        .state = {.incarnation = incarnation, .revision = 0, .mask = self->base},
    };
}

// orientation.rs:143-158
void orientation_holders_count(struct orientation_holders *self, uint32_t site, uint8_t mask, bool add) {
    if (mask == ORIENTATION_ALL)
        return;
    struct u32_u8_pair key = {site, mask};
    size_t *count = u32_u8_pair_size_map_entry(&self->constraints, key, nullptr);
    *count = add ? *count + 1 : *count - 1;
    if (*count == 0)
        u32_u8_pair_size_map_remove(&self->constraints, key, nullptr);
    for (uint32_t i = 0; i < 4; i++) {
        if ((mask & (1 << i)) == 0)
            self->excluded.at[i] = add ? self->excluded.at[i] + 1 : self->excluded.at[i] - 1;
    }
}

// orientation.rs:160-174
struct orientation_holder_option orientation_holders_remove(struct orientation_holders *self,
                                                            struct slot_id id) {
    struct orientation_holder holder = {};
    if (!slot_id_orientation_holder_map_remove(&self->holders, id, &holder))
        return (struct orientation_holder_option){};
    slot_id_set_remove(&self->pending, id);
    if (holder.active.kind == ACTIVATION_MASK)
        orientation_holders_count(self, holder.site, holder.active.mask, false);
    EACH (at, holder.chain) {
        struct orientation_ancestor *node = slot_id_orientation_ancestor_map_get(self->ancestors, *at);
        if (!node)
            UNREACHABLE("orientation ancestor of a holder is missing");
        slot_id_set_remove(&node->holders, id);
        if (node->holders.count == 0)
            slot_id_orientation_ancestor_map_remove(&self->ancestors, *at, nullptr);
    }
    return (struct orientation_holder_option){true, holder};
}

// orientation.rs:176-210
void orientation_holders_activate(struct orientation_holders *self, struct slot_id id,
                                  struct orientation_holder holder, struct orientation_holder_option old,
                                  struct slice_list *lines) {
    struct orientation_holder_option prior = {};
    if (old.some && old.value.mount == holder.mount && old.value.site == holder.site)
        prior = old;
    bool previous_pending = prior.some && prior.value.active.kind == ACTIVATION_PENDING;
    bool previous_modal = prior.some && prior.value.active.kind == ACTIVATION_MODAL;
    uint32_t site = holder.site;
    if (holder.active.kind == ACTIVATION_PENDING) {
        uint8_t mask = 0;
        if (holder.request.kind == ORIENTATION_REQUEST_FIXED)
            mask = holder.request.fixed;
        else if (holder.request.kind == ORIENTATION_REQUEST_NATURAL)
            mask = self->natural;
        else if (prior.some && prior.value.request.kind == ORIENTATION_REQUEST_CURRENT
                 && prior.value.active.kind == ACTIVATION_MASK)
            mask = prior.value.active.mask;
        else
            mask = self->observed;
        if (mask != 0) {
            holder.active = (struct activation){.kind = ACTIVATION_MASK, .mask = mask};
            orientation_holders_count(self, site, mask, true);
        } else {
            slot_id_set_add(&self->pending, id);
            if (!previous_pending)
                PUSH(lines,
                     format("orientationlock pending at site {}: waiting for interface orientation", site));
        }
    } else if (holder.active.kind == ACTIVATION_MODAL && !previous_modal) {
        PUSH(lines, format("orientationlock at site {} is inside a dialog or popover. "
                           "Move the request to the screen content.",
                           site));
    }
    slot_id_orientation_holder_map_put(&self->holders, id, holder);
}

// orientation.rs:212-236
void orientation_holders_commit(struct orientation_holders *self, struct slice_list *lines) {
    uint8_t mask = self->base;
    for (uint32_t i = 0; i < 4; i++) {
        if (self->excluded.at[i] != 0)
            mask = (uint8_t)(mask & ~(1u << i));
    }
    if (mask == 0) {
        mask = self->base;
        struct u32_u8_pair_list sites = {};
        EACH (entry, self->constraints) {
            if ((entry->key.second & self->base) != self->base)
                PUSH(&sites, entry->key);
        }
        if (!u32_u8_pair_list_set_has(self->conflicts, sites)) {
            PUSH(lines,
                 format("orientationlock conflict at sites (site, mask) {}. Using the allowed mask {}.",
                        orientation_sites_debug(sites), mask));
            u32_u8_pair_list_set_add(&self->conflicts, sites);
        }
    }
    if (self->state.mask != mask) {
        self->state.mask = mask;
        self->state.revision += 1;
    }
}

// orientation.rs:238-275
void orientation_holders_feedback(struct orientation_holders *self, uint8_t base, uint8_t natural,
                                  uint8_t observed, struct slice_list *lines) {
    if (base == self->base && natural == self->natural && observed == self->observed)
        return;
    bool changed = base != self->base;
    if (self->natural != 0 && natural != self->natural) {
        EACH (entry, self->holders) {
            if (entry->value.request.kind == ORIENTATION_REQUEST_NATURAL
                && entry->value.active.kind == ACTIVATION_MASK)
                slot_id_set_add(&self->pending, entry->key);
        }
    }
    self->base = base;
    self->natural = natural;
    self->observed = observed;
    struct slot_id_set pending = TAKE(&self->pending);
    EACH (idp, pending) {
        struct slot_id id = *idp;
        struct orientation_holder *holder = slot_id_orientation_holder_map_get(self->holders, id);
        if (!holder)
            UNREACHABLE("orientation holder of a pending id is missing");
        uint8_t mask = holder->request.kind == ORIENTATION_REQUEST_CURRENT ? observed : natural;
        if (mask == 0) {
            slot_id_set_add(&self->pending, id);
            continue;
        }
        struct activation old = holder->active;
        holder->active = (struct activation){.kind = ACTIVATION_MASK, .mask = mask};
        uint32_t site = holder->site;
        if (old.kind == ACTIVATION_MASK)
            orientation_holders_count(self, site, old.mask, false);
        orientation_holders_count(self, site, mask, true);
        changed = true;
    }
    if (changed)
        orientation_holders_commit(self, lines);
}

// orientation.rs:288-310
struct orientation_option core_engine_core_engine_observe_orientation(struct core_engine_core_engine *self,
                                                                      uint8_t manifest, uint8_t platform,
                                                                      uint8_t natural, uint8_t observed) {
    uint8_t base = (uint8_t)(manifest & platform & ORIENTATION_ALL);
    if (base == 0 || !orientation_single(natural) || (observed != 0 && !orientation_single(observed)))
        return (struct orientation_option){};
    // UIKit attaches its view before opening the launch URL. Seed that first
    // turn with the actual base and observation, without publishing a session yet.
    struct slice_list lines = {};
    orientation_holders_feedback(&self->orientation, base, natural, observed, &lines);
    if (!self->session.some)
        return (struct orientation_option){};
    struct state_session *session = &self->session.value;
    EACH (line, lines)
        state_session_push_log(session, *line);
    return (struct orientation_option){true, self->orientation.state};
}

// orientation.rs:312-325
void core_engine_core_engine_refresh_orientation(struct core_engine_core_engine *self) {
    if (!self->orientation.bound || !self->session.some)
        return;
    struct orientation_holders holders = TAKE(&self->orientation);
    struct slice_list lines = {};
    core_engine_core_engine_revise_orientation(self, &holders, &lines);
    self->orientation = holders;
    if (self->session.some) {
        EACH (line, lines)
            state_session_push_log(&self->session.value, *line);
    }
}
#endif

// orientation.rs:332-343, the `link` closure of revise_orientation
static struct orientation_link orientation_link_of(struct core_engine_core_engine *self,
                                                   struct screen_shown *shown, const struct text_node *row) {
    struct slot_id_option parent = row->layout.some ? row->layout.value.parent : (struct slot_id_option){};
    bool hidden = !row->layout.some || core_engine_core_engine_hidden(self, row, shown);
    bool modal =
        properties_properties_string_eq(&row->properties, STRING_PROPERTY_SEMANTIC_TAG, TEXT("dialog"));
    if (!modal) {
        struct set *carried = properties_properties_carried(&row->properties);
        modal = carried && carried->get(carried->self, GENERATED_PROP_ID_POPOVER) != nullptr;
    }
    return (struct orientation_link){parent, hidden, modal};
}

#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
// orientation.rs:327-437
static void core_engine_core_engine_revise_orientation(struct core_engine_core_engine *self,
                                                       struct orientation_holders *holders,
                                                       struct slice_list *lines) {
    if (!self->session.some)
        UNREACHABLE("orientation revision without a session");
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slice_list_option modals = state_session_open_modals(session);
    struct slice_list open = modals.some ? modals.value : (struct slice_list){};
    struct screen_shown shown = screen_shown_new(open);
    struct slot_id_set stale = {};
    if (!holders->cold && !host_publication_recovering(&self->view.status)) {
        uint32_t previous = holders->seen.count;
        struct slot_id_list edits = core_session_pending_edit_ids(state_session_core(session));
        EXTEND(&holders->seen, edits);
        EACH (idp, holders->seen) {
            struct slot_id id = *idp;
            struct text_node_option row = reader_projection_get(&reader, id);
            struct orientation_ancestor *node = slot_id_orientation_ancestor_map_get(holders->ancestors, id);
            if (node) {
                bool same =
                    row.some
                    && orientation_link_equal(orientation_link_of(self, &shown, &row.value), node->link);
                if (!same)
                    EACH (holder_id, node->holders)
                        slot_id_set_add(&stale, *holder_id);
            }
            struct orientation_holder *before_holder =
                slot_id_orientation_holder_map_get(holders->holders, id);
            struct orientation_request_option now_request = {};
            if (row.some)
                now_request = orientation_request(&row.value);
            bool before = before_holder != nullptr;
            bool now = row.some && now_request.some;
            bool differ = before != now;
            if (before && now)
                differ = before_holder->mount != row.value.mount_generation
                         || !orientation_request_equal(before_holder->request, now_request.value);
            if (differ)
                slot_id_set_add(&stale, id);
        }
        REMOVE(&holders->seen, 0, previous);
        if (host_publication_routed(&self->view.status) || !slice_list_equal(holders->open, open)) {
            EACH (entry, holders->holders)
                slot_id_set_add(&stale, entry->key);
        }
    } else {
        // Finish the fallible walk before touching any latch or journal entry.
        EACH (entry, holders->holders)
            slot_id_set_add(&stale, entry->key);
        struct text_node_slot_id_list_pair_core_fault_result_list rows =
            reader_projection_preorder(&reader, self->view.sites.roots);
        EACH (item, rows) {
            if (!item->ok)
                return;
            if (orientation_request(&item->value.first).some)
                slot_id_set_add(&stale, item->value.first.id);
        }
        holders->seen.count = 0;
        holders->cold = false;
    }
    if (!slice_list_equal(holders->open, open))
        holders->open = slice_list_clone(open);
    if (stale.count == 0)
        return;
    EACH (idp, stale) {
        struct slot_id id = *idp;
        struct orientation_holder_option old = orientation_holders_remove(holders, id);
        struct text_node_option row = reader_projection_get(&reader, id);
        if (!row.some)
            continue;
        struct orientation_request_option request_option = orientation_request(&row.value);
        if (!request_option.some)
            continue;
        struct slot_id_list chain = {};
        struct activation active = {.kind = ACTIVATION_PENDING};
        struct slot_id_option at = {true, id};
        while (at.some) {
            struct slot_id slot = at.value;
            struct text_node_option node = reader_projection_get(&reader, slot);
            if (!node.some) {
                active = (struct activation){.kind = ACTIVATION_HIDDEN};
                break;
            }
            struct orientation_link current = orientation_link_of(self, &shown, &node.value);
            if (current.hidden)
                active.kind = ACTIVATION_HIDDEN;
            else if (current.modal && active.kind != ACTIVATION_HIDDEN)
                active.kind = ACTIVATION_MODAL;
            struct orientation_ancestor *ancestor =
                slot_id_orientation_ancestor_map_entry(&holders->ancestors, slot, nullptr);
            ancestor->link = current;
            slot_id_set_add(&ancestor->holders, id);
            PUSH(&chain, slot);
            at = current.parent;
        }
        struct u32_option node_site = state_session_node_site(session, id);
        uint32_t site = node_site.some ? node_site.value : row.value.number;
        struct orientation_holder holder = {
            .mount = row.value.mount_generation,
            .site = site,
            .request = request_option.value,
            .active = active,
            .chain = chain,
        };
        orientation_holders_activate(holders, id, holder, old, lines);
    }
    orientation_holders_commit(holders, lines);
}
#endif
