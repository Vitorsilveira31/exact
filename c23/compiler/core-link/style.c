// engine/core-link/src/style.rs
#include "core-link.h"
#include "../style/style/grid-css.h"

static struct accent_use_option style_accent_use(uint8_t id, bool macos);
static bool style_recoloured(const struct plan *plan, uint8_t id);
struct u32_x2_option style_literal_role(const struct plan *plan, struct slice name);
static struct u32_x2_option style_apple_pair(uint8_t role_id);

// style.rs:53-66
struct computed_declaration_option style_safe_area(const struct plan_value *value,
                                                   enum metrics_column column) {
    float auto_ = vocab_safe_area_padding(column);
    struct slice_option text = plan_value_as_str(value);
    if (!text.some)
        return (struct computed_declaration_option){};
    struct safe_area_policy_option policy = safe_area_policy_from_plan(text.value, auto_);
    if (!policy.some)
        return (struct computed_declaration_option){};
    struct value_style_value set = {};
    switch (policy.value.kind) {
    case SAFE_AREA_POLICY_IGNORE:
        set = (struct value_style_value){VALUE_STYLE_VALUE_KEYWORD,
                                         .keyword = ignore_bits(policy.value.ignore)};
        break;
    case SAFE_AREA_POLICY_PADDING:
        set =
            (struct value_style_value){VALUE_STYLE_VALUE_SAFE_PADDING, .safe_padding = policy.value.padding};
        break;
    case SAFE_AREA_POLICY_ADDITIONAL:
        set = (struct value_style_value){
            VALUE_STYLE_VALUE_SAFE_ADJUSTMENT,
            .safe_adjustment = {ignore_bits(policy.value.additional.ignore), policy.value.additional.values}};
        break;
    case SAFE_AREA_POLICY_CONTROLLER:
        set =
            (struct value_style_value){VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT,
                                       .controller_adjustment = {ignore_bits(policy.value.controller.ignore),
                                                                 policy.value.controller.values}};
        break;
    }
    return (struct computed_declaration_option){true, {COMPUTED_DECLARATION_SET, .set = set}};
}

// The row setter of `parse_with_roles_and_themes`, run as the theme recorder's closure.
struct style_parse_set {
    const struct plan *plan;
    struct bindings_row binding;
    const struct plan_value *value;
    struct style_roles allow_roles;
};

static struct computed_declaration_option style_parse_set_run(void *context) {
    struct style_parse_set *set = context;
    return style_set(set->plan, set->binding, set->value, set->allow_roles);
}

// style.rs:139-164
struct computed_declaration_slice_list_pair_option style_parse_with_roles_and_themes(
    const struct plan *plan, struct bindings_row binding, const struct plan_value *value,
    struct style_roles allow_roles) {
    // The setter reads a metric's name in the process's column, whoever wrote the row.
    struct slice_option text = plan_value_as_str(value);
    if (text.some && metrics_sheet(text.value).some)
        return (struct computed_declaration_slice_list_pair_option){};
    struct computed_declaration_option ink = dials_ink(plan, binding, value, allow_roles);
    if (ink.some)
        return (struct computed_declaration_slice_list_pair_option){true, {ink.value, {}}};
    // Reject any fallback to the process scale. The column reader substitutes
    // lengths before the setter runs.
    struct style_parse_set set = {plan, binding, value, allow_roles};
    struct computed_declaration_option_slice_list_pair recorded =
        theme_recorded_computed_declaration_option(style_parse_set_run, &set);
    EACH (name, recorded.second)
        if (scale_is_base(*name))
            return (struct computed_declaration_slice_list_pair_option){};
    if (!recorded.first.some)
        return (struct computed_declaration_slice_list_pair_option){};
    struct computed_declaration_option varied =
        modes_vary(plan, binding, value, allow_roles, recorded.first.value, recorded.second);
    if (!varied.some)
        return (struct computed_declaration_slice_list_pair_option){};
    return (struct computed_declaration_slice_list_pair_option){true, {varied.value, recorded.second}};
}

// style.rs:166-173
struct computed_declaration_option style_parse_with_roles(const struct plan *plan,
                                                          struct bindings_row binding,
                                                          const struct plan_value *value,
                                                          struct style_roles allow_roles) {
    struct computed_declaration_slice_list_pair_option parsed =
        style_parse_with_roles_and_themes(plan, binding, value, allow_roles);
    if (!parsed.some)
        return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, parsed.value.first};
}

// The design's text for the names of a column's base lengths, as `base` of style.rs gives them.
struct style_in_column_base_scope {
    const struct plan *plan;
    enum metrics_column column;
};

static struct slice_option style_in_column_base(void *context, struct slice word) {
    const struct style_in_column_base_scope *scope = context;
    struct scale_value_option value = scale_of(word, scope->column);
    if (!value.some)
        return (struct slice_option){};
    // A name the design defines is the design's in every column.
    EACH (row, scope->plan->theme)
        if (slice_equal(plan_str(scope->plan, row->name), word))
            return (struct slice_option){};
    return (struct slice_option){true, scale_css(value.value)};
}

// style.rs:175-246
// `value` as `column` has it, where a column decides it: a metric the compiler names on a row it
// implied, or the base lengths a row that takes a length names, whole or inside a math function.
// `None` where no column decides the value or `column` gives it none.
struct plan_value_option style_in_column(const struct plan *plan, struct bindings_row b,
                                         const struct plan_value *value, enum metrics_column column) {
    struct generated_style_id_option id = generated_style_id_from_bit(b.id);
    if (!id.some)
        return (struct plan_value_option){};
    struct slice_option text = plan_value_as_str(value);
    if (!text.some)
        return (struct plan_value_option){};
    struct sheet_metric_option metric = metrics_sheet(text.value);
    if (metric.some) {
        if (b.written)
            return (struct plan_value_option){};
        struct sheet_metric sheet = metric.value;
        struct slice name = sheet.row->name;
        struct metric_value val;
        if (column == METRICS_COLUMN_IOS && slice_in(name, "grouped-row-inset", "grouped-row-padding-end"))
            val = (struct metric_value){.kind = METRIC_VALUE_NUMBER,
                                        .number = (double)UIKIT_GROUPED_ROW_INSET + sheet.inset};
        else
            val = sheet_metric_value(&sheet, column);
        if (column == METRICS_COLUMN_MAC && id.value == GENERATED_STYLE_ID_BACKGROUND_COLOR) {
            // The named Mac surface is a tint over the window or sheet. Its
            // opaque fallback is for hosts that cannot resolve the name.
            struct slice role, fallback;
            bool surface = true;
            if (slice_is(name, "grouped-card-fill")) {
                role = TEXT("-exact-secondary-grouped-background");
                fallback = TEXT("light-dark(#00000008, #ffffff08)");
            } else if (slice_in(name, "grouped-ground", "grouped-page-ground")) {
                role = TEXT("-exact-grouped-background");
                fallback = TEXT("transparent");
            } else {
                surface = false;
            }
            if (surface) {
                bool themed = false;
                EACH (r, plan->theme)
                    themed |= slice_equal_ignore_case(plan_str(plan, r->role), role);
                return (struct plan_value_option){true, plan_value_str(themed ? role : fallback)};
            }
        }
        if (val.kind == METRIC_VALUE_TEXT && slice_is(val.text, "unset"))
            return (struct plan_value_option){true, {PLAN_VALUE_OPTION, .option = nullptr}};
        struct style_value_option written = metrics_as_written(id.value, val);
        if (!written.some)
            return (struct plan_value_option){};
        switch (written.value.kind) {
        case STYLE_VALUE_NUMBER:
            return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = written.value.number}};
        case STYLE_VALUE_TEXT:
            return (struct plan_value_option){true, plan_value_str(written.value.text)};
        case STYLE_VALUE_AUTO:
            return (struct plan_value_option){true, plan_value_str(TEXT("auto"))};
        case STYLE_VALUE_PERCENT:
            return (struct plan_value_option){true, plan_value_str(format("{}%", written.value.percent))};
        default:
            return (struct plan_value_option){};
        }
    }
    if (!theme_admits(THEME_KIND_LENGTH, id.value))
        return (struct plan_value_option){};
    struct slice trimmed = slice_trim(text.value);
    struct style_in_column_base_scope scope = {plan, column};
    struct slice_option out = style_in_column_base(&scope, trimmed);
    if (!out.some) {
        struct u8_slice_pair_option fixed = theme_fixed_scalar(plan, trimmed);
        if (fixed.some && fixed.value.first == 1)
            out = style_in_column_base(&scope, fixed.value.second);
    }
    if (!out.some)
        out = theme_math_with(trimmed, style_in_column_base, &scope);
    if (!out.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_str(out.value)};
}

// style.rs:259-264
struct style_roles style_roles_read(struct metrics_column_option column) {
    if (core_plan_supports_colour_roles(column))
        return (struct style_roles){.kind = STYLE_ROLES_SCENE};
    return style_roles_pairs(column.some && column.value == METRICS_COLUMN_MAC);
}

// style.rs:266-269
struct style_roles style_roles_pairs(bool macos) {
    return (struct style_roles){.kind = STYLE_ROLES_ACCENT, .accent = {macos || EXACT_HOST_APPKIT}};
}

// style.rs:272-274
bool style_roles_keeps_name(struct style_roles self, const struct plan *plan, struct slice name) {
    struct u8_option id = roles_role(name);
    return self.kind != STYLE_ROLES_SCENE && id.some && style_roles_keeps(self, plan, id.value);
}

// style.rs:276-288
bool style_roles_keeps(struct style_roles self, const struct plan *plan, uint8_t id) {
    if (self.kind == STYLE_ROLES_SCENE)
        return true;
    if (!style_accent_use(id, self.accent.macos).some || style_recoloured(plan, id))
        return false;
    EACH (b, plan->bindings)
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_ACCENT_COLOR))
            return true;
    return false;
}

static uint8_t style_round_to_u8(float x) {
    float r = roundf(x);
    // NaN and negatives saturate to 0, and large values to 255, as Rust's `as u8` does.
    if (!(r > 0))
        return 0;
    if (r >= 255)
        return 255;
    return (uint8_t)r;
}

// style.rs:292-305
// How a role follows `accent-color` on Apple's platforms; `None` for a role that does not.
static struct accent_use_option style_accent_use(uint8_t id, bool macos) {
    const struct color_role *role = roles_role_of(id);
    if (!role || !roles_takes_accent(id, macos))
        return (struct accent_use_option){};
    if (slice_is(role->name, "AccentColor"))
        return (struct accent_use_option){true, {.kind = ACCENT_USE_ACCENT}};
    if (slice_is(role->name, "AccentColorText"))
        return (struct accent_use_option){true, {.kind = ACCENT_USE_INK}};
    struct slice tint = macos ? role->macos : role->ios;
    float share = 1.0f;
    struct slice number;
    if (slice_strip_prefix(tint, TEXT("@tint/"), &number) && !slice_f32(number, &share))
        return (struct accent_use_option){};
    return (struct accent_use_option){true, {ACCENT_USE_SHARE, .share = style_round_to_u8(share * 255.0f)}};
}

// style.rs:308-312
// Whether the design gives a role that follows the accent a colour of its own.
static bool style_recoloured(const struct plan *plan, uint8_t id) {
    const struct color_role *role = roles_role_of(id);
    return role && !slice_is(role->name, "AccentColor") && style_fixed_role_pair(plan, role->name).some;
}

// style.rs:315-320
struct u32_x2_accent_use_pair_option style_accent_pair(const struct plan *plan, uint8_t role) {
    if (role == 0)
        return (struct u32_x2_accent_use_pair_option){};
    uint8_t id = role - 1;
    // No role follows the tint in two ways.
    struct accent_use_option how = style_accent_use(id, false);
    if (!how.some)
        how = style_accent_use(id, true);
    if (!how.some)
        return (struct u32_x2_accent_use_pair_option){};
    struct u32_x2_option pair = style_resolve_role_pair(plan, id);
    if (!pair.some)
        return (struct u32_x2_accent_use_pair_option){};
    return (struct u32_x2_accent_use_pair_option){true, {pair.value, how.value}};
}

// style.rs:325-328
struct u32_x2_option style_resolve_role_pair(const struct plan *plan, uint8_t role_id) {
    const struct color_role *info = roles_role_of(role_id);
    if (!info)
        return (struct u32_x2_option){};
    struct u32_x2_option pair = style_fixed_role_pair(plan, info->name);
    return pair.some ? pair : style_apple_pair(role_id);
}

// style.rs:335-340
struct u32_x2_option style_fixed_role_pair(const struct plan *plan, struct slice role) {
    EACH (r, plan->theme)
        if (r->slices.len == 0 && slice_equal_ignore_case(plan_str(plan, r->role), role))
            return style_literal_role(plan, plan_str(plan, r->name));
    return (struct u32_x2_option){};
}

// style.rs:342-356
struct u32_x2_option style_literal_role(const struct plan *plan, struct slice name) {
    struct slice_option lit = style_theme_colour_value(plan, name);
    if (!lit.some)
        return (struct u32_x2_option){};
    struct style_props patch = {};
    struct bindings_row b = {
        .kind = BINDING_KIND_STYLE, .id = GENERATED_STYLE_ID_TEXT_COLOR, .expr = {0, 0}, .written = true};
    struct plan_value value = plan_value_str(lit.value);
    enum generated_style_id written;
    if (!style_set_binding_style(&patch, b, &value, plan, &written))
        return (struct u32_x2_option){};
    struct color_value colour = style_props_deref(&patch)->text_color;
    if (colour.kind == COLOR_VALUE_ROLE)
        return style_resolve_role_pair(plan, colour.role);
    return style_literal_pair(colour);
}

// style.rs:367-369
static struct u32_x2 style_same_pair(uint32_t c) {
    return (struct u32_x2){{c, c}};
}

static struct u32_x2 style_identity_pair(struct u32_x2 pair) {
    return pair;
}

struct u32_x2_option style_literal_pair(struct color_value colour) {
    return style_fixed_or_pair_u32_x2(colour, style_same_pair, style_identity_pair);
}

// style.rs:371-373
static bool style_accepts_own_colour(void *context, struct slice css) {
    (void)context;
    return style_own_colour(css);
}

struct slice_option style_theme_colour_value(const struct plan *plan, struct slice name) {
    return theme_colour_with(plan, name, style_accepts_own_colour, nullptr);
}

// style.rs:376-387
// Whether a token's text is a colour of its own, which no tint around it decides.
bool style_own_colour(struct slice css) {
    // Dials are colours of their own.
    if (dial_follows(css))
        return true;
    if (color_parse(css).some)
        return true;
    struct color_value_option light_dark = color_value_parse_light_dark(css);
    if (light_dark.some
        && (light_dark.value.kind == COLOR_VALUE_LIGHT_DARK || light_dark.value.kind == COLOR_VALUE_WIDE))
        return true;
    struct u8_option role = roles_role(css);
    return role.some && !roles_tint(role.value);
}

// style.rs:389-396
struct shadow_colour_option style_fixed_or_pair_shadow_colour(struct color_value colour,
                                                              struct shadow_colour (*fixed)(uint32_t),
                                                              struct shadow_colour (*pair)(struct u32_x2)) {
    switch (colour.kind) {
    case COLOR_VALUE_FIXED:
        return (struct shadow_colour_option){true, fixed(colour.fixed.value)};
    case COLOR_VALUE_LIGHT_DARK:
        return (struct shadow_colour_option){
            true, pair((struct u32_x2){{colour.light_dark.light.value, colour.light_dark.dark.value}})};
    case COLOR_VALUE_WIDE:
        return style_fixed_or_pair_shadow_colour(color_value_fallback(colour), fixed, pair);
    default:
        return (struct shadow_colour_option){};
    }
}

// style.rs:389-396
struct u32_x2_option style_fixed_or_pair_u32_x2(struct color_value colour, struct u32_x2 (*fixed)(uint32_t),
                                                struct u32_x2 (*pair)(struct u32_x2)) {
    switch (colour.kind) {
    case COLOR_VALUE_FIXED:
        return (struct u32_x2_option){true, fixed(colour.fixed.value)};
    case COLOR_VALUE_LIGHT_DARK:
        return (struct u32_x2_option){
            true, pair((struct u32_x2){{colour.light_dark.light.value, colour.light_dark.dark.value}})};
    case COLOR_VALUE_WIDE:
        return style_fixed_or_pair_u32_x2(color_value_fallback(colour), fixed, pair);
    default:
        return (struct u32_x2_option){};
    }
}

// style.rs:389-396
struct value_style_value_option style_fixed_or_pair_value_style_value(
    struct color_value colour, struct value_style_value (*fixed)(uint32_t),
    struct value_style_value (*pair)(struct u32_x2)) {
    switch (colour.kind) {
    case COLOR_VALUE_FIXED:
        return (struct value_style_value_option){true, fixed(colour.fixed.value)};
    case COLOR_VALUE_LIGHT_DARK:
        return (struct value_style_value_option){
            true, pair((struct u32_x2){{colour.light_dark.light.value, colour.light_dark.dark.value}})};
    case COLOR_VALUE_WIDE:
        return style_fixed_or_pair_value_style_value(color_value_fallback(colour), fixed, pair);
    default:
        return (struct value_style_value_option){};
    }
}

// style.rs:398-400
static struct u32_x2_option style_apple_pair(uint8_t role_id) {
    return style_literal_pair(roles_role_pair(role_id, ROLES_COLUMN_APPLE));
}

// style.rs:402-417
struct u32_x3_option style_palette_role(const struct plan *plan, uint8_t role) {
    const struct color_role *info = roles_role_of(role);
    if (!info)
        return (struct u32_x3_option){};
    const struct theme_row *row = nullptr;
    EACH (r, plan->theme) {
        if (!slice_equal_ignore_case(plan_str(plan, r->role), info->name))
            continue;
        if (row)
            return (struct u32_x3_option){};
        row = r;
    }
    if (row) {
        if (row->slices.len != 0)
            return (struct u32_x3_option){};
        struct u32_x2_option pair = style_literal_role(plan, plan_str(plan, row->name));
        if (!pair.some)
            return (struct u32_x3_option){};
        return (struct u32_x3_option){true, {{pair.value.at[0], pair.value.at[1], 0}}};
    }
    struct u32_x2_option pair = style_apple_pair(role);
    if (!pair.some)
        return (struct u32_x3_option){};
    return (struct u32_x3_option){true, {{pair.value.at[0], pair.value.at[1], (uint32_t)role + 1}}};
}

// style.rs:421-433
// Pack a CSS `grid-column` / `grid-row` placement (`GridPlacement`) into two `u32` words (`0 =
// Auto`, `(1<<30) | (line as u16)`, `(2<<30) | span`), refusing named lines (`LLP 1258.003` D3).
static bool style_pack_grid_line(const struct grid_line *line, uint32_t *out) {
    switch (line->kind) {
    case GRID_LINE_AUTO:
        *out = 0;
        return true;
    case GRID_LINE_LINE:
        if (line->line == 0)
            return false;
        *out = (1u << 30) | (uint16_t)line->line;
        return true;
    case GRID_LINE_SPAN:
        if (line->span == 0)
            return false;
        *out = (2u << 30) | line->span;
        return true;
    default:
        return false;
    }
}

struct u32_x2_option style_pack_grid_placement(struct slice text) {
    struct grid_placement_option parsed = grid_placement_parse(text);
    if (!parsed.some)
        return (struct u32_x2_option){};
#if EXACT_WASM
    struct grid_line first, last;
    if (!parsed.value.valid || !grid_placement_lines(parsed.value.css, &first, &last))
        return (struct u32_x2_option){};
#else
    struct grid_line first = parsed.value.start, last = parsed.value.end;
#endif
    uint32_t start, end;
    if (!style_pack_grid_line(&first, &start) || !style_pack_grid_line(&last, &end))
        return (struct u32_x2_option){};
    return (struct u32_x2_option){true, {{start, end}}};
}
