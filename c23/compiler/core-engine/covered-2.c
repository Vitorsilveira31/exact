// engine/core-engine/src/covered.rs
#include "core-engine.h"

enum : uint64_t { REMOVED = 4 };

static bool pending_input_row_error(struct pending_input *self, const struct text_node *row,
                                    struct sites_site site);
#if EXACT_NATIVE
static bool covered_row_touches_dialogs(const struct properties_properties *p);
#endif

// The key a row says, where it has an outlet, and whether it is a back action.
struct covered_key_back {
    struct u64_option key;
    bool back;
};

struct covered_moved {
    struct reader_projection *reader;
    const struct pending_change *change;
    const struct publication_state *view;
    const struct helpers_projection *last;
    struct u64_list moved;
    struct u64_list made;
};

static bool covered_key_back_equal(struct covered_key_back a, struct covered_key_back b) {
    return a.key.some == b.key.some && (!a.key.some || a.key.value == b.key.value) && a.back == b.back;
}

static bool covered_back(const struct text_node *row) {
    return properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_BACK).some;
}

static bool covered_outlet_accepts(void *context, struct slot_id id) {
    struct reader_projection *reader = context;
    struct text_node_option row = reader_projection_get(reader, id);
    return row.some && covered_back(&row.value);
}

// Whether one of the ancestors of the row's parent, the parent included, is a back action.
static bool covered_outlet(struct reader_projection *reader, const struct text_node *row) {
    if (!row->layout.some || !row->layout.value.parent.some)
        return false;
    return reader_projection_ancestor(reader, row->layout.value.parent.value, covered_outlet_accepts, reader)
        .some;
}

static struct u64_option covered_parse_key(void *context, struct slice text) {
    (void)context;
    uint64_t key;
    if (!slice_u64(text, &key))
        return (struct u64_option){};
    return (struct u64_option){true, key};
}

static struct covered_key_back covered_says(struct reader_projection *reader, const struct text_node *row) {
    struct covered_key_back said = {};
    struct scene_delta_text_option key =
        properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_KEY);
    if (key.some)
        said.key = scene_delta_text_with_str_u64_option(&key.value, covered_parse_key, nullptr);
    if (said.key.some && !covered_outlet(reader, row))
        said.key = (struct u64_option){};
    said.back = covered_back(row);
    return said;
}

// What the last published revision says of a node.
static struct covered_key_back covered_said(const struct helpers_projection *last, uint32_t node) {
    struct covered_key_back said = {};
    struct u64_u32_pair *entry = u32_u64_u32_pair_map_get(last->keyed.nodes, node);
    if (entry)
        said.key = (struct u64_option){true, entry->first};
    said.back = u32_set_has(last->keyed.backs, node);
    return said;
}

// What the last published revision says of a node held under the slot id, or nothing.
static struct covered_key_back covered_held_says(const struct publication_state *view,
                                                 const struct helpers_projection *last, struct slot_id id) {
    struct u32_option node = node_numbers_held(&view->numbers, id);
    return node.some ? covered_said(last, node.value) : (struct covered_key_back){};
}

// The closure `check` of `moved`: a row that says other than it did when published moves.
static void covered_check(struct covered_moved *m, const struct text_node *row,
                          struct covered_key_back published) {
    struct covered_key_back now = covered_says(m->reader, row);
    if (covered_key_back_equal(now, published))
        return;
    uint64_t keyed = now.key.some ? KEYED : 0;
    uint64_t back = now.back ? COVERED_BACK : 0;
    PUSH(&m->moved, covered_number(row->id));
    PUSH(&m->moved, keyed | back);
    PUSH(&m->moved, now.key.some ? now.key.value : 0);
    if (m->change->parents.count && now.key.some)
        PUSH(&m->made, now.key.value);
}

// The whole epoch: every later revision may move coverage.
static struct u64_list covered_whole(const struct reader_projection *reader) {
    return LIST_OF(struct u64_list, reader_projection_epoch(reader));
}

// covered.rs:352-374
struct published_node_search {
    const struct publication_state *view;
    const struct snapshot_snapshot *scene;
    uint32_t found;
};

static bool published_node_accepts(void *context, struct slot_id at) {
    struct published_node_search *search = context;
    struct u32_option n = node_numbers_held(&search->view->numbers, at);
    if (n.some && snapshot_snapshot_item(search->scene, n.value)) {
        search->found = n.value;
        return true;
    }
    return false;
}

// covered.rs:352-374
uint32_t core_engine_core_engine_published_node(struct core_engine_core_engine *self,
                                                const struct snapshot_snapshot *scene, struct slot_id id,
                                                uint32_t node) {
    if (snapshot_snapshot_item(scene, node))
        return node;
    if (!self->session.some)
        return node;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct published_node_search search = {&self->view, scene, node};
    reader_projection_ancestor(&reader, id, published_node_accepts, &search);
    return search.found;
}

// covered.rs:377-448
struct u64_list core_engine_core_engine_moved(struct core_engine_core_engine *self) {
    if (!self->session.some)
        UNREACHABLE("a booted session");
    struct core_plan_paint_reader core = state_session_style_reader(&self->session.value);
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(&core));
    struct pending_change_option change = {};
    if (!host_publication_recovering(&self->view.status))
        change = core_session_pending_change(core_plan_paint_reader_deref(&core));
    if (!change.some || !self->view.last.some)
        return covered_whole(&reader);
    const struct helpers_projection *last = &self->view.last.value;
    struct covered_moved m = {&reader, &change.value, &self->view, last, {}, {}};

    EACH (id, change.value.created) {
        struct text_node_option row = reader_projection_get(&reader, *id);
        if (row.some)
            covered_check(&m, &row.value, (struct covered_key_back){});
    }
    EACH (row, change.value.updated)
        covered_check(&m, row, covered_held_says(&self->view, last, row->id));
    EACH (id, change.value.removed) {
        struct covered_key_back held = covered_held_says(&self->view, last, *id);
        if (held.key.some || held.back) {
            PUSH(&m.moved, covered_number(*id));
            PUSH(&m.moved, REMOVED);
            PUSH(&m.moved, 0);
        }
    }

    // Of two nodes with one key the first in order is the entry's, and an order that
    // changes may exchange them.
    if (change.value.parents.count) {
        bool repeated = false;
        EACH (nodes, last->keyed.by_key) {
            if (nodes->value.count > 1) {
                repeated = true;
                break;
            }
        }
        if (!repeated) {
            EACH (key, m.made) {
                if (u64_u32_set_map_has(last->keyed.by_key, *key)) {
                    repeated = true;
                    break;
                }
            }
        }
        if (!repeated && m.made.count > 1) {
            SORT(&m.made, u64_order);
            for (uint32_t i = 1; i < m.made.count; i++) {
                if (m.made.at[i - 1] == m.made.at[i]) {
                    repeated = true;
                    break;
                }
            }
        }
        if (repeated)
            return covered_whole(&reader);
    }
    return m.moved;
}

static void covered_count_projected(void *context, struct table_counters *c) {
    const uint64_t *items = context;
    c->pending_projected += *items;
}

// covered.rs:451-485
struct slot_id_set_option core_engine_core_engine_live_coverage(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return (struct slot_id_set_option){};
    struct core_plan_paint_reader core = state_session_style_reader(&self->session.value);
    struct helpers_projection_node_numbers_pair projected = {};
    struct slice error = {};
    if (!publication_state_project(&self->view, &core, &projected, &error))
        return (struct slot_id_set_option){};
    struct scene_tables tables = projected.first.tables;
    const struct core_session *session = core_plan_paint_reader_deref(&core);
    uint64_t projected_items = tables.items.count;
    table_work_table_work_count(core_session_table_work(session), covered_count_projected, &projected_items);

#if EXACT_NATIVE
    struct producer producer = {};
    if (!producer_new(producer_session(&self->view.scene), self->view.generation, &producer, &error))
        return (struct slot_id_set_option){};
    struct scene_revision_option revision = {};
    if (!producer_walked(&producer, tables, &revision, &error))
        return (struct slot_id_set_option){};
    const struct snapshot_snapshot *scene = producer_snapshot(&producer);
    struct u32_list nodes = {};
    EACH (entry, snapshot_snapshot_entries(scene)) {
        if ((*entry)->first.node != 0)
            PUSH(&nodes, (*entry)->first.node);
    }
    struct u64_scene_covered_slice_pair_map covered = scene_covered_of(&scene->sides);
    EACH (row, covered) {
        if (row->value.first.node != 0)
            PUSH(&nodes, row->value.first.node);
    }
    RETAIN(node, &nodes, snapshot_snapshot_inert(scene, *node));
#else
    struct u32_list nodes = {};
    struct scene_entry_list entries = {};
    EACH (entry, tables.sides.entries)
        PUSH(&entries, entry->value.first);
    struct u32_set roots = snapshot_snapshot_covered_entry_roots(entries);
    EACH (root, roots)
        PUSH(&nodes, *root);
#endif

    struct reader_projection reader = core_session_reader(session);
    struct slot_id_set set = {};
    EACH (node, nodes) {
        struct slot_id_option id = node_numbers_resolve(&projected.second, &reader, *node);
        if (id.some)
            slot_id_set_add(&set, id.value);
    }
    return (struct slot_id_set_option){true, set};
}

#if EXACT_NATIVE
// The navigation of a native bar, if the plan has one.
static const struct core_engine_navigation_navigation *covered_nav(const struct helpers_projection *last) {
    return navigation_with_bar_4294967295_core_engine_navigation_navigation_ref(
        last->nav.some ? &last->nav.value : nullptr);
}
#endif

static bool covered_flag_is(const struct properties_properties *p, uint16_t prop) {
    struct bool_option flag = properties_properties_flag(p, prop);
    return flag.some && flag.value;
}

#if EXACT_NATIVE
static bool covered_is_text(const struct properties_properties *p, enum string_property prop,
                            struct slice text) {
    struct scene_delta_text_option value = properties_properties_string(p, prop);
    return value.some && slice_equal(value.value.value, text);
}

static bool covered_href_valid(void *context, struct slice text) {
    (void)context;
    return translate_href(text);
}

static bool covered_is_watched(void *context, struct slice text) {
    const struct core_engine_navigation_navigation *const *nav = context;
    return slice_set_has((*nav)->watched_names, text);
}

// Whether the row's id names a bar's watched name.
static bool covered_id_watched(const struct properties_properties *p,
                               const struct core_engine_navigation_navigation *nav) {
    struct scene_delta_text_option id = properties_properties_string(p, STRING_PROPERTY_ID);
    const struct core_engine_navigation_navigation *watched = nav;
    return id.some && scene_delta_text_with_str_bool(&id.value, covered_is_watched, &watched);
}
#endif

// covered.rs:499-516
static bool pending_input_row_error([[maybe_unused]] struct pending_input *self, const struct text_node *row,
                                    struct sites_site site) {
#if CORE_ENGINE_DEVELOPMENT
    EACH (colour, self->view->sites.unsupported_colours) {
        if (colour->first == site.declaration)
            return true;
    }
#endif
#if EXACT_NATIVE
    struct scene_delta_text_option href =
        properties_properties_string(&row->properties, STRING_PROPERTY_HREF);
    if (href.some && !scene_delta_text_with_str_bool(&href.value, covered_href_valid, nullptr))
        return true;
#endif
    return site.node_type == GENERATED_NODE_TYPE_HEAD
           || (!properties_properties_role(&row->properties).some
               && properties_properties_string(&row->properties, STRING_PROPERTY_ROLE_TOKENS).some);
}

static bool covered_dup_keys(const struct helpers_projection *last) {
    EACH (nodes, last->keyed.by_key) {
        if (nodes->value.count > 1)
            return true;
    }
    return false;
}

// covered.rs:550-569
struct u32_option pending_input_independent(struct pending_input *self, struct slot_id id) {
    struct u32_option node = node_numbers_held(&self->view->numbers, id);
    if (!node.some)
        return (struct u32_option){};
    const struct scene_item *item = snapshot_snapshot_item(self->scene, node.value);
    if (!item || item->node.kind == SCENE_KIND_HEAD)
        return (struct u32_option){};
#if EXACT_NATIVE
    if (self->last->nav.some) {
        if (!self->bars.some)
            self->bars = (struct bar_reads_option){
                true, bar_reads_new(&self->last->nav.value, &self->last->tables.sides, self->scene)};
        if (bar_reads_touch(&self->bars.value, node.value))
            return (struct u32_option){};
    }
    if (self->view->sites.dialogs
        && (dialogs_has_dialog_binding(&self->last->dialogs, node.value)
            || dialogs_in_dialog(&self->last->dialogs, self->scene, node.value)))
        return (struct u32_option){};
#endif
    return (struct u32_option){true, node.value};
}

// covered.rs:519-548
bool pending_input_preserves(struct pending_input *self, struct pending_item item) {
    if (item.kind == PENDING_ITEM_CREATED)
        return pending_input_row(self, item.created, true);
    if (item.kind == PENDING_ITEM_UPDATED)
        return pending_input_row(self, item.updated, false);
    if (item.kind == PENDING_ITEM_PARENT) {
        if (!pending_input_independent(self, item.parent).some)
            return false;
        if (!self->dup_keys.some)
            self->dup_keys = (struct bool_option){true, covered_dup_keys(self->last)};
        return !self->dup_keys.value;
    }
    struct u32_option node = pending_input_independent(self, item.removed);
    if (!node.some)
        return false;
#if EXACT_NATIVE
    const struct core_engine_navigation_navigation *nav = covered_nav(self->last);
    if (nav) {
        const struct nav_node *named = u32_nav_node_map_get(nav->nodes, node.value);
        if (!named)
            return false;
        struct u32_option parent = snapshot_snapshot_parent(self->scene, node.value);
        if ((named->props.name.some && slice_set_has(nav->watched_names, named->props.name.value))
            || (parent.some && u32_nav_route_map_has(nav->routes, parent.value)))
            return false;
    }
#endif
    const struct scene_item *item_at = snapshot_snapshot_item(self->scene, node.value);
    if (!item_at)
        return false;
    return !helpers_keyed_holds(&self->last->keyed, node.value) && (item_at->node.flags & AUTHOREDINERT) == 0;
}

#if EXACT_NATIVE
static bool covered_href_same(void *context, struct slice text) {
    return slice_equal(text, *(struct slice *)context);
}

static bool covered_is_alertdialog(void *context, struct slice role) {
    (void)context;
    return native_tables_is_alertdialog_role(role);
}
#endif

// covered.rs:571-649
bool pending_input_row(struct pending_input *self, const struct text_node *row, bool created) {
    struct scene_kind_sites_site_pair_option found =
        publication_sites_site(&self->view->sites, self->core->core, row->id);
    if (!found.some)
        return false;
    enum scene_kind kind = found.value.first;
    struct sites_site site = found.value.second;
    const struct properties_properties *p = &row->properties;
    if (helpers_navigates(row) || pending_input_row_error(self, row, site))
        return false;
#if EXACT_NATIVE
    if (self->view->sites.dialogs && covered_row_touches_dialogs(p))
        return false;
#endif
    bool inert = covered_flag_is(p, GENERATED_PROP_ID_INERT);
    struct slot_id_option parent = row->layout.some ? row->layout.value.parent : (struct slot_id_option){};
    if (created) {
        // The parent splice checks where the new subtree attaches.
#if EXACT_NATIVE
        const struct core_engine_navigation_navigation *nav = covered_nav(self->last);
        if (nav
            && (properties_properties_string(p, STRING_PROPERTY_NAVIGATION_BAR).some
                || properties_properties_string(p, STRING_PROPERTY_NAVIGATION_SCROLL).some
                || covered_is_text(p, STRING_PROPERTY_SEMANTIC_TAG, TEXT("header"))
                || covered_id_watched(p, nav)))
            return false;
#endif
        return !inert && parent.some;
    }
    struct u32_option node = pending_input_independent(self, row->id);
    if (!node.some)
        return false;
    const struct scene_item *item = snapshot_snapshot_item(self->scene, node.value);
    if (!item)
        return false;
    const struct scene_node *published = &item->node;
    bool hidden = site.hidden;
    bool disabled = covered_flag_is(p, GENERATED_PROP_ID_DISABLED)
                    || (!EXACT_ANDROID_CANVAS && helpers_read_only_picker(kind, p));
    if (helpers_keyed_holds(&self->last->keyed, node.value))
        return false;

    struct u32_option scene_parent = snapshot_snapshot_parent(self->scene, node.value);
    bool parent_differs = scene_parent.some;
    if (parent.some) {
        struct u32_option held_parent = node_numbers_held(&self->view->numbers, parent.value);
        parent_differs = !scene_parent.some || !held_parent.some || held_parent.value != scene_parent.value;
    }
    if (parent_differs || (inert || hidden) != ((published->flags & AUTHOREDINERT) != 0)
        || disabled != ((published->flags & FLAG_DISABLED) != 0))
        return false;

    if (site.node_type == GENERATED_NODE_TYPE_CONTROL) {
        struct scene_kind_sites_site_pair current = {};
        struct core_fault error = {};
        if (!publication_sites_kind(self->view->sites.plan, site, row, self->view->sites.hidden_text,
                                    &current, &error))
            return false;
        if ((uint32_t)current.first != published->kind)
            return false;
    }

#if EXACT_NATIVE
    struct u64_scene_href_slice_pair_map hrefs = scene_href_of(&self->scene->sides);
    const struct scene_href_slice_pair *href_row = u64_scene_href_slice_pair_map_get(hrefs, node.value);
    struct slice published_href = href_row ? href_row->second : (struct slice){};
    struct scene_delta_text_option href = properties_properties_string(p, STRING_PROPERTY_HREF);
    bool same_href = href.some
                         ? scene_delta_text_with_str_bool(&href.value, covered_href_same, &published_href)
                         : published_href.length == 0;
    struct extended_option extended =
        core_session_reader_extended(core_plan_paint_reader_deref(self->core), row->id);
    bool interactive =
        (extended.some && extended.value.interactive.some) ? extended.value.interactive.value : true;
    struct u64_scene_effect_slice_pair_map effects = scene_effect_of(&self->scene->sides);
    const struct scene_effect_slice_pair *effect = u64_scene_effect_slice_pair_map_get(effects, node.value);
    bool effect_interactive = effect ? effect->first.interactive != 0 : true;
    if (!same_href || interactive != effect_interactive)
        return false;

    const struct core_engine_navigation_navigation *nav = covered_nav(self->last);
    if (nav) {
        struct nav_update update = {};
        struct slice error = {};
        if (!core_engine_navigation_navigation_extract(node.value, row, site, self->view->sites.plan,
                                                       (struct u32_list_option){}, &update, &error))
            return false;
        const struct nav_node *old = u32_nav_node_map_get(nav->nodes, node.value);
        if (update.route.some || !old || !nav_props_equal(&old->props, &update.props))
            return false;
    }
#endif
    return true;
}

#if EXACT_NATIVE
// covered.rs:653-659
static bool covered_row_touches_dialogs(const struct properties_properties *p) {
    if (covered_is_text(p, STRING_PROPERTY_SEMANTIC_TAG, TEXT("dialog")))
        return true;
    struct scene_delta_text_option role = properties_properties_string(p, STRING_PROPERTY_ROLE_TOKENS);
    if (role.some && scene_delta_text_with_str_bool(&role.value, covered_is_alertdialog, nullptr))
        return true;
    return properties_properties_string(p, STRING_PROPERTY_ID).some || native_has_dialog_prop(p);
}
#endif
