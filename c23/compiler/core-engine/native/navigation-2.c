// engine/core-engine/src/native/navigation.rs
#include "../core-engine.h"

// Decided by the platform: the AppKit host and the Android canvas draw no leading titles, and the Android canvas
// draws no segments.
#define LEADING_TITLES                                                                                       \
    ((!EXACT_CORE_PRODUCT || EXACT_LEADING_TITLES) && !EXACT_HOST_APPKIT && !EXACT_ANDROID_CANVAS)
#define TITLE_SEGMENTS ((!EXACT_CORE_PRODUCT || EXACT_TITLE_SEGMENTS) && !EXACT_ANDROID_CANVAS)

#if EXACT_NATIVE
// The side table of a scene table, which `publication_side` and `publication_insert` take with the row.
static const struct side *navigation_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

// The live row of a host number.
static struct text_node_option number_row(const struct reader_projection *reader,
                                          const struct node_numbers *numbers, uint32_t number) {
    struct slot_id_option slot = node_numbers_resolve(numbers, reader, number);
    return slot.some ? reader_projection_get(reader, slot.value) : (struct text_node_option){};
}

static bool implicit_background_of(const struct core_engine_navigation_navigation *self, uint32_t id) {
    const struct nav_node *node = u32_nav_node_map_get(self->nodes, id);
    return node && node->props.implicit_background;
}

static bool column_route_listed(const struct core_engine_navigation_navigation *self, uint32_t route) {
    EACH (listed, self->column_routes)
        if (*listed == route)
            return true;
    return false;
}

// Whether a carried property is text equal to `word`.
static bool carried_str_is(struct set *props, enum generated_prop_id id, struct slice word) {
    const struct columns_value *value = props->get(props->self, id);
    return value && value->kind == COLUMNS_VALUE_STR && scene_delta_text_equal_slice(&value->str, word);
}

// Whether a carried property holds text, whatever the text says.
static bool carried_is_str(struct set *props, enum generated_prop_id id) {
    const struct columns_value *value = props->get(props->self, id);
    return value && value->kind == COLUMNS_VALUE_STR;
}

struct search_results_context {
    const struct core_engine_navigation_navigation *self;
    uint32_t route;
    uint32_t header;
    struct slice_option watched;
};

// The results of a search field: the one child of its route that carries the name its controls name, when
// the child is not hidden.
static uint32_t search_results_read(void *context, struct slice name) {
    struct search_results_context *c = context;
    if (!name.length)
        return 0;
    c->watched = (struct slice_option){true, name};
    const struct nav_node *parent = u32_nav_node_map_get(c->self->nodes, c->route);
    uint32_t found = 0;
    uint32_t matches = 0;
    EACH (id, parent->children) {
        if (*id == c->header || u32_nav_route_map_has(c->self->routes, *id))
            continue;
        const struct nav_node *child = u32_nav_node_map_get(c->self->nodes, *id);
        if (!child || !child->props.name.some || !slice_equal(child->props.name.value, name))
            continue;
        if (++matches == 2)
            return 0;
        found = *id;
    }
    if (matches != 1)
        return 0;
    return u32_nav_node_map_get(c->self->nodes, found)->props.facts & FACT_HIDDEN ? 0 : found;
}

static struct u32_option grabber_read(void *context, struct slice name) {
    (void)context;
    return native_tables_grabber(name);
}

struct sheet_index_context {
    const struct plan *plan;
    const struct routes_row *route;
};

// The stop that a detent request names: the first stop for an empty request.
static struct size_option sheet_index_read(void *context, struct slice word) {
    const struct sheet_index_context *c = context;
    if (word.length)
        return plan_sheet_stop(c->plan, c->route, word);
    if (plan_sheet_stops(c->plan, c->route).count)
        return (struct size_option){true, 0};
    return (struct size_option){};
}

// The detent of a sheet that is presented from `key` (1-based, and the request's serial), and the grabber of
// the sheet, which is written to `grabber` when the sheet names one.
static struct u32_u32_pair_option sheet_selection(const struct plan *plan,
                                                  const struct reader_projection *reader,
                                                  const struct node_numbers *numbers,
                                                  const struct scene_sides *sides, const struct nav_route *r,
                                                  uint64_t key, uint32_t *grabber) {
    const struct scene_entry_slice_pair *held = u64_scene_entry_slice_pair_map_get(sides->entries, key);
    if (!held)
        return (struct u32_u32_pair_option){};
    struct scene_entry entry = held->first;
    if (entry.node != r->node || entry.presentation != SCENE_PRESENTATION_SHEET)
        return (struct u32_u32_pair_option){};
    if (!entry.route || entry.route > plan->routes.count)
        return (struct u32_u32_pair_option){};
    const struct routes_row *route = &plan->routes.at[entry.route - 1];
    struct text_node_option row = number_row(reader, numbers, r->node);
    if (!row.some)
        return (struct u32_u32_pair_option){};
    struct set *props = properties_properties_carried(&row.value.properties);
    if (!props)
        return (struct u32_u32_pair_option){};
    const struct columns_value *grab = props->get(props->self, GENERATED_PROP_ID_NAVIGATION_GRABBER);
    if (grab && grab->kind == COLUMNS_VALUE_STR) {
        struct u32_option word = scene_delta_text_with_str_u32_option(&grab->str, grabber_read, nullptr);
        *grabber = word.some ? word.value : 0;
    }
    const struct columns_value *request =
        props->get(props->self, GENERATED_PROP_ID_NAVIGATION_SELECTED_DETENT);
    if (!request || request->kind != COLUMNS_VALUE_STR)
        return (struct u32_u32_pair_option){};
    struct sheet_index_context ctx = {plan, route};
    struct size_option index = scene_delta_text_with_str_size_option(&request->str, sheet_index_read, &ctx);
    if (!index.some)
        return (struct u32_u32_pair_option){};
    uint32_t serial = 0;
    const struct columns_value *detent = props->get(props->self, GENERATED_PROP_ID_NAVIGATION_DETENT_REQUEST);
    if (detent && detent->kind == COLUMNS_VALUE_INT && detent->int_ >= 0 && detent->int_ <= UINT32_MAX)
        serial = detent->int_;
    return (struct u32_u32_pair_option){true, {(uint32_t)index.value + 1, serial}};
}

// navigation.rs:322-577
bool core_engine_navigation_navigation_publish(struct core_engine_navigation_navigation *self,
                                               const struct reader_projection *reader,
                                               const struct node_numbers *numbers, struct scene_sides *sides,
                                               struct u64_set pushed, const struct plan *plan,
                                               struct u32_slice_pair_list *out, struct slice *error) {
    sides->chrome = (struct u64_chrome_slice_pair_map){};
    sides->chrome_items = (struct u64_chrome_item_slice_pair_map){};
    sides->covered = (struct u64_scene_covered_slice_pair_map){};
    sides->route_sources = (struct u64_route_source_slice_pair_map){};
#if EXACT_ROUTE_FLIGHTS
    shared_names_publish(&self->shared, reader, numbers, sides);
#endif
    self->last_pushed = u64_set_clone(pushed);
    self->watched_names = (struct slice_set){};
    struct u32_slice_pair_list backs = {};
    EACH (entry, self->routes) {
        const struct nav_route *r = &entry->value;
        if (r->source_selector.some && r->source_selector.value.length) {
            struct slice name = r->source_selector.value;
            slice_set_add(&self->watched_names, name);
            struct u32_option source =
                core_engine_navigation_navigation_source_beneath(self, reader, numbers, r, name, sides);
            if (source.some) {
                struct route_source row = route_source_new(r->node, source.value);
                publication_insert(navigation_side(SCENE_TABLE_ROUTE_SOURCE), sides, &row, (struct slice){});
            }
        }
        uint32_t scroll = 0;
        if (r->scroll_selector.some) {
            struct slice name = r->scroll_selector.value;
            slice_set_add(&self->watched_names, name);
            struct u32_set *candidates = slice_u32_set_map_get(self->names, name);
            if (candidates) {
                struct slot_id_option target = node_numbers_resolve(numbers, reader, r->node);
                bool found = false;
                uint32_t id = 0;
                EACH (node, *candidates) {
                    if (!target.some || !navigation_node_in_subtree(reader, numbers, *node, target.value))
                        continue;
                    if (found) {
                        *error = format(
                            "navigationScroll `{}` names multiple nodes in its route; give exactly one "
                            "scroll node that id",
                            name);
                        return false;
                    }
                    found = true;
                    id = *node;
                }
                if (found) {
                    if (!u32_nav_node_map_get(self->nodes, id)->props.scrolls) {
                        *error = format("navigationScroll `{}` is not a scroll node; name a scroll", name);
                        return false;
                    }
                    scroll = id;
                }
            }
        }
        // Resolve the nearest enclosing `navigationBack` selector along this route's own ancestor chain (e.g. its
        // outlet `<main navigationBack="back">`) without leaking selectors across unrelated outlets.
        struct slice_option ancestor_back = {};
        if (!(r->back.some && r->back.value.length)) {
            struct text_node_option row = number_row(reader, numbers, r->node);
            struct slot_id_option cur = {};
            if (row.some && row.value.layout.some)
                cur = row.value.layout.value.parent;
            while (cur.some) {
                row = reader_projection_get(reader, cur.value);
                if (!row.some)
                    break;
                struct slice_option back = {};
                struct core_fault fault = {};
                if (properties_properties_owned(&row.value.properties, STRING_PROPERTY_NAVIGATION_BACK, &back,
                                                &fault)
                    && back.some && back.value.length) {
                    ancestor_back = back;
                    break;
                }
                cur = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
            }
        }
        struct slice_option route_back = r->back.some && r->back.value.length ? r->back : ancestor_back;
        uint32_t back = 0;
        if (EXACT_INVOKERS && route_back.some && self->modal_back) {
            PUSH(&backs, ((struct u32_slice_pair){r->node, route_back.value}));
        } else if (route_back.some) {
            slice_set_add(&self->watched_names, route_back.value);
            back =
                core_engine_navigation_navigation_find_back_control(self, r->node, route_back.value, sides);
        }
        struct route_tree tree = {self->nodes, route_back};
        bool route_pushed = r->key.some && u64_set_has(pushed, r->key.value);
        // The navigation root can carry the key of its top page. Only a page has a bar, so the root draws its own
        // header and toolbar. A Mac window has a toolbar without a page.
        bool page = true;
        if (r->key.some) {
            const struct scene_entry_slice_pair *top =
                u64_scene_entry_slice_pair_map_get(sides->entries, r->key.value);
            if (top)
                page = top->first.node == r->node || (EXACT_HOST_APPKIT && top->first.node == 0);
        }
        struct header_shape_u32_option shape = {};
        if (page)
            shape = bars_header_bar(&tree, r->node, route_pushed);
        uint32_t bar = (uint32_t)bars_bar_of(!page || r->mode == 1, shape.some, route_pushed, true);
        uint32_t header = shape.some ? shape.value.header : 0;
        bool large = shape.some && shape.value.level == 1;
        struct u32_option heading = shape.some ? shape.value.heading : (struct u32_option){};
        uint32_t subtitle = shape.some && shape.value.subtitle.some ? shape.value.subtitle.value : 0;
        uint32_t title_mode = 0;
        if (large)
            title_mode = 1;
        else if (LEADING_TITLES
                 // The segments take the title's place.
                 && !(TITLE_SEGMENTS && shape.some && shape.value.segments.some) && heading.some
                 && u32_nav_node_map_get(self->nodes, heading.value)->props.leading_title)
            title_mode = 2;
        uint32_t title_weight = 0;
        if (heading.some) {
            struct text_node_option row = number_row(reader, numbers, heading.value);
            if (row.some && row.value.layout.some
                && text_presentation_own_weight(row.value.layout.value.text))
                title_weight = row.value.layout.value.text.start.weight;
        }
        struct slice title = {};
        if (heading.some) {
            const struct scene_text_slice_pair *text =
                u64_scene_text_slice_pair_map_get(sides->texts, heading.value);
            if (text) {
                struct slice collapsed = whitespace_collapse_normal(text->second);
                if (collapsed.length)
                    title = collapsed;
            }
        }
        if (header != 0 && bar != BARS_BAR_HIDDEN) {
            if (!self->drawn_bars) {
                struct scene_covered covered = scene_covered_new(header, 1);
                publication_side(navigation_side(SCENE_TABLE_COVERED), sides, &covered);
            }
            if (shape.some) {
                const struct header_shape_u32 *s = &shape.value;
                // A field keeps its own value, traits and input target. The bar row identifies the one header
                // whose cover the native editor can cross.
                if (s->search.some) {
                    uint32_t id = s->search.value;
                    bool disabled = u32_nav_node_map_get(self->nodes, id)->props.disabled;
                    struct u32_u32_slice_option_triple search = core_engine_navigation_navigation_search_item(
                        self, reader, numbers, id, r->node, header);
                    if (search.third.some)
                        slice_set_add(&self->watched_names, search.third.value);
                    struct chrome_item item = chrome_item_new(
                        id, r->node, header, 0, ((uint32_t)disabled << 1) | search.first, search.second);
                    publication_insert(navigation_side(SCENE_TABLE_CHROME_ITEM), sides, &item,
                                       navigation_encode_chrome_spec(TEXT(""), TEXT(""), TEXT("")));
                }
                if (TITLE_SEGMENTS && s->segments.some)
                    core_engine_navigation_navigation_publish_segments(self, sides, s->segments.value,
                                                                       r->node, header);
                for (uint32_t flags = 0; flags < 2; flags++) {
                    const struct u32_list *ids = flags ? &s->trailing : &s->leading;
                    for (size_t ordinal = 0; ordinal < ids->count; ordinal++) {
                        uint32_t id = ids->at[ordinal];
                        struct chrome_item_slice_pair_option found =
                            core_engine_navigation_navigation_bar_item(self, sides, id, r->node, header,
                                                                       ordinal, flags);
                        if (!found.some)
                            continue;
                        struct chrome_item item = found.value.first;
                        struct text_node_option row = number_row(reader, numbers, id);
                        if ((!EXACT_CORE_PRODUCT || EXACT_HEADER_DEFAULT) && row.some
                            && native_is_return_default(&row.value.properties))
                            item.flags |= 1u << 12;
                        publication_insert(navigation_side(SCENE_TABLE_CHROME_ITEM), sides, &item,
                                           found.value.second);
                    }
                }
            }
        }
        if (page && !self->drawn_bars) {
            bool search = bar != BARS_BAR_HIDDEN && (!shape.some || !shape.value.search.some);
            core_engine_navigation_navigation_publish_toolbar(self, reader, numbers, sides, r->node, search);
        }
        uint32_t implicit_backgrounds = 0;
        const struct scene_entry_slice_pair *column_entry =
            r->key.some ? u64_scene_entry_slice_pair_map_get(sides->entries, r->key.value) : nullptr;
        if (column_entry && column_entry->first.node == r->node
            && column_route_listed(self, column_entry->first.route))
            implicit_backgrounds =
                implicit_background_of(self, r->node) | (implicit_background_of(self, scroll) << 1);
        uint32_t grabber = 0;
        struct u32_u32_pair_option sheet =
            r->key.some ? sheet_selection(plan, reader, numbers, sides, r, r->key.value, &grabber)
                        : (struct u32_u32_pair_option){};
        uint32_t selected = sheet.some ? sheet.value.first : 0;
        uint32_t serial = sheet.some ? sheet.value.second : 0;
        struct chrome chrome_row =
            chrome_new(r->node, bar, r->mode, title_mode, scroll, header, back, title_weight, subtitle,
                       implicit_backgrounds, selected, serial, grabber);
        publication_insert(navigation_side(SCENE_TABLE_CHROME), sides, &chrome_row, title);
    }
    *out = backs;
    return true;
}

// An unresolved relation still declares placement. Its controller may already be active when the app first
// mounts the result list.
// navigation.rs:581-633
struct u32_u32_slice_option_triple core_engine_navigation_navigation_search_item(
    const struct core_engine_navigation_navigation *self, const struct reader_projection *reader,
    const struct node_numbers *numbers, uint32_t field, uint32_t route, uint32_t header) {
    struct text_node_option row = number_row(reader, numbers, field);
    if (!row.some)
        return (struct u32_u32_slice_option_triple){};
    uint32_t sticky =
        row.value.layout.some && layout_output_sticky_field_top(row.value.layout.value) ? 1u << 8 : 0;
    struct set *props = properties_properties_carried(&row.value.properties);
    if (!props)
        return (struct u32_u32_slice_option_triple){sticky};
    uint32_t stacked =
        carried_str_is(props, GENERATED_PROP_ID_SEARCH_BAR_PLACEMENT, TEXT("stacked")) ? 1u << 16 : 0;
    uint32_t flags = sticky | stacked | (carried_is_str(props, GENERATED_PROP_ID_INPUT_MODE) ? 1u << 3 : 0)
                     | (carried_is_str(props, GENERATED_PROP_ID_AUTOCORRECT) ? 1u << 4 : 0);
    if (!carried_str_is(props, GENERATED_PROP_ID_SEARCH_RESULTS_PLACEMENT, TEXT("detail")))
        return (struct u32_u32_slice_option_triple){flags};
    flags |= 4;
    const struct columns_value *name = props->get(props->self, GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS);
    if (!name || name->kind != COLUMNS_VALUE_STR)
        return (struct u32_u32_slice_option_triple){flags};
    struct search_results_context ctx = {self, route, header, {}};
    uint32_t results = scene_delta_text_with_str_u32(&name->str, search_results_read, &ctx);
    return (struct u32_u32_slice_option_triple){flags, results, ctx.watched};
}

// navigation.rs:635-668
struct slice_slice_slice_triple core_engine_navigation_navigation_chrome_item_spec(
    const struct core_engine_navigation_navigation *self, uint32_t node, const struct scene_sides *sides) {
    struct slice label = {};
    const struct scene_label_slice_pair *label_row = u64_scene_label_slice_pair_map_get(sides->labels, node);
    if (label_row)
        label = whitespace_collapse_normal(label_row->second);
    struct slice_list texts = {};
    struct slice symbol = {};
    struct u32_list stack = {};
    PUSH(&stack, node);
    uint32_t *top;
    while ((top = POP(&stack))) {
        uint32_t cur = *top;
        const struct nav_node *nav_node = u32_nav_node_map_get(self->nodes, cur);
        if (!nav_node)
            continue;
        if (nav_node->props.facts & (FACT_HIDDEN | FACT_LAYER))
            continue;
        if (!symbol.length && nav_node->props.symbol.some && nav_node->props.symbol.value.length)
            symbol = nav_node->props.symbol.value;
        const struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(sides->texts, cur);
        if (text) {
            struct slice collapsed = whitespace_collapse_normal(text->second);
            if (collapsed.length)
                PUSH(&texts, collapsed);
        }
        EACH_BACK (child, nav_node->children)
            PUSH(&stack, *child);
    }
    return (struct slice_slice_slice_triple){slice_join(texts, TEXT(" ")), symbol, label};
}

// Length-prefixed UTF-8 encoding (`<tlen>:<title><slen>:<symbol><llen>:<label>`) so arbitrary authored text
// (including `U+0000`) round-trips unambiguously across the scene wire.
// navigation.rs:671-683
struct slice navigation_encode_chrome_spec(struct slice title, struct slice symbol, struct slice label) {
    return format("{}:{}{}:{}{}:{}", title.length, title, symbol.length, symbol, label.length, label);
}
#endif
