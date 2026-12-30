// engine/core-link/src/links.rs
#include "shared.h"

enum : uint32_t { CORE_LINK_LINKS_REGION_ROWS = 1284933120 };
static enum metrics_column METRIC_COLUMNS_1[] = {
    METRICS_COLUMN_WEB,     METRICS_COLUMN_IOS,      METRICS_COLUMN_MAC,
    METRICS_COLUMN_NEUTRAL, METRICS_COLUMN_MATERIAL, METRICS_COLUMN_TERMINAL,
};
const struct metrics_column_list METRIC_COLUMNS = {METRIC_COLUMNS_1, 6, 0};

// style.rs:49-51
static struct computed_declaration_option links_parse(const struct plan *p, struct bindings_row b,
                                                      const struct plan_value *v) {
    return style_parse_with_roles(p, b, v, style_roles_read((struct metrics_column_option){}));
}

// The members that the loader's and a product's units have in common.
#define STYLES_WITH(scope, painted)                                                                          \
    .borders = layout_seam_read_border, .block = style_selection_unsupported_blocks, .display_scope = scope, \
    .grid = {true, {grid_link_guard, grid_link_configure, grid_link_tracks}}, .offsets = &OFFSET_BASES,      \
    .math = math_attach, .font_math = math_resolve_font, .typography = fit_with_text_fit,                    \
    .insets = insets_enable, .named = &WITH_LENGTHS_TABLE, .metric = style_metric,                           \
    .baked = baked_prepare_with, .paint = painted, .parse = links_parse,                                     \
    .line_height = {true, {links_parse, style_unit_prepare_height}}, .bind = computed_bind_painted_style

// links.rs:4-21, with the paint of `links_loader_paint(BOUND_ROWS, true)`.
static const struct paint_unit DYNAMIC_PAINT = {
    .prepare = paint_prepare,
    .rotation = &ROTATION_PHOTO_CHECKS,
    .scale_origin = presentation_scale_origin,
    .filter = &SITES_FOREGROUND_CHECKS,
    .bind = paint_bind_open,
};
const struct style_unit DYNAMIC_STYLES = {STYLES_WITH(display_scope_inputs_in_scope, &DYNAMIC_PAINT)};

// The resource whose delivered list a region matches at its places.
static struct u32_option dynamic_delivers(const struct plan *p, uint32_t region) {
    EACH (fed, links_delivered(p))
        if (fed->first == region)
            return (struct u32_option){true, fed->second};
    return (struct u32_option){};
}

static bool dynamic_occurrences(struct any program, const struct plan *p, uint32_t region,
                                struct core_eval_scope *scope, struct template_kept *kept,
                                struct occurrences *out, struct trap *error) {
    return delivered_tabs(program, p, region, scope, kept, dynamic_delivers, out, error);
}

static struct u32_option dynamic_rows(struct any program) {
    return TAB_REGIONS.kept.value.rows(program);
}

static bool dynamic_asks(const struct plan *p, uint32_t resource) {
    EACH (fed, links_delivered(p))
        if (fed->second == resource)
            return true;
    return false;
}

static struct plan_value_option dynamic_reply(const struct plan *p, const struct fetches_row *row,
                                              uint32_t ty, struct u8_list body,
                                              const struct plan_value *held) {
    return listed(p, row, ty, body, held, dynamic_asks);
}

#if EXACT_FIELD_DECORATIONS && EXACT_CORE_PRODUCT
// columns.rs:67-96: the decoration of the columns, which paints nothing. A product's link takes it from `TAB_COLUMNS`.
static struct u32_x5_option dynamic_no_decoration(const struct plan *, struct slice, struct slice) {
    return (struct u32_x5_option){};
}
#endif

#if EXACT_CORE_DYNAMIC && EXACT_INLINE_ATOMS
// The readings of `OPENED`, which a static initializer cannot copy: each member calls the same function of it.
static struct atom_room_option dynamic_atoms_room(struct slice kinds, struct slice name) {
    return OPENED.room(kinds, name);
}

static struct atom_paint_option dynamic_atoms_paint(const struct plan *plan, struct slice styles,
                                                    struct slice name) {
    return OPENED.paint(plan, styles, name);
}

static struct u32_x2_option dynamic_atoms_colour(const struct plan *plan, struct slice text) {
    return OPENED.colour(plan, text);
}
#endif

// The members of `TAB_COLUMNS` (`COLUMNS_WITH`), with the atoms of the dynamic loader's link when it has them: the
// macro cannot be followed by another `.atoms`.
static const struct column_link DYNAMIC_COLUMNS = {
    .store = &COLUMNS_STORE,
#if FIELD_PAINT || INLINE_ATOMS || SUPPORT_VIDEO_POLICY || WAKE_ROWS || ORIENTATION_ROWS                     \
    || WRITING_SUGGESTIONS || (WHEEL_ROWS && EXACT_HOST_APPKIT)
    .kind = support_held_kind,
#else
    .kind = support_carried,
#endif
    .flags = columns_flags,
    .state = columns_state,
    .admit = columns_admit_tabbed,
    .publish = columns_publish,
#if EXACT_CORE_DYNAMIC && EXACT_INLINE_ATOMS
    .atoms = {dynamic_atoms_room, dynamic_atoms_paint, dynamic_atoms_colour},
#elif EXACT_INLINE_ATOMS
    .atoms = {atoms_none_room, atoms_none_paint, atoms_none_colour},
#endif
#if EXACT_FIELD_DECORATIONS
#if !EXACT_CORE_PRODUCT
    .decoration = decorations_opened,
#else
    .decoration = dynamic_no_decoration,
#endif
#endif
};

// links.rs:26-103
const struct core_plan_links LINKS_DYNAMIC = {
    .decoder = {.tables = {.components = true,
                           .paginated = true,
                           .functions = true,
                           .failures = true,
                           .refusals = true,
                           .lives = true,
                           .timeouts = true,
                           .field_defaults = true,
                           .timer_delays = true},
                .paged = true},
    .clipboard = code_admit_clipboard,
    .opcodes = core_eval_supports,
    .property_mask = PROPERTY_WORDS | LISTS | LINKS_WINDOWS | SCROLL_ACTIONS | DELIVERED | LINKS_UNREAD_ROWS
                     | LINKS_GUARD_CALLS | DISPLAY_CHOICES | NATIVE_BAR | TABS | PAINT_ORDER | VIEWPORT_MINIMA
                     | HIDDEN_TEXT | LINKS_TIMERS | IMAGES | DECODE_COMPONENTS | PAGINATED | COMPONENTS
                     | ROOT_FONT | LINKS_HOST_COMMANDS,
    .layout = drivers_driver_all_without_inline,
    .body = {.lower = steps_lower},
    .run = core_eval_run,
    .styles = &DYNAMIC_STYLES,
    .routes = {true,
               {.launch = core_route_routes_from_launch, .operations = &ROUTE_OPS, .router = links_router}},
    .regions = {true,
                {.shape = regions_check_program,
                 .interval = template_interval,
                 .lower = tabs_lower,
                 .tree = &REGION_TREE,
                 .render = tabs_render,
                 .descriptions = &DESCRIPTION_MARGINS,
                 .kept = {true,
                          {.fns = &TABS_FNS,
                           .rows = dynamic_rows,
                           .occurrences = dynamic_occurrences,
                           .occurrence = tabs_occurrence}},
                 .beside = {true, {&BESIDE_FNS}}}},
    .clips = {true, {.horizontal_ports = scroll_horizontal_ports, .axes = scroll_clip_axes}},
    .data = &DATA,
    .fetches = {true,
                {.request = core_fetch_request,
                 .page = core_fetch_page,
                 .reply = dynamic_reply,
                 .failure = &REFUSAL_FAILURES}},
    .theme = {true,
              {.batch = theme_batch_run,
               .colour = style_theme_colour_value,
               .open = session_theme_open,
               .themed = theme_themed}},
    .columns = &DYNAMIC_COLUMNS,
    .native = &NATIVE_TABLES_DYNAMIC,
};

// links.rs:135-141
struct style_unit links_product_styles(uint32_t rows, struct style_unit base) {
    base.paint = BOX(links_loader_paint(rows, false));
    base.display_scope = display_scope_style_in_scope;
    return base;
}

// links.rs:143-143, with the paint of `links_loader_paint(BOUND_ROWS, false)`.
static const struct paint_unit PRODUCT_PAINT = {
    .prepare = paint_prepare,
    .rotation = &ROTATION_PHOTO_CHECKS,
    .scale_origin = presentation_scale_origin,
    .filter = &SITES_FOREGROUND_CHECKS,
    .bind = paint_bind_closed,
};
const struct style_unit PRODUCT_STYLES = {STYLES_WITH(display_scope_style_in_scope, &PRODUCT_PAINT)};

// links.rs:146-156
struct core_plan_links links_ios_target(void) {
    struct core_plan_links base = links_dynamic_images(METRICS_COLUMN_IOS);
    struct style_unit styles = links_product_styles(IMAGE_ROWS, *base.styles);
    styles.paint = BOX(links_paired(links_loader_paint(IMAGE_ROWS, false)));
    base.styles = BOX(styles);
    return base;
}

// links.rs:181-183
struct u32_u32_pair_list links_delivered(const struct plan *p) {
    return delivered_regions(p);
}

// links.rs:190-194
struct paint_unit links_loader_paint(uint32_t rows, bool preview) {
    struct paint_unit paint = paint_loader_with(rows, preview);
    paint = paint_unit_rotation_checks(ROTATION_GUARDS, true, paint);
    return paint_unit_with_scale_origin(paint);
}

// links.rs:198-200
struct paint_unit links_paired(struct paint_unit paint) {
    return paint_unit_with_accent_roles(paint, style_accent_pair);
}

// links.rs:214-220
struct computed_declaration_option links_parse_in(size_t column, const struct plan *plan,
                                                  struct bindings_row binding,
                                                  const struct plan_value *value) {
    return style_parse_in_column(plan, binding, value, METRIC_COLUMNS.at[column]);
}

// links.rs:225-227
struct core_plan_links links_dynamic(enum metrics_column column) {
    return links_column_links(BOUND_ROWS, false, column);
}

// links.rs:231-233
struct core_plan_links links_dynamic_images(enum metrics_column column) {
    return links_column_links(IMAGE_ROWS, false, column);
}

// links.rs:236-241
struct core_plan_links links_android_accounts(struct core_plan_links links, const struct plan *plan) {
    if (plan_account_call(plan).some)
        links.data = BOX(source_links_with_public_account(&DATA));
    return links;
}

// The style parser takes no column, so each column of `METRIC_COLUMNS` has its own, reading
// `links_parse_in` with its index.
static struct computed_declaration_option parse_column_web(const struct plan *plan,
                                                           struct bindings_row binding,
                                                           const struct plan_value *value) {
    return links_parse_in(0, plan, binding, value);
}

static struct computed_declaration_option parse_column_ios(const struct plan *plan,
                                                           struct bindings_row binding,
                                                           const struct plan_value *value) {
    return links_parse_in(1, plan, binding, value);
}

static struct computed_declaration_option parse_column_mac(const struct plan *plan,
                                                           struct bindings_row binding,
                                                           const struct plan_value *value) {
    return links_parse_in(2, plan, binding, value);
}

static struct computed_declaration_option parse_column_neutral(const struct plan *plan,
                                                               struct bindings_row binding,
                                                               const struct plan_value *value) {
    return links_parse_in(3, plan, binding, value);
}

static struct computed_declaration_option parse_column_material(const struct plan *plan,
                                                                struct bindings_row binding,
                                                                const struct plan_value *value) {
    return links_parse_in(4, plan, binding, value);
}

static struct computed_declaration_option parse_column_terminal(const struct plan *plan,
                                                                struct bindings_row binding,
                                                                const struct plan_value *value) {
    return links_parse_in(5, plan, binding, value);
}

static struct computed_declaration_option (*const COLUMN_PARSE[6])(const struct plan *, struct bindings_row,
                                                                   const struct plan_value *) = {
    parse_column_web,     parse_column_ios,      parse_column_mac,
    parse_column_neutral, parse_column_material, parse_column_terminal,
};

// The position of `column` in `METRIC_COLUMNS`, which is the index of its style unit.
static size_t column_index(enum metrics_column column) {
    switch (column) {
    case METRICS_COLUMN_WEB:
        return 0;
    case METRICS_COLUMN_IOS:
        return 1;
    case METRICS_COLUMN_MAC:
        return 2;
    case METRICS_COLUMN_NEUTRAL:
        return 3;
    case METRICS_COLUMN_MATERIAL:
        return 4;
    case METRICS_COLUMN_TERMINAL:
        return 5;
    }
    UNREACHABLE("every metrics column has an index");
}

// links.rs:246-267: `unit` for a column with `PRODUCT` false.
static struct style_unit column_unit(enum metrics_column column, uint32_t rows) {
    size_t index = column_index(column);
    struct style_unit unit = DYNAMIC_STYLES;
    unit.parse = COLUMN_PARSE[index];
    unit.line_height = (struct line_heights_option){true, line_heights_with_theme(COLUMN_PARSE[index])};
    struct paint_unit paint = links_loader_paint(rows, true);
    if (!core_plan_supports_colour_roles((struct metrics_column_option){true, METRIC_COLUMNS.at[index]}))
        paint = links_paired(paint);
    unit.paint = BOX(paint);
    return unit;
}

// The product literal reader of each column, the closure of `unit` with `PRODUCT` set (links.rs:249).
static struct computed_declaration_option product_parse_web(const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value) {
    return style_product_literal(plan, binding, value, METRIC_COLUMNS.at[0], false);
}

static struct computed_declaration_option product_parse_ios(const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value) {
    return style_product_literal(plan, binding, value, METRIC_COLUMNS.at[1], false);
}

static struct computed_declaration_option product_parse_mac(const struct plan *plan,
                                                            struct bindings_row binding,
                                                            const struct plan_value *value) {
    return style_product_literal(plan, binding, value, METRIC_COLUMNS.at[2], false);
}

static struct computed_declaration_option product_parse_neutral(const struct plan *plan,
                                                                struct bindings_row binding,
                                                                const struct plan_value *value) {
    return style_product_literal(plan, binding, value, METRIC_COLUMNS.at[3], false);
}

static struct computed_declaration_option product_parse_material(const struct plan *plan,
                                                                 struct bindings_row binding,
                                                                 const struct plan_value *value) {
    return style_product_literal(plan, binding, value, METRIC_COLUMNS.at[4], false);
}

static struct computed_declaration_option product_parse_terminal(const struct plan *plan,
                                                                 struct bindings_row binding,
                                                                 const struct plan_value *value) {
    return style_product_literal(plan, binding, value, METRIC_COLUMNS.at[5], false);
}

static struct computed_declaration_option (*const PRODUCT_PARSE[6])(const struct plan *, struct bindings_row,
                                                                    const struct plan_value *) = {
    product_parse_web,     product_parse_ios,      product_parse_mac,
    product_parse_neutral, product_parse_material, product_parse_terminal,
};

// links.rs:248-251: `unit` for a column with `PRODUCT` true, which is PRODUCT_STYLES with its parser.
static struct style_unit product_column_unit(enum metrics_column column) {
    struct style_unit unit = links_product_styles(BOUND_ROWS, DYNAMIC_STYLES);
    unit.parse = PRODUCT_PARSE[column_index(column)];
    return unit;
}

// links.rs:243-282
struct core_plan_links links_column_links(uint32_t rows, bool product, enum metrics_column column) {
    struct core_plan_links links = LINKS_DYNAMIC;
    links.style_column = (struct metrics_column_option){true, column};
    links.styles = BOX(product ? product_column_unit(column) : column_unit(column, rows));
    return links;
}
