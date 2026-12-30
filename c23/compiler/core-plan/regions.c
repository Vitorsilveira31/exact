// engine/core-plan/src/regions.rs
#include "shared.h"

static bool regions_classify_binding(
    bool lists, uint32_t rows, const struct plan *p, struct bindings_row b,
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct properties_field_option *out, struct slice *error);
static bool regions_classify_read(
    bool lists, uint32_t rows, const struct plan *p, struct bindings_row b,
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct properties_field_option *out, struct slice *error);
static bool regions_option_group(const struct plan *p, const struct nodes_row *n);
static bool core_plan_links_selects_list_shape(const struct core_plan_links *self, const struct plan *p);

// The rows of this program (the first lines of the Rust). Callbacks that the headers take without
// rows use this value.
enum : uint32_t { REGIONS_ROWS = 1284933120 };

// The implied margins of the regional description tags.
const struct description_margins DESCRIPTION_MARGINS = {
    .accepts = tags_conditional_scope,
    .mount = tags_mount,
};

// regions.rs:73-90
bool regions_in_forest(const struct plan *p, struct schedule_interval_u32_option span,
                       struct nodes_row node) {
    if (!span.some)
        return node.arm.some;
    for (;;) {
        if (node.arm.some || core_schedule_interval_u32_contains(span.value, node.parent, node.order))
            return true;
        if (!node.parent.some)
            return false;
        node = plan_node(p, node.parent.value);
    }
}

// regions.rs:93-98
struct properties_field regions_computed_field(uint16_t ordinal, struct properties_field field) {
    if (field.kind == PROPERTIES_FIELD_STYLE) {
        struct properties_field_option border =
            properties_field_border(ordinal, field.style.id, field.style.value);
        if (border.some)
            return border.value;
    }
    return field;
}

// regions.rs:100-104
bool regions_unread(uint32_t rows, struct bindings_row b) {
    return (rows & LINKS_UNREAD_ROWS) != 0 && b.kind == BINDING_KIND_STYLE
           && support_unread_style(rows, b.id);
}

// The unread test of the program's rows, for the callbacks that take no rows.
static bool regions_shape_unread(struct bindings_row b) {
    return regions_unread(REGIONS_ROWS, b);
}

// The value of a guarded binding, read as the region's style value (the closure of `classify_read`).
struct regions_guard {
    const struct plan *p;
    struct bindings_row b;
    struct style_prop_id property;
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles;
};

static bool regions_region_value(void *context, struct plan_value v) {
    struct regions_guard *g = context;
    return baked_region_value(g->p, g->b, g->property, &v, g->styles);
}

static bool regions_accept_value(void *context, struct plan_value v) {
    (void)context;
    (void)v;
    return true;
}

// Whether the style of a binding has a bound reader in its unit, the way the core reads it.
static bool regions_style_bound(const struct style_unit *unit, const struct plan *p, struct bindings_row b,
                                struct style_prop_id property, struct metrics_column_option column) {
    if (!unit)
        return false;
    if (property.value == STYLE_PROP_ID_LINE_HEIGHT.value)
        return style_unit_region_height(unit, p, b, column) != nullptr;
    return style_unit_prepare(unit, p, b, false, (struct computed_mounted_option){}, column) != nullptr;
}

// regions.rs:108-120
// An authored test leaves a style it cannot read at its initial value.
static bool regions_classify_binding(
    bool lists, uint32_t rows, const struct plan *p, struct bindings_row b,
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct properties_field_option *out, struct slice *error) {
    bool read = regions_classify_read(lists, rows, p, b, styles, columns, out, error);
#if !EXACT_CORE_PRODUCT
    if (b.kind == BINDING_KIND_STYLE && columns && columns->authored) {
        if (!read)
            *out = (struct properties_field_option){};
        return true;
    }
#endif
    return read;
}

// regions.rs:123-208
static bool regions_classify_read(
    bool lists, uint32_t rows, const struct plan *p, struct bindings_row b,
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct properties_field_option *out, struct slice *error) {
    if ((rows & HIDDEN_TEXT) != 0 && visibility_declaration(b)
        && !(columns && column_link_authored(columns))) {
        *out = (struct properties_field_option){};
        return true;
    }
    bool scalar = code_scan_scalar(plan_code_at(p, b.expr)).some;
    if (regions_unread(rows, b)) {
        if (!scalar) {
            *error = TEXT("regions.style-binding.computed");
            return false;
        }
        *out = (struct properties_field_option){};
        return true;
    }
    const struct style_unit *unit = styles.some ? styles.value.first : nullptr;
    struct metrics_column_option column = styles.some ? styles.value.third : (struct metrics_column_option){};
    struct support_lower_option rule = columns_rule_of(b, columns);
    if (rule.some && rule.value.kind == SUPPORT_LOWER_METADATA) {
        *out = (struct properties_field_option){};
        return true;
    }
    if (rule.some && rule.value.kind == SUPPORT_LOWER_CONTROL_TYPE) {
        *out = columns ? theme_dynamic_control_field(p, b) : (struct properties_field_option){};
        return true;
    }
    if (rule.some
        && (rule.value.kind == SUPPORT_LOWER_PLACEHOLDER_COLOUR || rule.value.kind == SUPPORT_LOWER_PAINT)) {
        if (scalar) {
            *out = (struct properties_field_option){};
            return true;
        }
        if (unit && style_unit_prepare(unit, p, b, true, (struct computed_mounted_option){}, column)) {
            *out = support_lower_field(rule.value, b.written);
            return true;
        }
        *error = TEXT("regions.style-binding.computed");
        return false;
    }
    if (rule.some) {
        struct properties_field_option found = support_lower_field(rule.value, b.written);
        if (!found.some) {
            if ((rows & LINKS_CONTROLS) == 0) {
                *error = TEXT("regions.arm-bindings");
                return false;
            }
            *out = (struct properties_field_option){};
            return true;
        }
        struct properties_field field = found.value;
        if (field.kind == PROPERTIES_FIELD_STYLE && !scalar) {
            struct regions_guard guard = {p, b, field.style.id, styles};
            bool closed = code_guarded_values(rows, p, b, regions_region_value, &guard);
            if (!closed
                && (code_guarded_values(rows, p, b, regions_accept_value, nullptr)
                    || !regions_style_bound(unit, p, b, field.style.id, column))) {
                *error = TEXT("regions.style-binding.computed");
                return false;
            }
            field = regions_computed_field(b.id, field);
        }
        *out = (struct properties_field_option){true, field};
        return true;
    }
    if ((slice_is(p->surface, "terminal") || IMAGE_NODES || (rows & IMAGES) != 0)
        && bindings_row_is_prop(b, GENERATED_PROP_ID_IMAGE_SOURCE)) {
        *out = (struct properties_field_option){
            true, {.kind = PROPERTIES_FIELD_STRING, .string = STRING_PROPERTY_IMAGE_SOURCE}};
        return true;
    }
    if ((rows & IMAGES) != 0) {
        struct generated_style_id_option id = bindings_row_style_id(b);
        if (id.some
            && (id.value == GENERATED_STYLE_ID_MODE || id.value == GENERATED_STYLE_ID_WIDOWS
                || id.value == GENERATED_STYLE_ID_ORPHANS)) {
            *out = (struct properties_field_option){};
            return true;
        }
    }
    if (lists && lists_owned_option(b)) {
        *out = (struct properties_field_option){};
        return true;
    }
    if (support_noted(b)) {
        *out = (struct properties_field_option){};
        return true;
    }
    if ((rows & LINKS_CONTROLS) != 0 && !visibility_declaration(b) && !style_selection_outline_binding(b)) {
        *out = (struct properties_field_option){};
        return true;
    }
    *error = TEXT("regions.arm-bindings");
    return false;
}

// regions.rs:215-221
struct u32_list regions_select_mounts(const struct plan *p) {
    struct u32_list parents = sites_mount_parents(p);
    struct u32_list selects = {};
    EACH (id, parents) {
        struct nodes_row node = plan_node(p, *id);
        struct layout_kind_option kind = sites_form_control(p, &node);
        if ((kind.some && kind.value == LAYOUT_KIND_SELECT) || regions_option_group(p, &node))
            PUSH(&selects, *id);
    }
    return selects;
}

// regions.rs:246-249
bool regions_option(const struct plan *p, const struct nodes_row *n) {
    struct slice_option tag = sites_literal_text(p, n, GENERATED_PROP_ID_SEMANTIC_TAG);
    return n->node_type == GENERATED_NODE_TYPE_TEXT && tag.some && slice_is(tag.value, "option");
}

// regions.rs:251-254
static bool regions_option_group(const struct plan *p, const struct nodes_row *n) {
    struct slice_option tag = sites_literal_text(p, n, GENERATED_PROP_ID_SEMANTIC_TAG);
    return n->node_type == GENERATED_NODE_TYPE_VIEW && tag.some && slice_is(tag.value, "optgroup");
}

static void regions_refuse(void (*site)(void *context, struct admission_site, struct slice), void *context,
                           struct vm_admission *admission, uint32_t id, struct slice key) {
    site(context, (struct admission_site){ADMISSION_SITE_NODE, .node = id}, key);
    vm_admission_count_str(admission, key, 1, false);
}

// What the check of each child of a select mount reads and reports to.
struct regions_child_check {
    const struct plan *p;
    const struct u32_set *selects;
    struct vm_admission *admission;
    void (*site)(void *context, struct admission_site, struct slice);
    void *context;
};

static void regions_check_child(void *context, uint32_t child, uint32_t parent, uint32_t third) {
    struct regions_child_check *c = context;
    (void)third;
    if (!u32_set_has(*c->selects, parent))
        return;
    struct nodes_row n = plan_node(c->p, child);
    if (!regions_option(c->p, &n) && !regions_option_group(c->p, &n))
        regions_refuse(c->site, c->context, c->admission, child, TEXT("select.child"));
}

// regions.rs:256-293
void regions_check_options(const struct plan *p, enum admission_host host, struct vm_admission *admission,
                           void (*site)(void *context, struct admission_site, struct slice), void *context) {
    struct u32_list parents = regions_select_mounts(p);
    struct u32_set selects = {};
    EACH (id, parents) {
        u32_set_add(&selects, *id);
    }
    if (selects.count == 0)
        return;
    enum admission_host presenter = admission_host_presenter(host);
    if (presenter != ADMISSION_HOST_PORTABLE && presenter != ADMISSION_HOST_UI_KIT
        && presenter != ADMISSION_HOST_APP_KIT && presenter != ADMISSION_HOST_ANDROID_CANVAS) {
        EACH (id, selects) {
            regions_refuse(site, context, admission, *id, TEXT("select.options"));
        }
        return;
    }
    // The outer interval can sit above the select. Check every attachment,
    // including inactive arms and fills shared between component calls.
    struct component_cache index = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &index);
    struct regions_child_check check = {p, &selects, admission, site, context};
    mounts_mounts_visit_child_sites(&mounts, regions_check_child, &check);
}

// regions.rs:295-299
struct component_scope_list regions_scopes(uint32_t rows, const struct plan *p) {
    if ((rows & COMPONENTS) != 0)
        return components_component_scopes(p);
    return (struct component_scope_list){};
}

// `cacheable_len`: a table of fewer than 128 rows is not cached.
static uint32_t regions_cacheable_len(const struct plan *p) {
    return p->bindings.count < 128 ? 0 : p->bindings.count;
}

// What the classification of the bindings of one template reads, and the results it has made.
struct regions_args {
    bool lists;
    uint32_t rows;
    const struct plan *p;
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles;
    const struct column_link *columns;
    struct binding_cache_properties_field_option_slice_result cache;
    bool uikit;
};

// One binding to classify, with the arguments of its template.
struct regions_binding {
    struct regions_args *args;
    const struct plan *p;
    struct bindings_row b;
};

static bool regions_make(void *context, struct properties_field_option *out, struct slice *error) {
    struct regions_binding *x = context;
    return regions_classify_binding(x->args->lists, x->args->rows, x->p, x->b, x->args->styles,
                                    x->args->columns, out, error);
}

static bool regions_field(struct regions_args *args, const struct plan *p, struct bindings_row b,
                          struct properties_field_option *out, struct slice *error) {
    struct regions_binding x = {args, p, b};
    return binding_cache_properties_field_option_slice_result_get_or_insert_with(
        &args->cache, b, regions_make, &x, out, error);
}

static bool regions_field_declared(void *context, const struct plan *p, struct bindings_row b,
                                   struct properties_field_option *out, struct slice *error) {
    return regions_field(context, p, b, out, error);
}

static bool regions_field_checked(void *context, struct bindings_row b, struct properties_field_option *out,
                                  struct slice *error) {
    struct regions_args *args = context;
    // UIKit checks every filter at its declaration, where a refusal can name the binding even when
    // several arms share it.
    if (args->uikit && bindings_row_is_style(b, GENERATED_STYLE_ID_FILTER)) {
        *out = (struct properties_field_option){};
        return true;
    }
    return regions_field(args, args->p, b, out, error);
}

static struct layout_kind_option regions_kind_declared(void *context, const struct plan *p,
                                                       const struct nodes_row *n) {
    struct regions_args *args = context;
    return sites_selected_layout_kind(args->lists, args->rows, p, n);
}

static struct layout_kind_option regions_kind_checked(void *context, const struct nodes_row *n) {
    struct regions_args *args = context;
    return sites_selected_layout_kind(args->lists, args->rows, args->p, n);
}

// regions.rs:303-321
bool regions_shape(bool lists, uint32_t rows, const struct plan *p,
                   struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
                   const struct column_link *columns, struct template_template *out, struct slice *error) {
    uint32_t cacheable = regions_cacheable_len(p);
    struct regions_args *args = BOX((struct regions_args){
        .lists = lists,
        .rows = rows,
        .p = p,
        .styles = styles,
        .columns = columns,
        .cache = binding_cache_properties_field_option_slice_result_new(cacheable < 64 ? cacheable : 64),
    });
    bool (*unread)(struct bindings_row) = (rows & LINKS_UNREAD_ROWS) != 0 ? regions_shape_unread : nullptr;
    return template_template_declared(p, regions_scopes(rows, p), unread, regions_kind_declared, args,
                                      regions_field_declared, args, out, error);
}

// regions.rs:328-335
void regions_reject(uint32_t id, struct vm_admission *admission,
                    void (*site)(void *context, struct admission_site, struct slice), void *context) {
    site(context, (struct admission_site){ADMISSION_SITE_NODE, .node = id}, TEXT("regions.container"));
    vm_admission_count_str(admission, TEXT("regions.container"), 1, true);
}

static bool regions_is_paragraph(void *context, uint32_t id) {
    const struct plan *p = context;
    return plan_node(p, id).node_type == GENERATED_NODE_TYPE_TEXT;
}

static bool regions_any_boundary(void *context, uint32_t id, uint32_t parent, bool first) {
    (void)context;
    (void)id;
    (void)parent;
    (void)first;
    return true;
}

// regions.rs:337-362
void regions_paragraphs(const struct plan *p, struct vm_admission *admission,
                        void (*site)(void *context, struct admission_site, struct slice), void *context) {
    // An arm root can attach at multiple calls or slot outlets, even
    // when the initial state selects a different arm.
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &cache);
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        if (!n->parent.some && n->arm.some && n->node_type != GENERATED_NODE_TYPE_TEXT) {
            struct u32_list ancestors =
                mounts_mounts_ancestors_until(REGIONS_ROWS, &mounts, (struct u32_option){}, n->arm,
                                              regions_is_paragraph, (void *)p, regions_any_boundary, nullptr);
            if (ancestors.count != 0)
                regions_reject(i, admission, site, context);
        }
    }
}

// regions.rs:364-396
bool regions_check(
    bool lists, uint32_t rows, const struct plan *p,
    const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
    const struct column_link *columns, struct slice *error) {
    // The refusal of a select below an outer region's root is left out: live options are on in every
    // product, so the Rust condition is false.
    bool uikit = styles && styles->first == ADMISSION_HOST_UI_KIT;
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option triple = {};
    if (styles)
        triple = (struct style_unit_ref_style_value_reader_metrics_column_option_triple_option){
            true, {&styles->second, styles->third, styles->fourth}};
    struct regions_args args = {
        .lists = lists,
        .rows = rows,
        .p = p,
        .styles = triple,
        .columns = columns,
        .cache = binding_cache_properties_field_option_slice_result_new(regions_cacheable_len(p)),
        .uikit = uikit,
    };
    return template_template_check(p, regions_scopes(rows, p), regions_kind_checked, &args,
                                   regions_field_checked, &args, error);
}

// The shape checks of the region links, as the function pointers the headers take: they have no
// rows, so each one stands for the rows it names.
bool regions_check_program(
    const struct plan *p,
    const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
    const struct column_link *columns, struct slice *error) {
    return regions_check(false, REGIONS_ROWS, p, styles, columns, error);
}

static bool regions_check_select(
    const struct plan *p,
    const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
    const struct column_link *columns, struct slice *error) {
    return regions_check(false, UINT32_MAX, p, styles, columns, error);
}

static bool regions_check_list_select(
    const struct plan *p,
    const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
    const struct column_link *columns, struct slice *error) {
    return regions_check(true, UINT32_MAX, p, styles, columns, error);
}

// The template of a region link that gives none: no list, with the program's rows.
static bool regions_shape_default(
    const struct plan *p, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct template_template *out, struct slice *error) {
    return regions_shape(false, REGIONS_ROWS, p, styles, columns, out, error);
}

// regions.rs:398-411
bool regions_lower(
    const struct plan *p, bool (*body)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
    struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns,
    bool (*template)(const struct plan *,
                     struct style_unit_ref_style_value_reader_metrics_column_option_triple_option,
                     const struct column_link *, struct template_template *out, struct slice *error),
    struct any *out, struct slice *error) {
    struct template_template tpl = {};
    bool shaped = template ? template(p, styles, columns, &tpl, error)
                           : regions_shape_default(p, styles, columns, &tpl, error);
    if (!shaped)
        return false;
    struct forest forest = {};
    if (!template_template_lower_forest(tpl, p, body, &forest, error))
        return false;
    // The program's rows include TIMERS.
    forest_scope_timed_arms(&forest, p);
    *out = (struct any){BOX(forest), ANY_FOREST};
    return true;
}

// regions.rs:414-419
bool region_links_hostless_lists(const struct region_links *self) {
#if EXACT_CORE_PRODUCT
    (void)self;
    return false;
#else
    return self->hostless_lists;
#endif
}

// regions.rs:422-425
struct region_links region_links_with_paragraphs(uint32_t rows, struct region_links self) {
    // The tree of links.c has the paragraph check for the program's rows, which the rows do not change.
    (void)rows;
    self.tree = links_tree();
    return self;
}

// regions.rs:428-434
struct region_links region_links_with_descriptions(struct region_links self) {
    self.descriptions = &DESCRIPTION_MARGINS;
    return self;
}

// regions.rs:437-440
struct region_links region_links_with_rows_beside(struct region_links self) {
    self.beside = (struct root_lists_option){true, ROOT_LISTS};
    return self;
}

// regions.rs:444-452
struct region_links region_links_with_rows(uint32_t rows, struct region_links self) {
    // The shape check below carries the program's rows, so `rows` is not read here.
    (void)rows;
    self.beside = (struct root_lists_option){};
    self.tree = &REGION_TREE_WITHOUT_PARAGRAPHS;
    self.shape = regions_check_program;
    self.lower = regions_lower;
    return self;
}

// regions.rs:456-462
struct style_unit_ref_style_value_reader_metrics_column_option_triple_option core_plan_links_region_styles(
    const struct core_plan_links *self) {
    if (!self->styles)
        return (struct style_unit_ref_style_value_reader_metrics_column_option_triple_option){};
    struct style_value_reader rows = baked_row_literals();
    if (!rows.call)
        return (struct style_unit_ref_style_value_reader_metrics_column_option_triple_option){};
    return (struct style_unit_ref_style_value_reader_metrics_column_option_triple_option){
        true, {self->styles, rows, self->style_column}};
}

// regions.rs:464-469
static bool core_plan_links_selects_list_shape(const struct core_plan_links *self, const struct plan *p) {
    if ((self->property_mask & LISTS) == 0)
        return false;
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        if (p->nodes.at[i].node_type == GENERATED_NODE_TYPE_LIST)
            return true;
    }
    return false;
}

// regions.rs:471-480
struct region_shape_check core_plan_links_region_shape(const struct core_plan_links *self,
                                                       const struct plan *p) {
    if (!self->regions.some)
        return (struct region_shape_check){};
    if (core_plan_links_selects_list_shape(self, p))
        return (struct region_shape_check){regions_check_list_select};
    if ((self->property_mask & IMAGES) != 0)
        return (struct region_shape_check){regions_check_select};
    return (struct region_shape_check){self->regions.value.shape};
}
