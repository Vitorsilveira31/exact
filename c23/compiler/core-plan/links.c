// engine/core-plan/src/links.rs
#include "shared.h"
#include "../core-data/profiles.h"

// The region rows of this program: UNREAD_ROWS | GUARD_CALLS | COMPONENTS | HIDDEN_TEXT | TIMERS.
static const uint32_t REGION_ROWS = CORE_PLAN_LINKS_REGION_ROWS;

// links.rs:297-304
bool links_router(const struct plan *plan, struct core_route_routes *routes, const struct plan_value *value) {
    (void)plan;
    return core_route_routes_router(routes, value).some;
}

// links.rs:400-425
static bool links_reconcile(
    struct core_turn *turn, struct slot_id parent, struct core_tree_node_plan_value_list rows,
    const struct instances_instances_plan_value *old, struct instances_instances_plan_value *live,
    const struct siblings_plan_value *siblings,
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id,
                    const struct plan_value *, struct core_fault *error),
    void *context,
    struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *,
                                                const struct named_named *),
    struct core_fault *error) {
    return tree_reconcile_siblings(siblings, turn, parent, rows, old, live, plan_value_text, links_held,
                                   publish, context, literals, error);
}

// links.rs:434-436
static bool links_render(struct any program, const struct plan *p, struct core_eval_scope *scope,
                         const struct instances_instances_plan_value *live,
                         struct slice_u32_plan_value_map_map locals, struct sole *hook,
                         struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                         struct trap *error) {
    struct forest *forest = nullptr;
    return links_forest(program, &forest, error)
           && forest_render(forest, p, scope, live, locals, hook, out, error);
}

// links.rs:431
bool links_shape(
    const struct plan *p,
    const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
    const struct column_link *columns, struct slice *error) {
    return regions_check(false, REGION_ROWS, p, styles, columns, error);
}

// links.rs:43-48
struct source_links source_links_with_geometry(const struct source_links *self) {
    struct source_links out = *self;
    out.geometry = geometry_project;
    return out;
}

// links.rs:51-56
struct source_links source_links_with_viewport(const struct source_links *self) {
    struct source_links out = *self;
    out.viewport = viewport_project;
    return out;
}

// links.rs:72-77
struct source_links source_links_with_split_reads(const struct source_links *self) {
    struct source_links out = *self;
    out.viewport = viewport_project_splits;
    return out;
}

// links.rs:81-86
struct source_links source_links_with_terminal_surface(const struct source_links *self) {
    struct source_links out = *self;
    out.terminal_surface = terminal_surface_project;
    return out;
}

// links.rs:90-99
struct source_links source_links_with_host_facts(const struct source_links *self) {
    struct source_links out = *self;
    out.host_facts = self->page ? host_facts_project_with_page : host_facts_project;
    return out;
}

// links.rs:102-115
struct source_links source_links_with_page(const struct source_links *self) {
    if (self->page)
        return *self;
    struct source_links out = *self;
    out.page = true;
    out.host_facts = self->host_facts ? host_facts_project_with_page : host_facts_project_page;
    return out;
}

// links.rs:117-119
bool source_links_reads_page(const struct source_links *self) {
    return self->page;
}

// links.rs:123-128
struct source_links source_links_with_accounts(const struct source_links *self) {
    struct source_links out = *self;
    out.accounts = true;
    return out;
}

// links.rs:131-136
struct source_links source_links_with_public_account(const struct source_links *self) {
    struct source_links out = *self;
    out.public_account = true;
    return out;
}

// links.rs:138-157
struct source_links source_links_select(struct source_links self) {
    // A custom combination is passed to link_selected_link at mount, where the flags are available.
    self.lower = nullptr;
    if (!self.paginated && !self.failures && !self.mutation_owners && self.members == LINK_MEMBERS_NONE)
        self.lower = !self.sends ? link_reads : self.calls ? link_sources : link_http_sends;
    else if (self.paginated && self.failures && self.mutation_owners && self.calls
             && self.members == LINK_MEMBERS_CALLS)
        self.lower = link_lower;
    return self;
}

// links.rs:175-178
struct source_links source_links_with_pages(struct source_links self) {
    self.paginated = true;
    return source_links_select(self);
}

// links.rs:190-192
bool source_links_has_schedule(const struct source_links *self) {
    return self->schedule;
}

// links.rs:195-212
static const struct source_links READS_VALUE = {
    .lower = link_reads,
};
const struct source_links *const LINKS_READS = &READS_VALUE;

// links.rs:213-218
static const struct source_links CALL_SENDS_VALUE = {
    .lower = link_sources,
    .sends = true,
    .calls = true,
};
const struct source_links *const CALL_SENDS = &CALL_SENDS_VALUE;

// links.rs:224-227
static const struct source_links SOURCES_VALUE = {
    .lower = link_sources,
    .sends = true,
    .calls = true,
    .schedule = true,
};
const struct source_links *const LINKS_SOURCES = &SOURCES_VALUE;

// links.rs:228-236
static const struct source_links DYNAMIC_SOURCES_VALUE = {
    .visit_inputs = visits_frame,
    .members = LINK_MEMBERS_CALLS,
    .paginated = true,
    .failures = true,
    .mutation_owners = true,
    .lower = link_lower,
    .sends = true,
    .calls = true,
    .schedule = true,
};
const struct source_links *const DYNAMIC_SOURCES = &DYNAMIC_SOURCES_VALUE;

// links.rs:266-272
const struct theme_link LINKS_THEME = {
    .colour = theme_colour,
    .open = session_theme_open,
    .themed = theme_themed,
    .contextual = false,
};

// links.rs:274-276
bool links_needs_layout(const struct plan *p) {
    return p->nodes.count > 0 || p->regions.count > 0;
}

// links.rs:291-291
const struct route_links LINKS_ROUTES = {
    .launch = core_route_routes_from_launch,
    .operations = &ROUTE_OPS,
    .router = links_router,
};

// links.rs:294-294
bool (*const LAUNCH_ROOTED)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out,
                            struct slice *error) = core_route_routes_from_launch_rooted;

// links.rs:297-304
struct route_links route_links_selected(void) {
    return LINKS_ROUTES;
}

// links.rs:306-309
bool route_links_admits(const struct route_links *self, const struct plan *plan,
                        struct core_route_routes *routes, const struct plan_value *value) {
    return self->router(plan, routes, value) && (!self->location || self->location(plan, routes, value));
}

// links.rs:319-322
const struct clip_unit CLIPS = {
    .axes = scroll_clip_axes,
};

// Scroll helpers for `links_horizontal_ports`, with the meaning of sites/scroll.c.
static int32_t links_i32_of(double n) {
    if (n != n)
        return 0;
    if (n <= -2147483648.0)
        return INT32_MIN;
    if (n >= 2147483647.0)
        return INT32_MAX;
    return (int32_t)n;
}

static struct f64_option links_number(const struct plan *p, struct bindings_row b) {
    struct plan_value_option value = computed_literal_value(p, b);
    if (!value.some)
        return (struct f64_option){};
    return plan_value_as_number(&value.value);
}

static bool links_unthemed(const struct plan *p, struct slice word) {
    return !theme_any_token(p, word).some;
}

static bool links_ltr(const struct plan *p, struct bindings_row b) {
    struct slice_option text = bindings_row_direct_text(b, p);
    return text.some && slice_is(text.value, "ltr") && links_unthemed(p, TEXT("ltr"));
}

static bool links_scrolls_right(const struct plan *p, uint32_t id, struct bool_option *all_ltr) {
    for (;;) {
        struct nodes_row node = plan_node(p, id);
        struct bindings_row_list rows = sites_node_bindings(p, &node);
        uint32_t directions = 0;
        struct bindings_row first = {};
        EACH (b, rows) {
            if (!bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION))
                continue;
            if (!directions)
                first = *b;
            if (++directions == 2)
                break;
        }
        if (directions)
            return directions == 1 && links_ltr(p, first);
        struct u32_option parent = sites_enclosing(p, id);
        if (!parent.some) {
            // A component may inherit from several different use sites.
            if (!node.arm.some || !p->component_defs.count)
                return true;
            if (!all_ltr->some) {
                bool all = true;
                EACH (b, p->bindings)
                    if (bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION) && !links_ltr(p, *b)) {
                        all = false;
                        break;
                    }
                *all_ltr = (struct bool_option){true, all};
            }
            return all_ltr->value;
        }
        id = parent.value;
    }
}

static struct f64_option links_frame_height(const struct plan *p, const struct nodes_row *n, bool port) {
    struct generated_node_type_option kind = generated_node_type_from_wire(n->node_type);
    if (!kind.some)
        return (struct f64_option){};
    enum generated_node_type node = kind.value;
    if (!port && node != GENERATED_NODE_TYPE_VIEW && node != GENERATED_NODE_TYPE_TEXT)
        return (struct f64_option){};
    struct f64_option height = {};
    bool fixed = !n->parent.some && !n->arm.some;
    struct bindings_row_list rows = sites_node_bindings(p, n);
    EACH (b, rows) {
        if (b->kind == BINDING_KIND_PROP) {
            struct generated_prop_id_option prop = generated_prop_id_from_wire(b->id);
            if (!prop.some)
                return (struct f64_option){};
            enum generated_prop_id id = prop.value;
            bool allowed = id == GENERATED_PROP_ID_TEST_ID || id == GENERATED_PROP_ID_ACCESSIBILITY_LABEL;
            // An implicit role still reaches the host. An alert dialog owns its content.
            if (id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE && !b->written) {
                struct slice_option role = bindings_row_direct_text(*b, p);
                if (!role.some)
                    return (struct f64_option){};
                allowed = (node == GENERATED_NODE_TYPE_LIST && slice_is(role.value, "list"))
                          || (node == GENERATED_NODE_TYPE_TEXT && slice_is(role.value, "paragraph"))
                          || (node == GENERATED_NODE_TYPE_VIEW && slice_is(role.value, "blockquote"));
            } else if (id == GENERATED_PROP_ID_TEXT && node == GENERATED_NODE_TYPE_TEXT) {
                allowed = true;
            } else if (id == GENERATED_PROP_ID_VIRTUALIZED && port) {
                allowed = true;
            }
            if (!allowed)
                return (struct f64_option){};
            continue;
        }
        struct generated_style_id_option style_id = generated_style_id_from_bit(b->id);
        if (!style_id.some)
            return (struct f64_option){};
        enum generated_style_id style = style_id.value;
        if (style == GENERATED_STYLE_ID_HEIGHT && !height.some) {
            struct f64_option number = links_number(p, *b);
            if (!number.some)
                return (struct f64_option){};
            double h = number.value;
            if (h <= 0. || h * 64. != (double)links_i32_of(h * 64.) || h != (double)(float)h)
                return (struct f64_option){};
            // AppKit snaps both port edges to device pixels but compares the unsnapped content.
            if (port && h != (double)links_i32_of(h))
                return (struct f64_option){};
            height = (struct f64_option){true, h};
        } else if (style == GENERATED_STYLE_ID_FLEX_SHRINK && port) {
            struct f64_option number = links_number(p, *b);
            if (!number.some || number.value != 0.)
                return (struct f64_option){};
            fixed = true;
        } else if (style == GENERATED_STYLE_ID_WIDTH || style == GENERATED_STYLE_ID_MIN_WIDTH
                   || style == GENERATED_STYLE_ID_MAX_WIDTH || style == GENERATED_STYLE_ID_FLEX_SHRINK
                   || style == GENERATED_STYLE_ID_BACKGROUND_COLOR || style == GENERATED_STYLE_ID_TEXT_COLOR
                   || style == GENERATED_STYLE_ID_OPACITY) {
        } else if (port
                   && (style == GENERATED_STYLE_ID_APPEARANCE || style == GENERATED_STYLE_ID_DIRECTION
                       || style == GENERATED_STYLE_ID_DISPLAY || style == GENERATED_STYLE_ID_FLEX_DIRECTION
                       || style == GENERATED_STYLE_ID_JUSTIFY_CONTENT
                       || style == GENERATED_STYLE_ID_COLUMN_GAP || style == GENERATED_STYLE_ID_OVERFLOW_X
                       || style == GENERATED_STYLE_ID_OVERFLOW_Y)) {
        } else if (style == GENERATED_STYLE_ID_POSITION_TYPE && port && !b->written) {
            struct slice_option position = bindings_row_direct_text(*b, p);
            if (!position.some || !slice_is(position.value, "relative")
                || !links_unthemed(p, TEXT("relative")))
                return (struct f64_option){};
        } else {
            return (struct f64_option){};
        }
    }
    if (port && !fixed)
        return (struct f64_option){};
    return height;
}

static struct bindings_row_option links_unique_style(const struct plan *p, const struct nodes_row *n,
                                                     enum generated_style_id key) {
    struct bindings_row_list rows = sites_node_bindings(p, n);
    struct bindings_row_option found = {};
    uint32_t count = 0;
    EACH (b, rows) {
        if (!bindings_row_is_style(*b, key))
            continue;
        if (!count)
            found = (struct bindings_row_option){true, *b};
        count++;
    }
    return count == 1 ? found : (struct bindings_row_option){};
}

static bool links_flex_word(const struct plan *p, const struct nodes_row *n, enum generated_style_id key,
                            struct slice word) {
    struct bindings_row_option row = links_unique_style(p, n, key);
    if (!row.some || (key == GENERATED_STYLE_ID_OVERFLOW_Y && !row.value.written))
        return false;
    struct slice_option text = bindings_row_direct_text(row.value, p);
    return text.some && slice_equal(text.value, word) && links_unthemed(p, word);
}

struct links_scroll_scope {
    const struct plan *plan;
    bool scoped;
};

// A binding reads only slots that its own arm owns, and no derive: a late slot or the route hold
// slot has no guaranteed value when the port mounts.
static void links_scope_step(void *context, struct bytecode_instruction step) {
    struct links_scroll_scope *scope = context;
    if (step.op == OPCODE_LOAD_SLOT) {
        uint32_t id = (uint32_t)step.args.at[0];
        const struct slots_row *slot = plan_slot(scope->plan, id);
        struct u32_option hold = plan_route_hold_slot(scope->plan);
        bool held = hold.some && hold.value == id;
        scope->scoped = scope->scoped && !slot->owner.some && !slot->late && !held;
    } else if (step.op == OPCODE_LOAD_DERIVE) {
        scope->scoped = false;
    }
}

// scroll.rs:187-252 with `horizontal_port::<false>`: a List node is no horizontal port.
static bool links_horizontal_port(const struct plan *p, uint32_t id, struct bool_option *all_ltr) {
    struct nodes_row n = plan_node(p, id);
    struct generated_node_type_option kind = generated_node_type_from_wire(n.node_type);
    if (!kind.some || kind.value != GENERATED_NODE_TYPE_SCROLL_VIEW)
        return false;
    struct bindings_row_list rows = sites_node_bindings(p, &n);
    EACH (b, rows) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_JUSTIFY_CONTENT)) {
            struct slice_option word = bindings_row_direct_text(*b, p);
            if (!word.some || !slice_in(word.value, "flex-start", "start", "normal")
                || !links_unthemed(p, word.value))
                return false;
        }
        // A scroll view takes no virtualized binding.
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_VIRTUALIZED))
            return false;
    }
    struct bindings_row_option overflow = links_unique_style(p, &n, GENERATED_STYLE_ID_OVERFLOW_X);
    if (!overflow.some)
        return false;
    struct u32_option_u32_slice_pair_x2_pair_option choice = code_string_choice(p, overflow.value);
    if (!choice.some)
        return false;
    struct links_scroll_scope scope = {p, true};
    struct code_scan scan = {};
    code_scan_walk(&scan, plan_code_at(p, overflow.value.expr), links_scope_step, &scope);
    if (!scope.scoped || !links_scrolls_right(p, id, all_ltr))
        return false;
    for (size_t i = 0; i < 2; i++) {
        struct slice word = choice.value.second.at[i].second;
        if (!slice_in(word, "auto", "scroll") || !links_unthemed(p, word))
            return false;
    }
    return links_flex_word(p, &n, GENERATED_STYLE_ID_DISPLAY, TEXT("flex"))
           && links_flex_word(p, &n, GENERATED_STYLE_ID_FLEX_DIRECTION, TEXT("row"))
           && links_flex_word(p, &n, GENERATED_STYLE_ID_OVERFLOW_Y, TEXT("hidden"));
}

LIST(links_port_heights, struct f64_option);

// scroll.rs:130-166 for `horizontal_ports::<false>`.
static struct bool_list links_horizontal_ports(const struct plan *p, struct size_list children) {
    struct bool_option all_ltr = {};
    struct links_port_heights heights = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        struct f64_option height = {};
        bool bound = false;
        struct bindings_row_list rows = sites_node_bindings(p, n);
        EACH (b, rows)
            if (scroll_bound_overflow(p, *b)) {
                bound = true;
                break;
            }
        if (bound && links_horizontal_port(p, i, &all_ltr))
            height = links_frame_height(p, n, true);
        PUSH(&heights, height);
    }
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        if (!n->parent.some)
            continue;
        struct f64_option *port = &heights.at[n->parent.value];
        if (port->some) {
            struct f64_option frame = links_frame_height(p, n, false);
            // A child of the row, or one that is taller than the row, ends the port.
            if (children.at[i] != 0 || !frame.some || frame.value > port->value)
                *port = (struct f64_option){};
        }
    }
    // A region or component can add children to either the row or one of its items.
    struct u32_list mounts = sites_mount_parents(p);
    EACH (parent, mounts) {
        heights.at[*parent] = (struct f64_option){};
        struct u32_option row = plan_node(p, *parent).parent;
        if (row.some)
            heights.at[row.value] = (struct f64_option){};
    }
    struct bool_list out = {};
    EACH (h, heights)
        PUSH(&out, h->some);
    return out;
}

// links.rs:324-331
struct clip_unit links_bound_clips(bool lists) {
    if (lists)
        return (struct clip_unit){.horizontal_ports = scroll_horizontal_ports, .axes = scroll_clip_axes};
    return (struct clip_unit){.horizontal_ports = links_horizontal_ports, .axes = scroll_clip_axes};
}

// links.rs:361-361
const struct root_lists ROOT_LISTS = {&BESIDE_FNS};

// links.rs:378-380
bool links_forest(struct any program, struct forest **out, struct trap *error) {
    if (!program.at || program.kind != ANY_FOREST) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    *out = (struct forest *)program.at;
    return true;
}

// links.rs:394-396
bool links_held(const struct plan_value *a, const struct plan_value *b) {
    return plan_value_equal(a, b) || core_eval_equivalent(a, b);
}

// links.rs:400-425
const struct region_tree REGION_TREE = {
    .paragraphs = regions_paragraphs,
    .attach = tree_attach,
    .reconcile = links_reconcile,
};
const struct region_tree REGION_TREE_WITHOUT_PARAGRAPHS = {
    .attach = tree_attach,
    .reconcile = links_reconcile,
};

const struct region_tree *links_tree(void) {
    return &REGION_TREE;
}

// links.rs:427-440
const struct region_links REGIONS = {
#if !EXACT_CORE_PRODUCT
    .hostless_lists = false,
#endif
    .tree = &REGION_TREE,
    .shape = links_shape,
    .interval = template_interval,
    .lower = regions_lower,
    .render = links_render,
    .descriptions = nullptr,
    .kept = {},
    .beside = {},
};

// links.rs:478-480
bool links_positions(uint32_t select) {
    return select == UINT32_MAX || (select & (STATEFUL | STYLE_MASK)) == (STATEFUL | BOUND_STYLE);
}
