// engine/core-plan/src/inspection.rs
#include "core-plan.h"

static void record_key(struct vm_admission *a, struct slice key, size_t n) {
    vm_admission_count_str(a, key, n, true);
}

static void record_key_context(void *context, struct slice key, size_t n) {
    record_key(context, key, n);
}

static struct admission_site site_node(uint32_t node) {
    return (struct admission_site){.kind = ADMISSION_SITE_NODE, .node = node};
}

static struct admission_site site_binding(uint32_t binding) {
    return (struct admission_site){.kind = ADMISSION_SITE_BINDING, .binding = binding};
}

static struct admission_site site_handler(uint32_t node, uint32_t handler) {
    return (struct admission_site){.kind = ADMISSION_SITE_HANDLER, .handler = {node, handler}};
}

static struct admission_site site_node_binding(uint32_t node, uint32_t binding) {
    return (struct admission_site){.kind = ADMISSION_SITE_NODE_BINDING, .node_binding = {node, binding}};
}

// links.rs constants that the headers do not declare yet.
enum : uint32_t {
    CARRIED = 1,
    WINDOWS = 1u << 16,
    CONTROLS = 1u << 21,
    GUARD_CALLS = 1u << 15,
};

LIST(binding_page_list, struct binding_page);

static unsigned __int128 rule_key(enum binding_kind kind, uint16_t id) {
    return ((unsigned __int128)(uint8_t)kind << 16) | id;
}

// A `BTreeMap` built from pairs keeps the last pair of each key.
static const struct bindings_row *pressed_row(const struct u32_bindings_row_pair_list *pressed, uint32_t id) {
    for (uint32_t i = pressed->count; i-- > 0;)
        if (pressed->at[i].first == id)
            return &pressed->at[i].second;
    return nullptr;
}

// Whether a grid placement binding exists; the Rust `placed_grid` is computed once per admission.
static bool placed_grid_row(const struct plan *p) {
    EACH (b, p->bindings)
        if (b->kind == BINDING_KIND_STYLE
            && (b->id == GENERATED_STYLE_ID_GRID_COLUMN || b->id == GENERATED_STYLE_ID_GRID_ROW))
            return true;
    return false;
}

// The message that names why a binding's style is not linked, as the Rust `binding_gap` closure.
static struct slice binding_gap(const struct core_plan_links *links, const struct style_unit *styles,
                                bool paint, bool closed) {
    if (!links->product.some)
        return TEXT("style-binding.computed");
    if (paint && (!styles || !styles->paint || !styles->paint->bind))
        return TEXT("paint.binding-unlinked");
    if (!paint && (!styles || !styles->bind))
        return TEXT("style.binding-unlinked");
    if (closed)
        return TEXT("style.value-unlinked");
    return TEXT("style-binding.computed");
}

// The admission of one binding: its site, its count, and, when the binding's page is reused, the
// refusal that a later occurrence of the same row repeats.
struct binding_emit {
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
    struct vm_admission *a;
    bool repeated;
    struct size_slice_pair_list *slot_events;
    size_t s;
    uint32_t id;
};

static void binding_emit_key(void *context, struct slice key) {
    struct binding_emit *e = context;
    e->site(e->site_context, site_binding(e->id), key);
    record_key(e->a, key, 1);
    if (e->repeated)
        PUSH(e->slot_events, ((struct size_slice_pair){e->s, key}));
}

// The rule of a binding row that the table does not yet hold.
struct rule_make {
    struct bindings_row b;
    bool look;
    bool switch_size;
    struct support_lower_option (*lookup)(void *context, struct slice);
    void *lookup_context;
    const struct column_link *columns;
};

static struct slice_support_lower_option_size_u16_x4_tuple make_rule(void *context) {
    const struct rule_make *r = context;
    struct slice key = r->look          ? TEXT("table.looks")
                       : r->switch_size ? TEXT("style-binding.implied")
                                        : style_selection_binding_name(r->b);
    struct support_lower_option rule = r->lookup(r->lookup_context, key);
    if (!rule.some)
        rule = columns_column(r->b, r->columns);
    return (struct slice_support_lower_option_size_u16_x4_tuple){key, rule, 0, {0, 0, 0, 0}};
}

static bool u16_contains(struct u16_list list, uint16_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

static bool placed_grid_once(const struct plan *p, int8_t *cache) {
    if (*cache < 0)
        *cache = placed_grid_row(p);
    return *cache;
}

// The support of `word_binding` in lib.rs: the bindings whose words the host reads as text.
static bool word_binding(struct bindings_row b, bool native) {
    return buttons_button_size_binding(b) || bindings_row_is_style(b, GENERATED_STYLE_ID_PRESS_HAPTIC)
           || bindings_row_is_prop(b, GENERATED_PROP_ID_TYPE)
           || bindings_row_is_prop(b, GENERATED_PROP_ID_SEMANTIC_TAG)
           || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
           || (native
               && (bindings_row_is_prop(b, GENERATED_PROP_ID_NAVIGATION_BAR)
                   || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS)
                   || bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_DETAILS)))
           || (!native
               && (bindings_row_is_prop(b, GENERATED_PROP_ID_NAVIGATION_DETENT)
                   || bindings_row_is_prop(b, GENERATED_PROP_ID_NAVIGATION_GRABBER)));
}

static bool safe_area_value(void *context, struct plan_value value) {
    (void)context;
    const struct slice_option text = plan_value_as_str(&value);
    return text.some && safe_area_policy_from_plan(text.value, 0.0f).some;
}

// What the guarded values of a binding decide: the display words, and the first environment gap.
struct guard_values {
    const struct plan *p;
    struct bindings_row b;
    struct style_prop_id_option style;
    const struct style_unit *styles;
    bool environment;
    struct checked_binding *c;
    bool block;
    bool none;
    bool other_display;
    bool has_gap;
    struct slice gap;
};

static bool guard_values_add(void *context, struct plan_value value) {
    struct guard_values *g = context;
    if (g->style.some && g->style.value.value == STYLE_PROP_ID_DISPLAY.value) {
        const struct slice_option word_option = plan_value_as_str(&value);
        if (!word_option.some)
            return false;
        const struct slice word = word_option.value;
        if (slice_is(word, "block"))
            g->block = true;
        else if (slice_is(word, "none"))
            g->none = true;
        else
            g->other_display = true;
        EACH (token, g->p->theme) {
            if (!slice_equal(plan_str(g->p, token->name), word))
                continue;
            // The style parser expands lengths before decoding the keyword.
            if (token->kind == 1)
                return false;
            g->c->themed_display = true;
        }
    }
    if (g->environment) {
        const struct computed_declaration_option declared = g->styles->parse(g->p, g->b, &value);
        if (declared.some && declared.value.kind == COMPUTED_DECLARATION_SET) {
            const struct slice_option gap =
                style_unit_missing_environment(g->styles, g->style.value, declared.value.set);
            if (!g->has_gap) {
                g->has_gap = gap.some;
                g->gap = gap.value;
            }
        }
    }
    return true;
}

static bool has_rule(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *rules,
                     enum binding_kind kind, uint16_t id) {
    return key_table_slice_support_lower_option_size_u16_x4_tuple_contains_key(rules, rule_key(kind, id));
}

#if EXACT_NATIVE
static size_t count_ones(uint32_t x) {
    size_t n = 0;
    for (; x != 0; x &= x - 1)
        n++;
    return n;
}
#endif

// The span of the regions, read once for the admission the first time a node asks.
struct in_region_span {
    const struct plan *p;
    const struct core_plan_links *links;
    bool known;
    struct schedule_interval_u32_option span;
};

static bool in_region_node(struct in_region_span *s, struct nodes_row n) {
    if (!s->known) {
        s->known = true;
        s->span = s->links->regions.some && s->links->regions.value.interval
                      ? s->links->regions.value.interval(s->p)
                      : (struct schedule_interval_u32_option){};
    }
    return regions_in_forest(s->p, s->span, n);
}

static const struct checked_binding *binding_checked(const struct binding_page_list *pages, uint32_t id) {
    const struct binding_page *page = &pages->at[id / INSPECTION_PAGE];
    return &page->rows.at[page->indices.at[id % INSPECTION_PAGE]];
}

static bool in_region_callback(void *context, struct nodes_row n) {
    return in_region_node(context, n);
}

static void count_missing(void *context, struct slice key, size_t count) {
    vm_admission_count(context, key, count, true);
}

// The admission sites that a node reports through a helper: the site and the count of its key.
struct node_sites {
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
    struct vm_admission *a;
};

static void lists_count(void *context, struct slice key, struct admission_site row) {
    struct node_sites *sink = context;
    sink->site(sink->site_context, row, key);
    record_key(sink->a, key, 1);
}

static bool children_fixed(void *context, size_t i, size_t count) {
    const struct size_list *children = context;
    return children->at[i] == count;
}

// The catalogue name of a node type and whether the layout of the type is text.
struct inspection_node_info {
    bool set;
    bool is_text;
    struct slice_option name;
};

static struct style_prop_id_option rule_style(struct support_lower_option rule) {
    return rule.some ? support_lower_style(rule.value) : (struct style_prop_id_option){};
}

static bool name_is(struct slice_option name, struct slice text) {
    return name.some && slice_equal(name.value, text);
}

#if EXACT_NATIVE
static bool node_has_prop(const struct plan *p, struct nodes_row node, enum generated_prop_id prop) {
    EACH (b, sites_node_bindings(p, &node))
        if (bindings_row_is_prop(*b, prop))
            return true;
    return false;
}

static bool header_value(void *context, struct plan_value value) {
    (void)context;
    const struct slice_option text = plan_value_as_str(&value);
    return text.some && !slice_is(text.value, "header");
}
#endif

static struct slice_option key_if(bool ok, struct slice key) {
    return (struct slice_option){ok, key};
}

static bool always_true(void *context, uint32_t value) {
    (void)context;
    (void)value;
    return true;
}

// Whether a handler's event takes exactly the given number of scalar arguments and no others.
static bool takes_one(const struct plan *p, const struct handlers_row *handler, uint32_t scalars) {
    const struct handlers_row *rows[1] = {handler};
    const struct handlers_row_ref_list refs = {.at = rows, .count = 1, .room = 1};
    return plan_takes_record(p, refs, scalars, always_true, nullptr);
}

// The drop target: a drop with no accepted type, or with an accepted type that is not an app's own.
static struct slice_option drop_key(const struct plan *p, const struct nodes_row *n) {
    const struct u32_list ids = bindings_range_iter(n->bindings);
    for (size_t b = 0; b < ids.count; b++) {
        const struct bindings_row *row = &p->bindings.at[ids.at[b]];
        if (!bindings_row_is_prop(*row, GENERATED_PROP_ID_DROP_ACCEPT))
            continue;
        // Only the web takes a list, or a type that the app did not name.
        const struct slice_option text = bindings_row_direct_text(*row, p);
        const bool plain = text.some && slice_starts(text.value, TEXT("x-exact/"))
                           && !slice_contains(text.value, TEXT(","))
                           && !slice_contains(text.value, TEXT(" "));
        return key_if(!plain, TEXT("value.prop.dropAccept"));
    }
    return key_if(true, TEXT("handlers.drop-target"));
}

static void add_missing(struct vm_admission *a, struct slice key) {
    const size_t *seen = slice_size_map_get(a->missing, key);
    vm_admission_set_count(&a->missing, key, (seen ? *seen : 0) + 1);
}

static const struct slice_support_lower_option_size_u16_x4_tuple *rule_entry(
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *rules, uint32_t idx) {
    return key_table_slice_support_lower_option_size_u16_x4_tuple_by_index(rules, idx);
}

static struct support_lower_option rule_of(
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *rules, uint32_t idx) {
    return rule_entry(rules, idx)->second;
}

static struct slice rule_name(const struct key_table_slice_support_lower_option_size_u16_x4_tuple *rules,
                              uint32_t idx) {
    return rule_entry(rules, idx)->first;
}

// The index of a checked binding in the flattened table of the box signatures.
static uint32_t binding_sig_index(const struct binding_page_list *pages, uint32_t id) {
    const struct binding_page *page = &pages->at[id / INSPECTION_PAGE];
    return (uint32_t)((id / INSPECTION_PAGE) * INSPECTION_PAGE + page->indices.at[id % INSPECTION_PAGE]);
}

static void mark_at(struct vm_admission *a, void (*site)(void *context, struct admission_site, struct slice),
                    void *site_context, struct admission_site at, struct slice key, bool count) {
    site(site_context, at, key);
    vm_admission_count_str(a, key, count ? 1 : 0, true);
}

static bool children_leaf(void *context, uint32_t id) {
    return children_fixed(context, id, 0);
}

struct fit_runs_context {
    struct size_list *children;
    const struct mounts_mounts *mounts;
};

// A fitted node is a leaf or a node whose runs are sized.
static bool fit_runs_callback(void *context, uint32_t id) {
    const struct fit_runs_context *c = context;
    return children_fixed(c->children, id, 0) || runs_sized_runs(c->mounts, id);
}

static bool solid_edges(struct slice_option text) {
    return text.some
           && (slice_equal(text.value, TEXT("none")) || slice_equal(text.value, TEXT("hidden"))
               || slice_equal(text.value, TEXT("solid")) || slice_equal(text.value, TEXT("inset")));
}

struct box_gap_context {
    struct vm_admission *a;
    bool *duplicate_layout;
    bool regional;
};

static void box_gap_record(void *context, struct slice key) {
    struct box_gap_context *g = context;
    if (g->regional && slice_equal(key, TEXT("style-binding.duplicate-computed")))
        *g->duplicate_layout = true;
    vm_admission_count_str(g->a, key, 1, true);
}

// The state that a node's box summary reads when the summary is not cached.
struct box_build {
    const struct plan *p;
    struct nodes_row n;
    const struct binding_page_list *pages;
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *rules;
    const struct style_unit *styles;
    const struct offset_link *offsets;
    struct offset_bases *offset_bases;
    struct bool_option offset_basis;
    const struct core_plan_links *links;
    enum admission_host host;
    bool direct_child;
    uint32_t select;
};

// The declarations of a node's bindings, with the offset basis proved once per node.
static struct box_summary box_build_summary(void *context, struct box_kind kind,
                                            void (*gap)(void *context, struct slice), void *gap_context) {
    struct box_build *b = context;
    struct binding_use_list uses = {};
    const struct u32_list ids = bindings_range_iter(b->n.bindings);
    for (size_t k = 0; k < ids.count; k++) {
        const struct checked_binding *checked = binding_checked(b->pages, ids.at[k]);
        const struct support_lower_option rule = rule_of(b->rules, checked->rule_idx);
        struct value_style_value_option value = {};
        if (checked->literal.some && checked->literal.value.kind == TRANSLATE_BINDING_STYLE)
            value = (struct value_style_value_option){true, checked->literal.value.style.value};
        else if (checked->literal.some && checked->literal.value.kind == TRANSLATE_BINDING_LINKED)
            value = (struct value_style_value_option){true, checked->literal.value.linked.second};
        const struct style_prop_id_option style = rule_style(rule);
        struct binding_use use = {.name = rule_name(b->rules, checked->rule_idx)};
        use.style =
            (struct style_prop_id_value_style_value_option_pair_option){style.some, {style.value, value}};
        const bool styled_rule =
            rule.some
            && (rule.value.kind == SUPPORT_LOWER_STYLE || rule.value.kind == SUPPORT_LOWER_PAINT
                || rule.value.kind == SUPPORT_LOWER_PLACEHOLDER_COLOUR);
        use.computed = (struct bool_option){styled_rule, !checked->literal.some};
        if (checked->percent_block_offset) {
            if (b->offsets && !b->offset_basis.some) {
                const bool terminal =
                    b->links->style_column.some && b->links->style_column.value == METRICS_COLUMN_TERMINAL;
                b->offset_basis = (struct bool_option){
                    true, b->offsets->covers(b->offset_bases, b->p, &b->n, b->styles->parse, terminal)};
            }
            use.computed_block_offset = !(b->offsets && b->offset_basis.value);
        }
        use.text = rule.some && rule.value.kind == SUPPORT_LOWER_PROPERTY
                   && support_lower_field(rule.value, false).value.kind == PROPERTIES_FIELD_TEXT;
        PUSH(&uses, use);
    }
    const struct eligibility_box_style style =
        eligibility_box_style_inspect(kind, b->direct_child, uses, gap, gap_context);
    return eligibility_box_style_summary(&style, (b->select & VIEWPORT_MINIMA) != 0);
}

struct linked_opt_context {
    const struct binding_page_list *pages;
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *rules;
    struct style_opt_outs *opt_outs;
    const struct nodes_row *n;
};

// A link check needs a rule for the binding, then the node's opt-out for it.
static struct bool_option linked_opt(void *context, uint32_t id, struct bindings_row b) {
    struct linked_opt_context *c = context;
    const struct checked_binding *checked = binding_checked(c->pages, id);
    if (!rule_of(c->rules, checked->rule_idx).some)
        return (struct bool_option){};
    return style_opt_outs_for_node(c->opt_outs, *c->n, b);
}

struct box_moves_context {
    const struct plan *p;
    const struct nodes_row *n;
    bool painted_leaf;
    bool view;
};

static bool box_moves_callback(void *context) {
    const struct box_moves_context *c = context;
    return c->painted_leaf
           || (c->view && !sites_own_window(c->p, c->n) && !sites_authored_scroller(c->p, c->n));
}

struct gesture_report {
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
    struct vm_admission *a;
    struct slice key;
};

#if !EXACT_CORE_PRODUCT
static void gesture_report_fn(void *context, struct admission_site_option at) {
    struct gesture_report *r = context;
    if (at.some)
        r->site(r->site_context, at.value, r->key);
    vm_admission_count_str(r->a, r->key, 1, true);
}

static void gesture_sites(const struct plan *p, struct slice key, bool (*has)(struct slice),
                          void (*site)(void *context, struct admission_site, struct slice),
                          void *site_context, struct vm_admission *a) {
    struct gesture_report r = {site, site_context, a, key};
    presentation_gesture_option_sites(p, has, gesture_report_fn, &r);
}
#endif

// The list that lays out a node, when the node has one.
static struct u32_option layout_parent_is_list(const struct plan *p, const struct nodes_row *n) {
    const struct u32_option parent = plan_layout_parents(p, n);
    if (parent.some && p->nodes.at[parent.value].node_type == GENERATED_NODE_TYPE_LIST)
        return parent;
    return (struct u32_option){};
}

static bool u32_set_member(const struct u32_set *set, uint32_t value) {
    for (uint32_t i = 0; i < set->count; i++)
        if (set->at[i] == value)
            return true;
    return false;
}

static void record_gap_fn(void *context, struct slice key) {
    record_key(context, key, 1);
}

static struct size_option layout_parent_of(void *context, size_t i) {
    const struct plan *p = context;
    const struct u32_option parent = plan_layout_parents(p, &p->nodes.at[i]);
    return parent.some ? (struct size_option){true, parent.value} : (struct size_option){};
}

struct choice_context {
    const struct style_selection_positions_option_list *choices;
};

static struct u8_option choice_mask_fn(void *context, size_t i) {
    const struct choice_context *c = context;
    if (i < c->choices->count && c->choices->at[i].some)
        return (struct u8_option){true, c->choices->at[i].value.mask};
    return (struct u8_option){};
}

struct tree_parent_context {
    const struct plan *p;
    enum admission_host host;
};

// A node that the host places itself has no layout parent in the tree.
static struct size_option tree_parent_of(void *context, size_t i) {
    const struct tree_parent_context *c = context;
    const struct nodes_row *node = &c->p->nodes.at[i];
    const bool placed = (c->host == ADMISSION_HOST_UI_KIT || c->host == ADMISSION_HOST_APP_KIT)
                        && node->node_type == GENERATED_NODE_TYPE_IMAGE;
    if (placed || !node->parent.some)
        return (struct size_option){};
    return (struct size_option){true, node->parent.value};
}

// The support of each admitted key: a key that no link supports is missing.
static void support_admission(const struct plan *p, const struct core_plan_links *links,
                              enum admission_host host, uint32_t select, struct vm_admission *a,
                              bool duplicate_layout,
                              struct support_lower_option (*lookup)(void *context, struct slice),
                              void *lookup_context) {
    const bool controls_on = (select & links->property_mask & CONTROLS) != 0;
    const struct admission_host_option control_host = {controls_on, host};
    for (uint32_t i = 0; i < a->used.count; i++) {
        const struct slice key = a->used.at[i].key;
        const size_t n = a->used.at[i].value;
        if ((duplicate_layout && slice_equal(key, TEXT("style-binding.duplicate-computed")))
            || (host != ADMISSION_HOST_ANDROID_CANVAS && slice_equal(key, TEXT("command.stopPropagation"))
                && code_non_key_stop(p))
            || wheel_conditional_wheel_veto(p, host, key)
            || !core_plan_links_supports(links, key, lookup, lookup_context, p->router.some, control_host))
            vm_admission_set_count(&a->missing, key, n);
    }
    if (p->fetches.count != 0 && admission_support_needs_failure_records(p, a->used) && links->fetches.some
        && links->fetches.value.failure == nullptr)
        vm_admission_count_str(a, TEXT("fetches.failure-unlinked"), 1, false);
}

struct block_report_context {
    const struct binding_page_list *pages;
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
    size_t *refused_layout;
};

static struct bool_option block_choice_fn(void *context, uint32_t id) {
    const struct block_report_context *c = context;
    return binding_checked(c->pages, id)->block_choice;
}

static void block_report_fn(void *context, uint32_t id) {
    struct block_report_context *c = context;
    c->site(c->site_context, site_binding(id), TEXT("style-binding.computed"));
    *c->refused_layout += 1;
}

static size_t index_of(void *context) {
    return *(size_t *)context;
}

// `Peekable::next_if_eq` over the bindings of the looks, in order.
static bool look_next_if_eq(const struct u32_list *ids, size_t *next, uint32_t id) {
    if (*next < ids->count && ids->at[*next] == id) {
        *next += 1;
        return true;
    }
    return false;
}

// The code of a body: borrowed from one pool block when the pool is read whole, else read per range.
struct inspection_code {
    const struct plan *p;
    bool pooled;
    struct u8_list pool;
};

static struct u8_list inspection_code_at(const struct inspection_code *code, struct plan_code c) {
    if (!code->pooled)
        return plan_code_at(code->p, c);
    return SUBLIST(code->pool, c.offset, c.offset + c.len);
}

static struct u8_list inspection_code_reader(void *context, struct plan_code c) {
    return inspection_code_at(context, c);
}

// A node whose semantic tag is bound to something other than a literal "textarea" (the submit target
// of a single-line input is not admitted when the tag names a textarea).
static bool node_has_textarea_tag(const struct plan *p, const struct nodes_row *n,
                                  const struct inspection_code *code) {
    EACH (b, sites_node_bindings(p, n)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG))
            continue;
        const struct u32_option direct = bytecode_direct(inspection_code_at(code, b->expr), OPCODE_STR);
        if (!direct.some || slice_equal(plan_str(p, (struct str_id){direct.value}), TEXT("textarea")))
            return true;
    }
    return false;
}

#if EXACT_NATIVE
// A node with a semantic tag that a plan binds to neither a literal text nor a closed set of values but
// one that is not the header.
static bool node_has_covered_header(const struct plan *p, struct nodes_row node,
                                    const struct inspection_code *code) {
    EACH (b, sites_node_bindings(p, &node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG))
            continue;
        if (bytecode_direct(inspection_code_at(code, b->expr), OPCODE_STR).some)
            continue;
        if (!code_closed_values(p, *b, header_value, nullptr))
            return true;
    }
    return false;
}
#endif

// The guard reader of a display or filter binding, called once for each key of the memo.
struct guard_check {
    bool (*check)(struct display_scope *, const struct nodes_row *, struct bindings_row);
    struct display_scope *scope;
    const struct nodes_row *n;
    struct bindings_row b;
};

static bool guard_check_run(void *context) {
    struct guard_check *g = context;
    return g->check(g->scope, g->n, g->b);
}

// The reader's answer for a binding of a node, memoized by its expression and arm.
static bool guard_checked_value(struct key_table_bool *checked,
                                bool (*check)(struct display_scope *, const struct nodes_row *,
                                              struct bindings_row),
                                struct display_scope *scope, const struct nodes_row *n, struct bindings_row b,
                                bool filter) {
    const uint32_t arm = n->arm.some ? n->arm.value : UINT32_MAX;
    const unsigned __int128 key = ((unsigned __int128)filter << 96) | ((unsigned __int128)arm << 64)
                                  | ((unsigned __int128)b.expr.offset << 32) | b.expr.len;
    struct guard_check run = {check, scope, n, b};
    const struct u32_bool_pair found = key_table_bool_get_or_insert_with(checked, key, guard_check_run, &run);
    return key_table_bool_by_index(checked, found.first);
}

// The split paragraphs of the mounts, computed on first use.
static bool split_contains(struct u32_set_option *split, const struct mounts_mounts *mounts, uint32_t node) {
    if (!split->some)
        *split = (struct u32_set_option){true, runs_split_paragraphs(mounts)};
    return u32_set_member(&split->value, node);
}

// The walk over a grid binding's code: a slot of another arm is refused unless the guard reads it.
struct grid_slot_walk {
    const struct plan *p;
    struct u32_option arm;
    bool (*guard)(const struct plan *, struct u32_option, uint32_t);
    struct vm_admission *a;
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
    struct admission_site location;
    size_t *refused_layout;
};

static void grid_slot_step(void *context, struct bytecode_instruction step) {
    struct grid_slot_walk *w = context;
    if (step.op != OPCODE_LOAD_SLOT)
        return;
    const struct u32_option owner = plan_slot(w->p, (uint32_t)step.args.at[0])->owner;
    if (owner.some && !(w->guard && w->guard(w->p, w->arm, owner.value))) {
        mark_at(w->a, w->site, w->site_context, w->location, TEXT("style-binding.computed"), false);
        *w->refused_layout += 1;
    }
}

#if CORE_PLAN_DESKTOP_AUDIO
// The desktop's player reads a prop only when its tables link it: the media's own props, its volume and rate.
static bool desktop_media_prop(const struct native_tables *tables, uint16_t wire) {
    const struct generated_prop_id_option id = generated_prop_id_from_wire(wire);
    if (!id.some)
        return false;
    switch (id.value) {
    case GENERATED_PROP_ID_SEMANTIC_TAG:
    case GENERATED_PROP_ID_SRC:
    case GENERATED_PROP_ID_PAUSED:
    case GENERATED_PROP_ID_ID:
    case GENERATED_PROP_ID_TEST_ID:
        return true;
    case GENERATED_PROP_ID_VOLUME:
    case GENERATED_PROP_ID_MUTED:
        return tables->media_volume;
    case GENERATED_PROP_ID_PLAYBACK_RATE:
        return tables->media_rate;
    default:
        return false;
    }
}

// native_tables::media_target_error: the refusal of a media event that the desktop's tables do not link.
static struct slice_option desktop_media_target_error(const struct native_tables *tables,
                                                      enum event_kind event) {
    if (event == EVENT_KIND_ENDED)
        return key_if(true, TEXT("handlers.ended-target"));
    if ((event == EVENT_KIND_TIMEUPDATE || event == EVENT_KIND_DURATIONCHANGE) && tables->media_time)
        return key_if(true, TEXT("handlers.media-time-target"));
    if (event == EVENT_KIND_RATECHANGE && tables->media_rate)
        return key_if(true, TEXT("handlers.media-rate-target"));
    return (struct slice_option){};
}

// native_tables::desktop_media: a video or audio node whose bindings and handlers the desktop's tables link.
static bool desktop_media(const struct plan *p, const struct nodes_row *n,
                          const struct native_tables *tables) {
    if (!tables->desktop_video && !media_is_audio(p, n))
        return false;
    EACH (b, sites_node_bindings(p, n)) {
        if (b->kind == BINDING_KIND_PROP && !desktop_media_prop(tables, b->id))
            return false;
    }
    const struct u32_list handler_ids = handlers_range_iter(n->handlers);
    for (size_t k = 0; k < handler_ids.count; k++) {
        const enum event_kind event = plan_handler(p, handler_ids.at[k])->event;
        if (event != EVENT_KIND_ERROR && !desktop_media_target_error(tables, event).some)
            return false;
    }
    return true;
}
#endif

// inspection.rs:13-1393
bool inspection_inspect_rows(const struct plan *p,
                             struct support_lower_option (*lookup)(void *context, struct slice),
                             void *lookup_context, enum admission_host target, struct code_scan *scan,
                             struct core_plan_links links,
                             void (*site)(void *context, struct admission_site, struct slice),
                             void *site_context, struct vm_admission *out, struct slice *error) {
    (void)error;
    // SELECT is u32::MAX in this program: every `SELECT & mask` is the mask itself.
    const uint32_t select = UINT32_MAX;
#if EXACT_NATIVE
    const uint32_t native_tables = links.native ? native_tables_mask(*links.native) : 0;
#endif
    const enum admission_host host = admission_host_presenter(target);
    const bool preview = core_plan_links_preview(&links, host);
    const bool controls = (select & links.property_mask & CONTROLS) != 0;
    const bool styled = (select & STYLE_MASK) != 0;
    const struct style_unit *styles = styled ? links.styles : nullptr;
    const struct clip_unit_option clips = links.clips;
    const bool uikit = native_tables_uikit_scene(host, links.style_column);
    const bool apple = uikit || host == ADMISSION_HOST_APP_KIT;
    const bool words = (select & PROPERTY_WORDS) != 0;
    const bool native = !(links.native && links.native->style_snapshot);
    struct vm_admission a = {};
    if ((links.property_mask & TEXT_ROOT) != 0 && (!links_positions(select) || styles == nullptr)
        && !selection_plain_text_root(p)) {
        vm_admission_count_str(&a, TEXT("layout.text-root"), 1, false);
    }
    // A large pool can contain few live bodies. Cap temporary decompression at
    // the maximum size of the dispatch cache (16 pages). Flat pools are borrowed.
    struct inspection_code code = {
        .p = p,
        .pooled = (select & (STYLE_MASK | STATEFUL)) != 0
                  && (!plan_is_code_paged(p) || plan_code_len(p) <= 256 * 1024),
    };
    if (code.pooled)
        code.pool = plan_code_bytes(p);
    const struct code_bytes_reader reader = {inspection_code_reader, &code};
    // Support depends on the key and links, so check it once after the census.
    struct key_table_size code_counts =
        census_count(p, links, host, scan, (struct bool_code_bytes_reader_pair){code.pooled, reader}, site,
                     site_context, record_key_context, &a);
    events_inspect(p, links, record_key_context, &a);
    admission_support_check_derives(p, scan, inspection_code_reader, &code, record_key_context, &a);
    struct size_list_size_list_pair ordered = {};
    struct slice reason = {};
    if (!code_derive_order(p, false, &ordered, &reason))
        record_key(&a, reason, 1);
    struct size_list order = ordered.first;
    size_t nodes = p->nodes.count;
    record_key(&a, TEXT("nodes.empty-revision"), nodes == 0);
    record_key(&a, TEXT("nodes.boot-budget"), nodes > MOUNT_LIMIT ? nodes - MOUNT_LIMIT : 0);
    if ((select & COMPONENTS) == 0 || (links.property_mask & COMPONENTS) == 0)
        record_key(&a, TEXT("components.unlinked"), p->component_defs.count);
    if (p->regions.count != 0 || p->component_uses.count != 0) {
        if (links.regions.some && !links.regions.value.kept.some) {
            const struct bool_list skips = plan_component_regions(p);
            bool each = false;
            for (uint32_t i = 0; i < p->regions.count && i < skips.count && !each; i++)
                each = !skips.at[i] && p->regions.at[i].kind == REGION_KIND_EACH;
            if (each)
                record_key(&a, TEXT("regions.kept-unlinked"), 1);
        }
        const struct column_link *columns = core_plan_links_selected_columns(&links);
        const struct style_unit_ref_style_value_reader_metrics_column_option_triple_option region_styles =
            core_plan_links_region_styles(&links);
        struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple region_tuple = {};
        const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *region_ref =
            nullptr;
        if (region_styles.some) {
            // The baked literal filter keeps the row, since the mounted-style bit is set.
            region_tuple = (struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple){
                host, *region_styles.value.first, region_styles.value.second, region_styles.value.third};
            region_ref = &region_tuple;
        }
        const struct region_shape_check shape = core_plan_links_region_shape(&links, p);
        struct slice shape_error = {};
        if (!shape.call)
            record_key(&a, TEXT("regions.unlinked"), 1);
        else if (!shape.call(p, region_ref, columns, &shape_error))
            record_key(&a, shape_error, 1);
    }
    // The plan's tables are plain lists, so a binding's slot is its id and a look's rows are read in order.
    const size_t count = p->bindings.count;
    const bool ignores_looks = p->looks.count != 0;
    const bool plays = ignores_looks && admission_host_plays_press(host);
    struct u32_bindings_row_pair_list pressed = {};
    if (plays)
        pressed = sites_pressed_rows(p);
    struct u32_list look_ids = {};
    EACH (look, p->looks)
        EXTEND(&look_ids, bindings_range_iter(look->bindings));
    size_t look_next = 0;
    struct key_table_slice_support_lower_option_size_u16_x4_tuple rules =
        key_table_slice_support_lower_option_size_u16_x4_tuple_new();
    // A host that shows the resting style reads no look but a pressed one, so another look's rows
    // need no support. A resting row can hold the same facts, so check each row alone.
    struct binding_page_list pages = {};
    struct binding_cache_size repeated = {};
    const bool use_repeated = (select & BOUND_STYLE) != 0 && !ignores_looks && count >= 128;
    if (use_repeated)
        repeated = binding_cache_size_new(count);
    size_t next = 0;
    size_t implied_count = 0;
    size_t refused_layout = 0;
    bool duplicate_layout = false;
    // First occurrences append their refusals in increasing slot order.
    struct size_slice_pair_list slot_events = {};
    struct u32_slice_map refused_axes = {};
    int8_t placed_grid = -1;
    const typeof(styles->block) block_guard = styles ? styles->block : nullptr;
    bool has_block = false;
    bool has_computed = false;
    bool missing_typography = false;
    bool missing_stacking = false;
    const typeof(styles->display_scope) display_scope = styles ? styles->display_scope : nullptr;
    struct display_scope scope = display_scope_new(p, order);
    const typeof(styles->grid.value.guard_in_scope) grid_guard =
        styles && styles->grid.some ? styles->grid.value.guard_in_scope : nullptr;
    const struct rotation_checks *rotations = styles && styles->paint ? styles->paint->rotation : nullptr;
    const struct filter_checks *filters = styles && styles->paint ? styles->paint->filter : nullptr;
    const struct column_link *selected_columns = core_plan_links_selected_columns(&links);
#if EXACT_NATIVE
    uint32_t native_required = 0;
#endif
    for (size_t index = 0; index < count; index++) {
        const uint32_t binding_id = index;
        const struct bindings_row original = plan_binding(p, binding_id);
        const bool switch_size = (select & LISTS) != 0 && buttons_implicit_control_size(original);
        const bool look = ignores_looks && look_next_if_eq(&look_ids, &look_next, binding_id);
        struct bindings_row b = original;
        bool look_row = look;
        const struct bindings_row *pressed_b = pressed_row(&pressed, binding_id);
        if (pressed_b) {
            b = *pressed_b;
            look_row = false;
        }
        if (b.kind == BINDING_KIND_STYLE && !b.written) {
            site(site_context, site_binding(binding_id), TEXT("style-binding.implied"));
            implied_count += !switch_size;
        }
        size_t s = index;
        if (use_repeated) {
            // A flat table needs a wire index for each occurrence. Its cached
            // positions and refusal sites live only as long as the current page.
            if (index != 0 && index % INSPECTION_PAGE == 0) {
                binding_cache_size_clear(&repeated);
                slot_events.count = 0;
            }
            s = binding_cache_size_get_or_insert_with(&repeated, b, index_of, &index);
        }
        if (s < next) {
            struct binding_page *page = &pages.at[s / INSPECTION_PAGE];
            if (use_repeated) {
                PUSH(&page->indices, page->indices.at[s % INSPECTION_PAGE]);
                next += 1;
            }
            const struct checked_binding *c = &page->rows.at[page->indices.at[s % INSPECTION_PAGE]];
            key_table_slice_support_lower_option_size_u16_x4_tuple_by_index_mut(&rules, c->rule_idx)->third +=
                1;
            // The first refusal at or after this slot, then the others of the same slot.
            size_t start = 0;
            size_t hi = slot_events.count;
            while (start < hi) {
                const size_t mid = start + (hi - start) / 2;
                if (slot_events.at[mid].first < s)
                    start = mid + 1;
                else
                    hi = mid;
            }
            for (size_t e = start; e < slot_events.count && slot_events.at[e].first == s; e++) {
                site(site_context, site_binding(binding_id), slot_events.at[e].second);
                record_key(&a, slot_events.at[e].second, 1);
            }
            if (c->refused_layout) {
                site(site_context, site_binding(binding_id), TEXT("style-binding.computed"));
                refused_layout += 1;
            }
            if (c->refused_axis.some)
                u32_slice_map_put(&refused_axes, binding_id, c->refused_axis.value);
            continue;
        }
        struct binding_emit emit = {site, site_context, &a, use_repeated, &slot_events, s, binding_id};
        if (!apple && host != ADMISSION_HOST_PORTABLE && swipes_authored_swipe_group(p, b))
            binding_emit_key(&emit, TEXT("value.SwipeActions"));
        missing_typography |=
            !missing_typography && !(styles && styles->typography) && style_selection_typography_style(b);
        missing_stacking |= !missing_stacking && (links.property_mask & PAINT_ORDER) == 0
                            && style_selection_stacking_style(b);
#if EXACT_NATIVE
        native_required |= native_tables_binding(b);
#endif
        // Grouped switches share the button size ordinal. Count their rule
        // only as implied metadata, separate from any button on the same page.
        const unsigned __int128 table_key = rule_key(b.kind, b.id) | ((unsigned __int128)switch_size << 24)
                                            | ((unsigned __int128)look_row << 25);
        const struct rule_make make = {b, look_row, switch_size, lookup, lookup_context, selected_columns};
        const struct u32_bool_pair found =
            key_table_slice_support_lower_option_size_u16_x4_tuple_get_or_insert_with(
                &rules, table_key, make_rule, (void *)&make);
        const uint32_t rule_idx = found.first;
        key_table_slice_support_lower_option_size_u16_x4_tuple_by_index_mut(&rules, rule_idx)->third += 1;
        const struct slice_support_lower_option_size_u16_x4_tuple *entry =
            key_table_slice_support_lower_option_size_u16_x4_tuple_by_index(&rules, rule_idx);
        const struct slice key = entry->first;
        const struct support_lower_option rule = entry->second;
        // A product for one app draws what its build has admitted.
        if (styled && native && translate_fixed_position(p, b))
            binding_emit_key(&emit, TEXT("layout.position.fixed"));
        if (styled && bindings_row_is_style(b, GENERATED_STYLE_ID_SAFE_AREA)
            && !domain_values(select, p, b, (struct u32_option){}, true, false, safe_area_value, nullptr))
            binding_emit_key(&emit, TEXT("value.style.safe_area"));
        // Only the Apple hosts paint a radial gradient or a second layer.
        if (GRADIENTS_LAYERS && !apple && bindings_row_is_style(b, GENERATED_STYLE_ID_BACKGROUND_IMAGE)
            && styles && gradients_paints_layers(p, b, styles->parse))
            binding_emit_key(&emit, TEXT("value.style.background_image"));
        // The angle and axis are checked together in each mount's scope.
        if (rule.some && paint_rotates(b) && !rotations)
            binding_emit_key(&emit, format("value.{}", key));
        const bool refused_transition =
            apple && (slice_is(key, "style.transition") || slice_is(key, "style.layout_transition"))
            && (!styles || !presentation_transition_supported(p, b, host, styles->parse));
        // A style row nothing lowers asks no style link of its product.
        const struct style_prop_id_option style =
            rule.some ? support_lower_style(rule.value) : (struct style_prop_id_option){};
        const bool lowered =
            b.kind == BINDING_KIND_STYLE && !(rule.some && rule.value.kind == SUPPORT_LOWER_METADATA);
        const bool filter = rule.some && rule.value.kind == SUPPORT_LOWER_PAINT
                            && rule.value.paint == GENERATED_STYLE_ID_FILTER;
        const bool controls_need_style = controls && (filter || selected_single_writer(style).some);
        struct slice unlinked = {};
        bool has_unlinked = true;
        if (filter && (styled || controls) && !filters)
            unlinked = TEXT("paint.unlinked");
        else if (!styled && (lowered || style.some))
            unlinked = TEXT("style.unlinked");
        else if ((select & BORDERS) == 0 && style.some && style_prop_id_border_style_side(style.value).some)
            unlinked = TEXT("style.border-unlinked");
        else if (!words && word_binding(b, EXACT_NATIVE))
            unlinked = TEXT("property-words.unlinked");
        else
            has_unlinked = false;
        struct checked_binding c = {};
        c.rule_idx = rule_idx;
        c.refused_transition = refused_transition;
        c.svg_transition = apple && slice_is(key, "style.transition") && presentation_names_svg(p, b);
        if (has_unlinked) {
            if (scroll_bound_overflow(p, b)) {
                c.refused_axis = (struct slice_option){true, TEXT("style.unlinked")};
                u32_slice_map_put(&refused_axes, binding_id, TEXT("style.unlinked"));
            } else {
                binding_emit_key(&emit, unlinked);
            }
            struct code_value unused_value = {};
            struct expression_error literal_error = {};
            if (controls_need_style
                && !code_scan_literal(scan, inspection_code_at(&code, b.expr), &unused_value,
                                      &literal_error)) {
                site(site_context, site_binding(binding_id), TEXT("style-binding.computed"));
                refused_layout += 1;
                c.refused_layout = true;
            }
        } else if (words && !apple && slice_is(key, "style.press_haptic")) {
            c.check_press_target = code_selected_press_cue(p, b, links.property_mask);
        } else if (rule.some) {
            struct code_value value = {};
            struct expression_error error = {};
            if (code_scan_literal(scan, inspection_code_at(&code, b.expr), &value, &error)) {
                literals_inspect(p, links, b, key, rule.value, value, &c, binding_emit_key, &emit);
            } else if (error.kind == EXPRESSION_ERROR_SHAPE) {
                binding_emit_key(&emit, TEXT("expression.literal-shape"));
            } else {
                // Err(Opcode(op)): the value has no literal, so its rule may still be decided by the evaluator.
                const enum opcode op = error.opcode;
                if (words && rule.value.kind == SUPPORT_LOWER_PROPERTY
                    && (rule.value.property.kind == PROPERTIES_FIELD_ROLE
                        || (rule.value.property.kind == PROPERTIES_FIELD_STRING
                            && rule.value.property.string == STRING_PROPERTY_NAVIGATION_BAR))) {
                    const struct u32_option slot =
                        bytecode_direct(inspection_code_at(&code, b.expr), OPCODE_LOAD_SLOT);
                    struct code_value initial = {};
                    struct expression_error initial_error = {};
                    if (slot.some
                        && code_scan_literal(scan, inspection_code_at(&code, plan_slot(p, slot.value)->init),
                                             &initial, &initial_error)
                        && initial.kind == CODE_VALUE_STR
                        && !translate_first_word(rule.value, plan_str(p, initial.str)))
                        binding_emit_key(&emit, format("value.{}", key));
                }
                const bool paint = rule.value.kind == SUPPORT_LOWER_PAINT
                                   || rule.value.kind == SUPPORT_LOWER_PLACEHOLDER_COLOUR;
                const bool edge_missing = links.product.some && style.some
                                          && style_prop_id_paints_edge(style.value)
                                          && !u16_contains(links.product.value.bound_edges, b.id);
                // The entry's own selection reads the guard, whatever binder its links name.
                const bool unchecked_environment =
                    style.some && styles
                    && (!styles->insets || (style_prop_id_font_math(style.value) && !styles->font_math)
                        || (style.value.value == STYLE_PROP_ID_LINE_HEIGHT.value && !styles->named));
                struct guard_values guard = {
                    .p = p,
                    .b = b,
                    .style = style,
                    .styles = styles,
                    .environment = unchecked_environment,
                    .c = &c,
                };
                // Explicit lines and spans can leave holes in an automatic row.
                const bool grid_missing = style.some && style_prop_id_grid_template(style.value)
                                          && (!grid_guard || placed_grid_once(p, &placed_grid)
                                              || !(styles && styles->grid.some && styles->grid.value.tracks
                                                   && styles->grid.value.tracks(p, b).some));
                const bool closed = code_guarded_values(select, p, b, guard_values_add, &guard);
                if (closed && guard.has_gap)
                    binding_emit_key(&emit, guard.gap);
                const bool calls = (links.property_mask & GUARD_CALLS) != 0;
                const bool dynamic = !links.product.some && (select & GUARD_CALLS) != 0;
                bool masked;
                if (filter && closed) {
                    const struct bool_option guard_input =
                        filters && filters->inputs ? filters->inputs(p, b) : (struct bool_option){};
                    c.node_check = dynamic || (guard_input.some && guard_input.value);
                    masked = !guard_input.some || (guard_input.value && !calls);
                } else {
                    masked = (select & GUARD_CALLS) != 0 && !calls && style.some
                             && style.value.value == STYLE_PROP_ID_DISPLAY.value
                             && computed_inline_guard_calls(p, b);
                }
                const bool paint_ready =
                    paint && (!filter || ((select & MOUNTED_STYLE) != 0 && (closed || dynamic)));
                c.computed =
                    !masked && !edge_missing && (!guard.block || (!guard.other_display && block_guard))
                    && !grid_missing && (select & BOUND_STYLE) != 0
                    && ((style.some && (closed || computed_open_style_supported(style.value))) || paint_ready)
                    && styles
                    && style_unit_prepare(styles, p, b, paint, (struct computed_mounted_option){},
                                          links.style_column)
                           != nullptr;
                has_computed |= c.computed;
                if (c.computed && guard.block) {
                    has_block = true;
                    c.block_choice = (struct bool_option){true, guard.none};
                }
                const bool dynamic_field_type = rule.value.kind == SUPPORT_LOWER_CONTROL_TYPE && words
                                                && selected_columns != nullptr
                                                && theme_dynamic_text_input_type(p, b);
                if (links_positions(select) && style.some && style.value.value == STYLE_PROP_ID_POSITION.value
                    && !closed) {
                    // Defer this finding until the box pass can name its node.
                } else if (!c.computed && style.some && style.value.value == STYLE_PROP_ID_OVERFLOW_X.value) {
                    const struct slice gap = binding_gap(&links, styles, false, closed);
                    c.refused_axis = (struct slice_option){true, gap};
                    u32_slice_map_put(&refused_axes, binding_id, gap);
                } else if (!c.computed && (masked || controls_need_style)) {
                    site(site_context, site_binding(binding_id), TEXT("style-binding.computed"));
                    refused_layout += 1;
                    c.refused_layout = true;
                } else if (!c.computed && !dynamic_field_type && rule.value.kind != SUPPORT_LOWER_PROPERTY
                           && rule.value.kind != SUPPORT_LOWER_COLUMN
                           && !(rule.value.kind == SUPPORT_LOWER_METADATA && b.kind == BINDING_KIND_STYLE
                                && (b.id == GENERATED_STYLE_ID_ROTATE_AXIS
                                    || bindings_row_is_style(b, GENERATED_STYLE_ID_CURSOR)
                                    || bindings_row_is_style(b, GENERATED_STYLE_ID_FONT_SMOOTHING)
                                    || theme_contextual(links)
                                    || ((select & COMPONENTS) != 0 && p->component_defs.count != 0)))
                           && !(rule.value.kind == SUPPORT_LOWER_CONTROL_TYPE && theme_contextual(links))
                           && core_eval_supported_opcode(op)) {
                    if (rule.value.kind == SUPPORT_LOWER_CONTROL_TYPE) {
                        binding_emit_key(&emit, format("value.{}", key));
                    }
#if EXACT_ANDROID_DIAGNOSTICS
                    else if (bindings_row_is_style(b, GENERATED_STYLE_ID_ANIMATION)) {
                        binding_emit_key(&emit, TEXT("animation.unreadable"));
                    } else if (bindings_row_is_style(b, GENERATED_STYLE_ID_BACKGROUND_IMAGE)) {
                        binding_emit_key(&emit, TEXT("background-image.unreadable"));
                    }
#endif
                    else {
                        binding_emit_key(&emit, edge_missing ? TEXT("style.border-binding-unlinked")
                                                : (paint || style.some)
                                                    ? binding_gap(&links, styles, paint, closed)
                                                    : TEXT("style-binding.computed"));
                    }
                }
            }
        }
        c.percent_block_offset =
            (select & BOUND_STYLE) != 0 && c.computed && style_selection_percent_block_offset(p, b, styles);
        c.reverse_scroll = styled && bindings_row_is_style(b, GENERATED_STYLE_ID_FLEX_DIRECTION)
                           && scroll_reverses_scroll(p, b);
        c.node_check |= c.reverse_scroll || c.check_press_target || c.refused_transition || c.svg_transition
                        || c.refused_axis.some || selected_needs_node_check(b, rule, c.computed);
        next += 1;
        if (s % INSPECTION_PAGE == 0) {
            const struct binding_page fresh = {};
            PUSH(&pages, fresh);
        }
        struct binding_page *last_page = &pages.at[pages.count - 1];
        struct slice_support_lower_option_size_u16_x4_tuple *rule_entry =
            key_table_slice_support_lower_option_size_u16_x4_tuple_by_index_mut(&rules, rule_idx);
        uint16_t *recent = rule_entry->fourth.at;
        bool recent_hit = false;
        uint16_t slot_idx = 0;
        for (uint32_t k = 0; k < 4 && !recent_hit; k++) {
            const uint16_t i = recent[k];
            if (i < last_page->rows.count && checked_binding_equal(&last_page->rows.at[i], &c)) {
                recent_hit = true;
                slot_idx = i;
            }
        }
        if (recent_hit) {
            PUSH(&last_page->indices, slot_idx);
        } else {
            for (uint32_t k = 3; k > 0; k--)
                recent[k] = recent[k - 1];
            recent[0] = last_page->rows.count;
            PUSH(&last_page->indices, recent[0]);
            PUSH(&last_page->rows, c);
        }
    }
    record_key(&a, TEXT("style-binding.implied"), implied_count);
    EACH (entry, key_table_slice_support_lower_option_size_u16_x4_tuple_values(&rules))
        record_key(&a, entry->first, entry->third);
    record_key(&a, TEXT("layout.typography-unlinked"), missing_typography);
#if EXACT_NATIVE
    {
        const uint16_t sel = GENERATED_STYLE_ID_USER_SELECT;
        const struct slice_support_lower_option_size_u16_x4_tuple *user_select =
            key_table_slice_support_lower_option_size_u16_x4_tuple_get(&rules,
                                                                       rule_key(BINDING_KIND_STYLE, sel));
        const bool linked = support_unread_style(select, sel) && user_select && user_select->second.some;
        native_required |= native_tables_handlers(p, linked);
        record_key(&a, TEXT("prop.native-tables-unlinked"), count_ones(native_required & ~native_tables));
    }
#endif
    if (!links.layout && links_needs_layout(p))
        record_key(&a, TEXT("layout.container-unlinked"), 1);
    if (styled && links.product.some && (!links.product.value.flex || !links.product.value.grid)) {
        const struct product product = links.product.value;
        const struct bool_bool_pair solvers =
            (select & LISTS) != 0 ? computed_solvers(p) : computed_declared_solvers(p);
        const bool flex =
            solvers.first || (!product.flex && core_plan_links_sheet_headers(links, p, host).call != nullptr);
        record_key(&a, layout_refusal_key_key(LAYOUT_REFUSAL_KEY_UNLINKED_FLEX), flex && !product.flex);
        record_key(&a, layout_refusal_key_key(LAYOUT_REFUSAL_KEY_UNLINKED_GRID),
                   solvers.second && !product.grid);
    }
    struct box_summary_list boxes = {};
    struct size_list children = selected_child_counts(p);
    typeof_unqual(links.regions.value.tree->paragraphs) paragraphs = nullptr;
    const bool has_list_props = has_rule(&rules, BINDING_KIND_PROP, GENERATED_PROP_ID_VIRTUALIZED)
                                || has_rule(&rules, BINDING_KIND_PROP, GENERATED_PROP_ID_INITIAL_ITEM_COUNT)
                                || has_rule(&rules, BINDING_KIND_PROP, GENERATED_PROP_ID_REACH_MARGIN);
    const bool computed_appearance =
        has_computed && has_rule(&rules, BINDING_KIND_STYLE, GENERATED_STYLE_ID_APPEARANCE);
    struct in_region_span in_region = {.p = p, .links = &links};
    struct bool_list horizontal_ports = {};
    bool horizontal_ports_known = false;
    struct u32_set_option glyph_sites = {};
    struct u32_set_option split = {};
    const struct offset_link *offsets = styles && styles->offsets ? styles->offsets : nullptr;
    struct offset_bases offset_bases = {};
    struct component_cache components = {};
    struct mounts_mounts mounts = {.plan = p, .components = &components};
    struct style_opt_outs opt_outs = style_opt_outs_new(mounts, uikit ? ADMISSION_HOST_UI_KIT : host);
    opt_outs.preview = preview;
    size_t node_counts[256] = {};
    struct inspection_node_info node_info[256] = {};
    size_t arm_nodes = 0;
    size_t surface_nodes = 0;
    const bool cache_boxes = styled && p->nodes.count >= 128;
    struct box_cache box_cache = box_cache_new();
    struct u32_list sig = {};
    struct style_selection_positions_option_list choices = {};
    struct key_table_bool guard_checked = key_table_bool_new();
    const bool has_semantic_tag =
        words && has_rule(&rules, BINDING_KIND_PROP, GENERATED_PROP_ID_SEMANTIC_TAG);
    const bool has_refreshing = has_rule(&rules, BINDING_KIND_PROP, GENERATED_PROP_ID_REFRESHING);
    const bool has_submit = lookup(lookup_context, TEXT("handlers.event.submit")).some;
    const bool has_error = lookup(lookup_context, TEXT("handlers.event.error")).some;
    const bool has_drag_start = lookup(lookup_context, TEXT("handlers.event.scrolldragstart")).some;
    const bool has_drag_end = lookup(lookup_context, TEXT("handlers.event.scrolldragend")).some;
    const bool has_refresh = lookup(lookup_context, TEXT("handlers.event.refresh")).some;
    const bool surfaces = (!EXACT_CORE_PRODUCT || EXACT_APPLE_WORLD) && (apple || host == ADMISSION_HOST_GTK);
    const bool reports = AUDIO_REPORTS && (apple || host == ADMISSION_HOST_ANDROID_CANVAS);
    const bool no_images = reports && !apple && !IMAGE_NODES && (select & links.property_mask & IMAGES) == 0;
#if CORE_PLAN_DESKTOP_AUDIO
    const struct native_tables *media =
        (links.native && host == ADMISSION_HOST_PORTABLE && links.native->desktop_audio) ? links.native
                                                                                         : nullptr;
#endif
#if !EXACT_CORE_PRODUCT
    const bool keeps_no_drags = host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_APP_KIT
                                || host == ADMISSION_HOST_ANDROID_CANVAS
                                || host == ADMISSION_HOST_ANDROID_HYBRID;
#endif
    const bool android_motion =
        styled && host == ADMISSION_HOST_ANDROID_CANVAS
        && (has_rule(&rules, BINDING_KIND_STYLE, GENERATED_STYLE_ID_ROTATE)
            || has_rule(&rules, BINDING_KIND_STYLE, GENERATED_STYLE_ID_ROTATE_AXIS)
            || has_rule(&rules, BINDING_KIND_STYLE, GENERATED_STYLE_ID_LAYOUT_TRANSITION));
    const struct filter_checks *node_filters =
        (filters && (styled || controls)
         && (host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_ANDROID_CANVAS))
            ? filters
            : nullptr;
    struct node_sites sink = {site, site_context, &a};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const uint32_t node_id = i;
        const struct nodes_row n = p->nodes.at[i];
        if ((select & links.property_mask & LISTS) != 0
            && (n.node_type == GENERATED_NODE_TYPE_LIST || n.handlers.len != 0 || has_list_props)) {
            lists_inspect(p, node_id, links, target, children_fixed, (void *)&children, lists_count, &sink);
        }
        if (computed_appearance
            && (n.node_type == GENERATED_NODE_TYPE_CONTROL || n.node_type == GENERATED_NODE_TYPE_PRESSABLE
                || n.node_type == GENERATED_NODE_TYPE_TEXT_INPUT)) {
            const struct u32_list ids = bindings_range_iter(n.bindings);
            bool found = false;
            uint32_t found_id = 0;
            for (size_t k = 0; k < ids.count && !found; k++) {
                const struct checked_binding *checked = binding_checked(&pages, ids.at[k]);
                const struct support_lower_option rule =
                    key_table_slice_support_lower_option_size_u16_x4_tuple_by_index(&rules, checked->rule_idx)
                        ->second;
                if (checked->computed && rule_style(rule).some
                    && rule_style(rule).value.value == STYLE_PROP_ID_APPEARANCE.value) {
                    found = true;
                    found_id = ids.at[k];
                }
            }
            if (found) {
                const struct slice key = TEXT("style-binding.control-inheritance");
                site(site_context, site_node_binding(node_id, found_id), key);
                record_key(&a, key, 1);
            }
        }
#if EXACT_NATIVE
        if (has_semantic_tag && p->router.some && n.parent.some
            && node_has_prop(p, plan_node(p, n.parent.value), GENERATED_PROP_ID_NAVIGATION_KEY)
            && node_has_covered_header(p, n, &code)) {
            record_key(&a, TEXT("layout.covered-header"), 1);
        }
#endif
        const bool regional_description =
            has_semantic_tag
            && tags_inspect(p, &n, links.regions.some ? links.regions.value.descriptions : nullptr,
                            in_region_callback, &in_region, count_missing, &a);
        struct inspection_node_info *info = &node_info[n.node_type];
        if (!info->set) {
            const struct slice kind = style_selection_ordinal(TEXT("node"), NODES, n.node_type);
            const struct support_lower_option found = lookup(lookup_context, kind);
            info->is_text =
                found.some && found.value.kind == SUPPORT_LOWER_NODE && layout_kind_is_text(found.value.node);
            info->name = catalog_name(NODES, n.node_type);
            info->set = true;
        }
        const struct slice_option name = info->name;
        const bool text = info->is_text;
        if (!EXACT_CORE_PRODUCT && (host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_APP_KIT)
            && name_is(name, TEXT("Image")) && runs_in_text(&opt_outs.mounts, &n)
            && !runs_run_symbol(p, &n)) {
            const struct slice key = TEXT("nodes.image-in-text");
            site(site_context, site_node(node_id), key);
            record_key(&a, key, 1);
        }
        node_counts[n.node_type] += 1;
        arm_nodes += n.arm.some;
        surface_nodes += n.surface.some;
        bool listening = false;
#if CORE_PLAN_DESKTOP_AUDIO
        listening = name_is(name, TEXT("Video")) && media && desktop_media(p, &n, media);
#endif
        const bool player = reports && name_is(name, TEXT("Video"));
        if (name_is(name, TEXT("Video")) && !listening) {
            const bool sound = media_is_audio(p, &n);
#if CORE_PLAN_DESKTOP_AUDIO
            if (media && !sound)
                record_key(&a, TEXT("node.UnsupportedVideo"), 1);
#endif
            const bool plays = host == ADMISSION_HOST_UI_KIT
                               || (host == ADMISSION_HOST_ANDROID_CANVAS && media_unmoved_audio(p, &n));
            if (sound && !(plays && media_foreground_audio(p, &n)))
                record_key(&a, TEXT("node.Audio"), 1);
#if !EXACT_CORE_PRODUCT
            // The linker checks player options before it emits a product.
            if (!sound && (select & CARRIED) != 0)
                media_check_video(p, node_id, host, &a, site, site_context);
#endif
            if (!preview
                && !(host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_APP_KIT
                     || host == ADMISSION_HOST_ANDROID_CANVAS)) {
                EACH (id, bindings_range_iter(n.bindings)) {
                    if (media_requests_playback_controls(p, plan_binding(p, *id)))
                        record_key(&a, TEXT("value.prop.controls"), 1);
                }
            }
        }
#if EXACT_NATIVE
        if (words && name_is(name, TEXT("TextInput"))) {
            size_t bad = 0;
            EACH (id, bindings_range_iter(n.bindings)) {
                if (!binding_checked(&pages, *id)->literal.some)
                    continue;
                const struct slice_option word =
                    native_tables_unsupported_field_type(p, plan_binding(p, *id));
                if (word.some && !(COLOR_WELLS && slice_equal(word.value, TEXT("color"))))
                    bad++;
            }
            record_key(&a, TEXT("value.prop.type"), bad);
        }
#endif
        if (!clips.some && scroll_needs_clips(p, &n))
            record_key(&a, TEXT("layout.clips-unlinked"), 1);
        // The scene clips a node on both axes or neither.
        if (name_is(name, TEXT("ScrollView")) || ((select & LISTS) != 0 && name_is(name, TEXT("List")))) {
            const struct bool_x2 axes = scroll_axes(clips, p, &n);
            if (axes.at[0] != axes.at[1])
                record_key(&a, TEXT("layout.overflow-axis"), 1);
        }
        // The core sizes controls from schema metrics (LLP 1069.001).
        bool button = false;
        bool button_box = false;
        if (name_is(name, TEXT("Control"))) {
            button = sites_button(p, &n);
            if (!button && !sites_progress(p, &n).some && !sites_form_control(p, &n).some && !controls)
                record_key(&a, TEXT("layout.control-metrics"), 1);
        } else if (name_is(name, TEXT("Pressable"))) {
            button_box = sites_button_box(p, &n);
        }
#if !EXACT_CORE_PRODUCT
        if (keeps_no_drags) {
            const struct u32_option item = native_tables_private_item(p, &n);
            if (item.some) {
                const struct slice key = TEXT("value.prop.dataTransfer");
                site(site_context, site_node_binding(node_id, item.value), key);
                record_key(&a, key, 1);
            }
        }
#endif
        const struct u32_list handler_ids = handlers_range_iter(n.handlers);
        for (size_t k = 0; k < handler_ids.count; k++) {
            const uint32_t handler_id = handler_ids.at[k];
            const struct handlers_row *handler = plan_handler(p, handler_id);
            const enum event_kind event = handler->event;
            struct slice_option key = {};
            bool matched = false;
// The first arm whose pattern and guard both hold decides the handler, even when it admits none.
#define ARM(cond) (!matched && (cond) && (matched = true))
            if (ARM(event == EVENT_KIND_CONTEXTMENU && PARAGRAPH_MENUS && host == ADMISSION_HOST_APP_KIT
                    && style_selection_selectable_text(p, node_id, host)
                    && !style_selection_paragraph_menu_veto(p, &n).some))
                key = key_if(true, TEXT("handlers.contextmenu-conditional"));
            else if (ARM(event == EVENT_KIND_HOVER && host != ADMISSION_HOST_UI_KIT
                         && host != ADMISSION_HOST_APP_KIT && takes_one(p, handler, 1)))
                key = key_if(true, TEXT("handlers.hover-event"));
#if !EXACT_CORE_PRODUCT
            else if (ARM(event == EVENT_KIND_DRAGEND && keeps_no_drags && takes_one(p, handler, 0)))
                key = key_if(true, TEXT("handlers.dragend-event"));
#endif
            else if (ARM((event == EVENT_KIND_POINTERDOWN || event == EVENT_KIND_POINTERUP
                          || event == EVENT_KIND_POINTERCANCEL)
                         && host == ADMISSION_HOST_GTK && !sites_range_input(p, &n)))
                key = key_if(true, TEXT("handlers.pointer-target"));
            else if (ARM(event == EVENT_KIND_DROP))
                key = drop_key(p, &n);
            else if (ARM(event == EVENT_KIND_PAN && host == ADMISSION_HOST_ANDROID_CANVAS
                         && presentation_owns_drag(p, &n)))
                key = key_if(true, TEXT("handlers.pan-target"));
            else if (ARM(event == EVENT_KIND_SELECTIONCHANGE && uikit
                         && !native_tables_editor(p, &n, SITES_SITE_SELECTION)))
                key = key_if(true, TEXT("handlers.selectionchange-target"));
            else if (ARM(event == EVENT_KIND_TOGGLE && host == ADMISSION_HOST_ANDROID_CANVAS
                         && !swipes_has_swipe(p, &n)))
                key = key_if(true, TEXT("handlers.toggle-target"));
            // UIKit reports the search of a header and a row's swipe, and no popover.
            else if (ARM(event == EVENT_KIND_TOGGLE && uikit && !name_is(name, TEXT("TextInput"))
                         && !swipes_has_swipe(p, &n)))
                key = key_if(true, TEXT("handlers.toggle-target"));
            else if (ARM(event == EVENT_KIND_SUBMIT && has_submit && !name_is(name, TEXT("NativeView"))
                         && (!name_is(name, TEXT("TextInput")) || node_has_textarea_tag(p, &n, &code))))
                key = key_if(true, TEXT("handlers.submit-target"));
            // Only GTK reports a failed import. A session without a presenter takes any plan.
#if !EXACT_CORE_PRODUCT || EXACT_LINUX
            else if (ARM(event == EVENT_KIND_ERROR && sites_file_input(p, &n)))
                key = key_if(host != ADMISSION_HOST_GTK && !preview, TEXT("handlers.file-error"));
#endif
#if CORE_PLAN_DESKTOP_AUDIO
            else if (ARM(event == EVENT_KIND_ERROR && media && !listening
                         && (links.property_mask & IMAGE_ERRORS) == 0))
                key = key_if(true, TEXT("handlers.error-target"));
#endif
            else if (ARM(reports && media_player_event(event)))
                key = key_if(!player, TEXT("handlers.player-target"));
            else if (ARM(VIDEO_PICTURE && (apple || host == ADMISSION_HOST_ANDROID_CANVAS)
                         && media_picture_event(event)))
                key = key_if(!name_is(name, TEXT("Video")), TEXT("handlers.picture-target"));
            // A player can bring this event to an app that has no images.
            else if (ARM(event == EVENT_KIND_ERROR && no_images && name_is(name, TEXT("Image"))))
                add_missing(&a, TEXT("handlers.event.error"));
            // An app's surface can fail. A build refuses the handler of other canvases.
            else if (ARM(event == EVENT_KIND_ERROR && surfaces && n.surface.some)) {
                // Refused by design: no admission.
            } else if (ARM(event == EVENT_KIND_ERROR && has_error && !name_is(name, TEXT("Image"))
                           && !listening && !player))
                key = key_if(true, TEXT("handlers.error-target"));
            else if (ARM(event == EVENT_KIND_SCROLLDRAGSTART && has_drag_start
                         && !native_tables_is_refresh_owner(n.node_type)))
                key = key_if(true, TEXT("handlers.scrolldragstart-target"));
            else if (ARM(event == EVENT_KIND_SCROLLDRAGEND && has_drag_end
                         && !native_tables_is_refresh_owner(n.node_type)))
                key = key_if(true, TEXT("handlers.scrolldragend-target"));
            else if (ARM(event == EVENT_KIND_REFRESH && has_refresh
                         && !native_tables_is_refresh_owner(n.node_type)))
                key = key_if(true, TEXT("handlers.refresh-target"));
#if CORE_PLAN_DESKTOP_AUDIO
            else if (ARM(!listening))
                key = media ? desktop_media_target_error(media, event) : (struct slice_option){};
#endif
#undef ARM
            if (key.some) {
                site(site_context, site_handler(node_id, handler_id), key.value);
                record_key(&a, key.value, 1);
            }
        }
        if (has_refreshing && !native_tables_is_refresh_owner(n.node_type)
            && native_tables_node_binds_refreshing(p, &n))
            record_key(&a, TEXT("prop.refreshing-target"), 1);
        struct box_kind kind = {
            .text = text,
            .button = button,
            .control = name_is(name, TEXT("Control")),
            .field = name_is(name, TEXT("TextInput")),
            .image = name_is(name, TEXT("Image")),
            .metadata = name_is(name, TEXT("Head")),
        };
        if (button_box && links.product.some && !links.product.value.buttons)
            record_key(&a, TEXT("layout.button-frame-unlinked"), 1);
        const struct u32_option node_parent = plan_layout_parents(p, &n);
        const bool direct_child =
            !kind.image || !node_parent.some || !plan_layout_parents(p, &p->nodes.at[node_parent.value]).some;
        const bool controls_on = (select & links.property_mask & CONTROLS) != 0;
        bool any_node_check = false;
        bool has_percent = false;
        uint8_t writers[3] = {};
        sig.count = 0;
        const struct u32_list node_ids = bindings_range_iter(n.bindings);
        for (size_t k = 0; k < node_ids.count; k++) {
            const uint32_t id = node_ids.at[k];
            const struct checked_binding *checked = binding_checked(&pages, id);
            any_node_check |= checked->node_check;
            has_percent |= checked->percent_block_offset;
            if (cache_boxes)
                PUSH(&sig, binding_sig_index(&pages, id));
            const struct support_lower_option rule = rule_of(&rules, checked->rule_idx);
            // A product without styles or host controls does not link these checks.
            if (rule.some && rule.value.kind == SUPPORT_LOWER_PAINT && (styled || controls_on)) {
                struct linked_opt_context linked = {&pages, &rules, &opt_outs, &n};
                const struct slice_option refusal =
                    sites_shadow_refusal(p, &components, n, (struct u16_u32_pair){rule.value.paint, id}, text,
                                         children_fixed(&children, i, 0), node_filters,
                                         styles ? styles->parse : nullptr, linked_opt, &linked);
                if (refusal.some) {
                    site(site_context, site_node_binding(node_id, id), refusal.value);
                    record_key(&a, refusal.value, 1);
                }
            }
            const struct bindings_row b = plan_binding(p, id);
            const struct style_prop_id_option style = rule_style(rule);
            if (links_positions(select) && style.some && style.value.value == STYLE_PROP_ID_POSITION.value
                && !checked->literal.some) {
                const struct style_selection_positions_option known =
                    style_selection_positions_of(p, b, styles);
                if (known.some) {
                    while (choices.count <= i)
                        PUSH(&choices, (struct style_selection_positions_option){});
                    choices.at[i] = known;
                } else {
                    site(site_context, site_node_binding(node_id, id), TEXT("style-binding.computed"));
                    refused_layout += 1;
                }
            }
            const struct size_option writer = selected_single_writer(style);
            if (writer.some && writers[writer.value] < UINT8_MAX)
                writers[writer.value]++;
        }
        // A percentage offset needs the basis proved for this node's own parent.
        struct box_gap_context gap = {&a, &duplicate_layout, regional_description};
        struct box_build build = {
            .p = p,
            .n = n,
            .pages = &pages,
            .rules = &rules,
            .styles = styles,
            .offsets = offsets,
            .offset_bases = &offset_bases,
            .offset_basis = {},
            .links = &links,
            .host = host,
            .direct_child = direct_child,
            .select = select,
        };
        const struct box_summary summary =
            box_cache_inspect_or_cached(&box_cache, cache_boxes && !has_percent, kind, direct_child, sig,
                                        box_gap_record, &gap, box_build_summary, &build);
        if (children.at[i] == SIZE_MAX && box_summary_is_leaf(summary)) {
            if (links.regions.some && links.regions.value.tree->paragraphs != nullptr
                && n.node_type == GENERATED_NODE_TYPE_TEXT)
                paragraphs = links.regions.value.tree->paragraphs;
            else
                regions_reject(node_id, &a, site, site_context);
        }
        PUSH(&boxes, summary);
        if (!any_node_check)
            continue;
        const bool painted_leaf = android_motion && children_fixed(&children, i, 0)
                                  && (name_is(name, TEXT("Text")) || name_is(name, TEXT("Image"))
                                      || name_is(name, TEXT("View")) || name_is(name, TEXT("Pressable")));
        struct box_moves_context moves = {p, &n, painted_leaf, name_is(name, TEXT("View"))};
        struct bool_option rotation = {};
        const struct u32_list binding_ids = bindings_range_iter(n.bindings);
        for (size_t k = 0; k < binding_ids.count; k++) {
            const uint32_t id = binding_ids.at[k];
            const struct checked_binding *checked = binding_checked(&pages, id);
            if (!checked->node_check)
                continue;
            const struct bindings_row b = plan_binding(p, id);
            const struct support_lower_option rule = rule_of(&rules, checked->rule_idx);
            const struct slice bname = rule_name(&rules, checked->rule_idx);
            const struct admission_site location = site_node_binding(node_id, id);
            struct fit_runs_context runs = {&children, &opt_outs.mounts};
            const struct slice_option refusal =
                selected_style_refusal(p, &n, b, rule.some, host == ADMISSION_HOST_UI_KIT);
            if (refusal.some)
                mark_at(&a, site, site_context, location, refusal.value, true);
            bool refused = false;
            if (bindings_row_is_style(b, GENERATED_STYLE_ID_FIELD_SIZING)
                || bindings_row_is_style(b, GENERATED_STYLE_ID_RESIZE))
                refused = !sites_editor_sizing(p, &n, b);
            else if (bindings_row_is_style(b, GENERATED_STYLE_ID_FIT) && apple) {
                refused = !sites_shrinks_lines(p, node_id, b, fit_runs_callback, &runs);
            } else if (bindings_row_is_style(b, GENERATED_STYLE_ID_FIT))
                refused = !sites_shrinks_one_line(p, node_id, b, children_leaf, &children);
            if (refused && rule.some)
                mark_at(&a, site, site_context, location, format("value.{}", bname), true);
            if (checked->check_press_target && (!name_is(name, TEXT("Text")) || code_has_press_action(p, &n)))
                mark_at(&a, site, site_context, location, TEXT("value.style.press_haptic"), true);
            // The vector catalogue checks the lists on the elements of a drawing.
            if (!sites_in_svg(&n)
                && (checked->refused_transition || (checked->svg_transition && !name_is(name, TEXT("Svg")))))
                mark_at(&a, site, site_context, site_binding(id), format("value.{}", bname), true);
            if (checked->reverse_scroll && (name_is(name, TEXT("ScrollView")) || name_is(name, TEXT("List"))))
                mark_at(&a, site, site_context, location,
                        layout_refusal_key_key(LAYOUT_REFUSAL_KEY_REVERSE_SCROLL), true);
            if (!name_is(name, TEXT("View")) && bindings_row_is_style(b, GENERATED_STYLE_ID_BACKGROUND_IMAGE))
                mark_at(&a, site, site_context, location, TEXT("value.style.background_image"), true);
            if (android_motion) {
                const struct slice_option motion =
                    presentation_android_motion_refusal(p, b, painted_leaf, box_moves_callback, &moves);
                if (motion.some)
                    mark_at(&a, site, site_context, site_binding(id), motion.value, true);
            }
            if (rotations && (uikit || preview)
                && bindings_row_is_prop(b, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR)) {
                if (rotations->photo) {
                    const struct u32_u32_pair_option photo = rotations->photo(p, node_id);
                    if (photo.some)
                        mark_at(&a, site, site_context,
                                site_node_binding(photo.value.first, photo.value.second),
                                TEXT("value.style.rotate"), true);
                } else {
                    mark_at(&a, site, site_context, location, TEXT("style.value-unlinked"), true);
                }
            }
            if (rule.some && paint_rotates(b) && rotations && styles) {
                if (!rotation.some) {
                    const bool calls = (select & links.property_mask & GUARD_CALLS) != 0;
                    rotation = (struct bool_option){true, rotations->node(p, &n, host, styles->parse, calls)};
                }
                if (!rotation.value)
                    mark_at(&a, site, site_context, location, format("value.{}", bname), true);
            }
            if (bindings_row_is_style(b, GENERATED_STYLE_ID_TRANSFORM_ORIGIN)
                && (!apple
                    || (styles && styles->paint && styles->paint->scale_origin
                        && styles->paint->scale_origin(p, &n, b))))
                mark_at(&a, site, site_context, location, TEXT("value.style.transform_origin"), true);
            // The label that paints the box of a run draws solid edges only.
            if (!EXACT_CORE_PRODUCT && rule.some
                && (host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_APP_KIT) && rule_style(rule).some
                && style_prop_id_border_style_side(rule_style(rule).value).some
                && !solid_edges(bindings_row_direct_text(b, p)) && name_is(name, TEXT("Text"))
                && runs_in_text(&opt_outs.mounts, &n))
                mark_at(&a, site, site_context, location, TEXT("value.style.border_style-run"), true);
            // A container declaration needs inherited invalidation on all its symbol descendants.
            if (!name_is(name, TEXT("Image"))
                && (bindings_row_is_style(b, GENERATED_STYLE_ID_SYMBOL_RENDERING)
                    || bindings_row_is_style(b, GENERATED_STYLE_ID_SYMBOL_PALETTE)))
                mark_at(&a, site, site_context, location, format("value.{}", bname), true);
            // Several nodes can share a binding. Report its missing link once.
            struct slice axis_key = {};
            if (u32_slice_map_remove(&refused_axes, id, &axis_key)) {
                if (controls_on) {
                    mark_at(&a, site, site_context, site_binding(id), TEXT("style-binding.computed"), false);
                    refused_layout += 1;
                } else {
                    mark_at(&a, site, site_context, site_binding(id), axis_key, true);
                }
            }
            // A scroll view can be a cell even when no list binds its own axis.
            // Native frames omit the end padding the list adds at mount.
            if (checked->computed && bindings_row_is_style(b, GENERATED_STYLE_ID_OVERFLOW_X)) {
                const struct u32_option list_parent = layout_parent_is_list(p, &n);
                const bool invalid_list =
                    (select & links.property_mask & LISTS) != 0
                        ? (list_parent.some && cells_pads_rows(p, list_parent.value))
                        : (name_is(name, TEXT("List")) || (controls_on && list_parent.some));
                bool unpadded = true;
                if (clips.some && clips.value.horizontal_ports) {
                    if (!horizontal_ports_known) {
                        horizontal_ports = clips.value.horizontal_ports(p, children);
                        horizontal_ports_known = true;
                    }
                    unpadded = !horizontal_ports.at[i];
                }
                if (invalid_list || unpadded) {
                    mark_at(&a, site, site_context, location, TEXT("style-binding.computed"), false);
                    refused_layout += 1;
                }
            }
            // The plain text of a node is selectable only where its native reader links it.
            const bool plain_candidate = (select & PLAIN_TEXT_NONE) != 0 && rule.some;
            const struct bool_option opt_out =
                plain_candidate ? style_opt_outs_for_node(&opt_outs, n, b) : (struct bool_option){};
            if (plain_candidate && opt_out.some && !opt_out.value) {
                const bool native_groups = links.native && links.native->selection_groups;
                const bool native_paragraphs = links.native && links.native->selectable_paragraphs;
                // A group of selectable nodes, read by the group's reader.
                const bool grouped =
                    (uikit
                     || (host == ADMISSION_HOST_ANDROID_CANVAS && n.node_type == GENERATED_NODE_TYPE_VIEW))
                    && native_groups
                    && style_selection_selectable_group(p, node_id, b, children_leaf, &children)
                    && (n.node_type != GENERATED_NODE_TYPE_TEXT
                        || runs_native_paragraph(&opt_outs.mounts, node_id, host, &glyph_sites));
                // A selectable paragraph, read by the reader of its text.
                const bool paragraph =
                    !grouped && (apple || host == ADMISSION_HOST_ANDROID_CANVAS) && native_paragraphs
                    && style_selection_selection_binding(p, b)
                    && style_selection_selectable_text(p, node_id, host)
                    && (children_fixed(&children, i, 0)
                        || (host == ADMISSION_HOST_ANDROID_CANVAS && style_selection_reads_runs(p, node_id))
                        || (host == ADMISSION_HOST_APP_KIT
                            && !split_contains(&split, &opt_outs.mounts, node_id)))
                    && runs_native_paragraph(&opt_outs.mounts, node_id, host, &glyph_sites);
                if (!grouped && !paragraph)
                    mark_at(&a, site, site_context, location, format("value.{}", bname), true);
            }
            if ((select & BOUND_STYLE) != 0 && checked->computed && b.kind == BINDING_KIND_STYLE) {
                const bool grid = style_selection_grid_binding(b);
                const bool display = bindings_row_is_style(b, GENERATED_STYLE_ID_DISPLAY);
                const bool filter =
                    (select & GUARD_CALLS) != 0 && bindings_row_is_style(b, GENERATED_STYLE_ID_FILTER);
                // The block reader checks its own narrower set of root guards and theme names.
                if ((display || filter) && !checked->block_choice.some
                    && ((checked->themed_display && in_region_node(&in_region, n))
                        || !(display_scope
                             && guard_checked_value(&guard_checked, display_scope, &scope, &n, b, filter)))) {
                    mark_at(&a, site, site_context, location, TEXT("style-binding.computed"), false);
                    refused_layout += 1;
                }
                const struct size_option writer = selected_single_writer(rule_style(rule));
                if (writer.some && writers[writer.value] > 1) {
                    mark_at(&a, site, site_context, location, TEXT("style-binding.duplicate-computed"),
                            false);
                    duplicate_layout = true;
                }
                if (grid) {
                    // A wire binding may be shared by nodes in different arms.
                    struct grid_slot_walk walk = {p,    n.arm,        grid_guard, &a,
                                                  site, site_context, location,   &refused_layout};
                    code_scan_walk(scan, inspection_code_at(&code, b.expr), grid_slot_step, &walk);
                }
            }
            if ((select & links.property_mask & HIDDEN_TEXT) != 0 && visibility_declaration(b)
                && !mounts_mounts_hidden_content(&opt_outs.mounts, children_leaf, &children, node_id))
                mark_at(&a, site, site_context, location, format("value.{}", VISIBILITY_KEY), true);
        }
    }
    for (size_t ty = 0; ty < 256; ty++)
        if (node_counts[ty] != 0)
            vm_admission_count(&a, style_selection_ordinal(TEXT("node"), NODES, (uint16_t)ty),
                               node_counts[ty], true);
    record_key(&a, TEXT("nodes.arm"), arm_nodes);
    // PressClaim decides about the press on iOS and macOS. The web's page takes the click and plays
    // the cue itself. A portable engine presents no gesture.
#if !EXACT_CORE_PRODUCT
    if (host == ADMISSION_HOST_GTK || host == ADMISSION_HOST_ANDROID_CANVAS
        || host == ADMISSION_HOST_ANDROID_HYBRID)
        gesture_sites(p, CANCEL_PRESS, presentation_cancels_presses, site, site_context, &a);
    if (host == ADMISSION_HOST_UI_KIT)
        gesture_sites(p, SWIPE_HAPTIC, presentation_swipe_haptic, site, site_context, &a);
    else if (host == ADMISSION_HOST_APP_KIT || host == ADMISSION_HOST_GTK)
        gesture_sites(p, SWIPE_HAPTIC, presentation_swipe_cue, site, site_context, &a);
#endif
    if (!theme_contextual(links))
        record_key(&a, TEXT("nodes.surface"), surface_nodes);
    const struct choice_context choice_ctx = {&choices};
    const size_t zero_minima = style_selection_positioned_gaps(
        choices, p, links, boxes, children, layout_parent_of, (void *)p, record_gap_fn, &a);
    if (missing_stacking)
        record_key(&a, style_selection_paint_order_key(links), 1);
    style_selection_solver_gaps(choice_mask_fn, (void *)&choice_ctx, p, styles, boxes, layout_parent_of,
                                (void *)p, record_gap_fn, &a);
    if (paragraphs)
        paragraphs(p, &a, site, site_context);
    // The loop above has checked an image among the runs of a paragraph.
    const struct tree_parent_context tree_ctx = {p, host};
    eligibility_tree_gaps(boxes, tree_parent_of, (void *)&tree_ctx, record_gap_fn, &a);
    support_admission(p, &links, host, select, &a, duplicate_layout, lookup, lookup_context);
    if (block_guard && has_block) {
        struct block_report_context block = {&pages, site, site_context, &refused_layout};
        block_guard(p, block_choice_fn, &block, links.style_column, block_report_fn, &block);
    }
    // Count unproved bindings and panels even when host controls supply the style rows.
    vm_admission_count_str(&a, TEXT("style-binding.computed"), refused_layout, false);
    // Mount selects windows from SELECT even when a controls host masks them.
    if (p->component_slots.count != 0) {
        struct u32_set filled = {};
        const struct u32_option_list windows = lists_window_arms(p, &links, &filled);
        for (size_t i = 0; i < p->component_slots.count; i++) {
            const struct component_slots_row *slot = &p->component_slots.at[i];
            if (slot->arm.some && slot->arm.value < windows.count && windows.at[slot->arm.value].some
                && u32_set_member(&filled, slot->def)) {
                site(site_context, site_node(windows.at[slot->arm.value].value), TEXT("list.window-slot"));
                vm_admission_count_str(&a, TEXT("list.window-slot"), 1, false);
            }
        }
    }
    // Only unproved children count as missing. The generator also needs the proved uses.
    record_key(&a, POSITIONED_VIEWPORT_GEOMETRY, zero_minima);
    if (offsets)
        offsets->record(offset_bases, &a);
    const struct column_link *columns = core_plan_links_selected_columns(&links);
    if (columns)
        columns->admit(p, &a);
    const enum admission_host sheet_host = uikit ? ADMISSION_HOST_UI_KIT : host;
#if EXACT_NATIVE
    if (links.native && native_required != 0)
        native_tables_admit(*links.native, p, sheet_host, &a);
#endif
#if !(EXACT_NATIVE && EXACT_CORE_PRODUCT)
    if (words)
        native_tables_check_dialog_bindings(p, sheet_host, &a, site, site_context);
#endif
    if (((select & STATEFUL) == 0 || links.product.some)
        && selection_needs_session(p, a.used, links.opcodes)) {
        if ((select & STATEFUL) == 0) {
            vm_admission_count_str(&a, TEXT("evaluator.unlinked"), 1, false);
        } else if (links.body.admits && a.missing.count == 0) {
            const struct u32_u32_size_triple_list pairs = key_table_size_iter_pairs(&code_counts);
            for (size_t k = 0; k < pairs.count; k++) {
                const struct plan_code code_at_pair = {pairs.at[k].first, pairs.at[k].second};
                if (pairs.at[k].second != 0 && !links.body.admits(inspection_code_at(&code, code_at_pair)))
                    vm_admission_count_str(&a, TEXT("evaluator.body-unlinked"), pairs.at[k].third, false);
            }
        }
    }
    *out = delivered_admitted(p, &links, a);
    return true;
}
