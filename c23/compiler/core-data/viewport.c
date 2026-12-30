// engine/core-data/src/viewport.rs
#include "core-data.h"

static struct plan_value viewport_number(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value viewport_bool(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

static const struct slice SCREEN_READER[] = {TEXT("unknown"), TEXT("off"), TEXT("unknown"), TEXT("on")};
static const struct slice PREFERS_CONTRAST[] = {TEXT("no-preference"), TEXT("more"), TEXT("less"),
                                                TEXT("custom")};

struct viewport_project_context {
    const struct plan *plan;
    const struct core_data_viewport_sample *sample;
    struct slice posture, display, any_pointer, any_hover;
    size_t prefs;
    bool fullscreen;
};

struct viewport_checked_context {
    const struct plan *plan;
    struct plan_value_option (*read)(void *context, struct slice, uint32_t);
    void *context;
};

struct viewport_split_context {
    const struct plan *plan;
    const struct core_data_viewport_sample *sample;
};

static struct plan_value_option viewport_build_record(size_t n, struct fields_range fields,
                                                      struct plan_value_option (*build)(void *context,
                                                                                        uint32_t),
                                                      void *context);
static struct plan_value_option viewport_checked_record(
    size_t n, const struct plan *plan, uint32_t ty,
    struct plan_value_option (*read)(void *context, struct slice, uint32_t), void *context);
static struct plan_value_option viewport_project_segment(const struct plan *plan, uint32_t ty,
                                                         struct segment_rect seg);
static struct plan_value_option viewport_project_visual(const struct plan *plan, uint32_t ty,
                                                        struct f32_x2 arg2);
static struct plan_value_option viewport_project_segments(const struct plan *plan, uint32_t list_ty,
                                                          const struct env_viewport_fold *fold);
static struct slice_slice_pair viewport_any_input(bool touch);
static struct plan_value_option viewport_project_field(void *context, uint32_t index);
static struct plan_value_option viewport_checked_field(void *context, uint32_t index);
static struct plan_value_option viewport_segment_field(void *context, struct slice name, uint32_t ty);
static struct plan_value_option viewport_visual_field(void *context, struct slice name, uint32_t ty);
static struct plan_value_option viewport_split_field(void *context, uint32_t id);

// viewport.rs:20-22
struct core_data_viewport_sample core_data_viewport_sample_default(void) {
    return core_data_viewport_sample_from_points((struct f32_x2){});
}

// viewport.rs:26-30
struct core_data_viewport_sample core_data_viewport_sample_with_host_body(
    struct core_data_viewport_sample self, bool ios, float points) {
    // The first accessibility category uses a 28 point preferred body font.
    self.ios_accessibility_text_size =
        ios ? (struct bool_option){true, points >= 28.0f} : (struct bool_option){};
    return self;
}

// viewport.rs:32-35
struct core_data_viewport_sample_option core_data_viewport_sample_resize(
    struct core_data_viewport_sample *self, struct core_data_viewport_sample next, float host) {
    next = core_data_viewport_sample_with_host_body(next, self->ios_accessibility_text_size.some, host);
    if (core_data_viewport_sample_equal(self, &next))
        return (struct core_data_viewport_sample_option){};
    return (struct core_data_viewport_sample_option){true, REPLACE(self, next)};
}

// viewport.rs:37-46
struct core_data_viewport_sample core_data_viewport_sample_from_points(struct f32_x2 points) {
    return (struct core_data_viewport_sample){.points = points, .fold = env_viewport_fold_continuous()};
}

// viewport.rs:48-57
struct core_data_viewport_sample core_data_viewport_sample_from_env(const struct env_layout_env *env) {
    return (struct core_data_viewport_sample){
        .points = env->viewport,
        .safe_area = env->safe_area,
        .keyboard_height = env->keyboard_height,
        .fold = env->fold,
    };
}

// viewport.rs:64-84
static struct plan_value_option viewport_build_record(size_t n, struct fields_range fields,
                                                      struct plan_value_option (*build)(void *context,
                                                                                        uint32_t),
                                                      void *context) {
    (void)n;
    struct plan_value_list out = {};
    for (uint32_t i = 0; i < fields.len; i++) {
        struct plan_value_option value = build(context, fields.start + i);
        if (!value.some)
            return (struct plan_value_option){};
        PUSH(&out, value.value);
    }
    return (struct plan_value_option){true, plan_value_record(out)};
}

// viewport.rs:86-91
struct plan_value_option viewport_collect_record(size_t n, struct fields_range fields,
                                                 struct plan_value_option (*build)(void *context, uint32_t),
                                                 void *context) {
    return viewport_build_record(n, fields, build, context);
}

// viewport.rs:94-100
struct plan_value_option viewport_project_record(size_t n, const struct plan *plan, uint32_t ty,
                                                 struct plan_value_option (*read)(void *context, struct slice,
                                                                                  uint32_t),
                                                 void *context) {
    return viewport_checked_record(n, plan, ty, read, context);
}

static struct plan_value_option viewport_checked_field(void *context, uint32_t index) {
    const struct viewport_checked_context *c = context;
    const struct fields_row *field = plan_field(c->plan, index);
    struct plan_value_option value = c->read(c->context, plan_str(c->plan, field->name), field->ty);
    if (!value.some || !plan_value_conforms(&value.value, c->plan, field->ty))
        return (struct plan_value_option){};
    return value;
}

// viewport.rs:103-114
static struct plan_value_option viewport_checked_record(
    size_t n, const struct plan *plan, uint32_t ty,
    struct plan_value_option (*read)(void *context, struct slice, uint32_t), void *context) {
    const struct types_row *record = plan_type(plan, ty);
    if (record->kind != TYPE_KIND_RECORD)
        return (struct plan_value_option){};
    struct viewport_checked_context c = {.plan = plan, .read = read, .context = context};
    return viewport_collect_record(n, record->fields, viewport_checked_field, &c);
}

static struct plan_value_option viewport_segment_field(void *context, struct slice name, uint32_t ty) {
    const struct segment_rect *seg = context;
    (void)ty;
    if (slice_is(name, "x"))
        return (struct plan_value_option){true, viewport_number(seg->x)};
    if (slice_is(name, "y"))
        return (struct plan_value_option){true, viewport_number(seg->y)};
    if (slice_is(name, "width"))
        return (struct plan_value_option){true, viewport_number(seg->width)};
    if (slice_is(name, "height"))
        return (struct plan_value_option){true, viewport_number(seg->height)};
    return (struct plan_value_option){};
}

// viewport.rs:116-126
static struct plan_value_option viewport_project_segment(const struct plan *plan, uint32_t ty,
                                                         struct segment_rect seg) {
    return viewport_project_record(4, plan, ty, viewport_segment_field, &seg);
}

static struct plan_value_option viewport_visual_field(void *context, struct slice name, uint32_t ty) {
    const struct f32_x2 *size = context;
    (void)ty;
    if (slice_is(name, "width"))
        return (struct plan_value_option){true, viewport_number(size->at[0])};
    if (slice_is(name, "height"))
        return (struct plan_value_option){true, viewport_number(size->at[1])};
    if (slice_in(name, "offsetLeft", "offsetTop"))
        return (struct plan_value_option){true, viewport_number(0.0)};
    if (slice_is(name, "scale"))
        return (struct plan_value_option){true, viewport_number(1.0)};
    return (struct plan_value_option){};
}

// viewport.rs:129-139
// A native window has no page zoom, so what is visible is the window itself.
static struct plan_value_option viewport_project_visual(const struct plan *plan, uint32_t ty,
                                                        struct f32_x2 arg2) {
    return viewport_project_record(5, plan, ty, viewport_visual_field, &arg2);
}

// viewport.rs:141-156
static struct plan_value_option viewport_project_segments(const struct plan *plan, uint32_t list_ty,
                                                          const struct env_viewport_fold *fold) {
    const struct types_row *list = plan_type(plan, list_ty);
    if (list->kind != TYPE_KIND_LIST)
        return (struct plan_value_option){};
    if (!list->elem.some)
        return (struct plan_value_option){};
    uint32_t elem = list->elem.value;
    struct segment_rect_list active = env_viewport_fold_active_segments(fold);
    if (plan_list_length_violation(plan, list_ty, active.count).some)
        return (struct plan_value_option){};
    struct plan_value_list items = {};
    for (uint32_t i = 0; i < active.count; i++) {
        struct plan_value_option value = viewport_project_segment(plan, elem, active.at[i]);
        if (!value.some)
            return (struct plan_value_option){};
        PUSH(&items, value.value);
    }
    return (struct plan_value_option){true, plan_value_list(items)};
}

// viewport.rs:159-165
// `anyPointer` and `anyHover` of a phone or tablet (`touch`), or of a computer.
static struct slice_slice_pair viewport_any_input(bool touch) {
    if (touch)
        return (struct slice_slice_pair){TEXT("coarse"), TEXT("none")};
    return (struct slice_slice_pair){TEXT("fine"), TEXT("hover")};
}

static struct plan_value_option viewport_project_field(void *context, uint32_t index) {
    const struct viewport_project_context *c = context;
    const struct core_data_viewport_sample *sample = c->sample;
    const struct plan *plan = c->plan;
    const struct fields_row *field = plan_field(plan, index);
    struct slice name = plan_str(plan, field->name);
    if (slice_is(name, "segments"))
        return viewport_project_segments(plan, field->ty, &sample->fold);
    if (slice_is(name, "visualViewport"))
        return viewport_project_visual(plan, field->ty, sample->points);
    struct plan_value value;
    if (slice_is(name, "width"))
        value = viewport_number(sample->points.at[0]);
    else if (slice_is(name, "height"))
        value = viewport_number(sample->points.at[1]);
    else if (slice_is(name, "devicePixelRatio"))
        value = PLAN_VALUE_NONE;
    else if (slice_is(name, "keyboardHeight"))
        value = viewport_number(sample->keyboard_height);
    else if (slice_is(name, "safeAreaTop"))
        value = viewport_number(sample->safe_area.at[0]);
    else if (slice_is(name, "safeAreaRight"))
        value = viewport_number(sample->safe_area.at[1]);
    else if (slice_is(name, "safeAreaBottom"))
        value = viewport_number(sample->safe_area.at[2]);
    else if (slice_is(name, "safeAreaLeft"))
        value = viewport_number(sample->safe_area.at[3]);
    // Same wire bits as plan analysis's Preferences, without linking the compiler's viewport analysis
    // into a generated product.
    else if (slice_is(name, "screenReader"))
        value = plan_value_str(SCREEN_READER[(c->prefs >> 17) & 3]);
    else if (slice_is(name, "prefersReducedMotion"))
        value = viewport_bool((c->prefs & 1) != 0);
    else if (slice_is(name, "prefersReducedTransparency"))
        value = viewport_bool((c->prefs & 2) != 0);
    else if (slice_is(name, "prefersContrast"))
        value = plan_value_str(PREFERS_CONTRAST[(c->prefs >> 2) & 3]);
    else if (slice_is(name, "differentiateWithoutColor"))
        value = viewport_bool((c->prefs & (1 << 19)) != 0);
    else if (slice_is(name, "showBorders"))
        value = viewport_bool((c->prefs & (1 << 20)) != 0);
    else if (slice_is(name, "prefersColorScheme"))
        value = plan_value_str((c->prefs & 16) != 0 ? TEXT("dark") : TEXT("light"));
    else if (slice_is(name, "colorGamut"))
        value = plan_value_str(TEXT("srgb"));
    else if (slice_is(name, "dynamicRange"))
        value = plan_value_str(TEXT("standard"));
    else if (slice_is(name, "displayMode"))
        value = plan_value_str(c->display);
    else if (slice_is(name, "fullscreen"))
        value = viewport_bool(c->fullscreen);
    else if (slice_is(name, "arrangementAvailable"))
        value = viewport_bool((sample->preferences & (1u << 31)) != 0);
    else if (slice_is(name, "devicePosture"))
        value = plan_value_str(c->posture);
    else if (slice_is(name, "horizontalViewportSegments"))
        value = viewport_number(sample->fold.cols > 1 ? sample->fold.cols : 1);
    else if (slice_is(name, "verticalViewportSegments"))
        value = viewport_number(sample->fold.rows > 1 ? sample->fold.rows : 1);
    else if (slice_is(name, "pointer"))
        value = plan_value_str(TEXT("fine"));
    else if (slice_is(name, "hover"))
        value = plan_value_str(TEXT("hover"));
    else if (slice_is(name, "anyPointer"))
        value = plan_value_list(LIST_OF(struct plan_value_list, plan_value_str(c->any_pointer)));
    else if (slice_is(name, "anyHover"))
        value = plan_value_str(c->any_hover);
    else if (slice_is(name, "update"))
        value = plan_value_str(TEXT("fast"));
    else if (slice_is(name, "accessibilityTextSize")) {
        enum type_kind kind = plan_type(plan, field->ty)->kind;
        if (kind == TYPE_KIND_BOOL)
            value = viewport_bool(sample->ios_accessibility_text_size.some
                                  && sample->ios_accessibility_text_size.value);
        else if (kind == TYPE_KIND_NUMBER)
            value = viewport_number(1.0);
        else
            value = plan_value_str(TEXT("normal"));
    } else if (slice_is(name, "gpuTier"))
        value = plan_value_str(TEXT("unknown"));
    else
        return (struct plan_value_option){};
    if (!plan_value_conforms(&value, plan, field->ty))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, value};
}

// viewport.rs:167-242
struct plan_value_option viewport_project(const struct plan *plan, uint32_t ty,
                                          const struct core_data_viewport_sample *sample) {
    const struct types_row *record = plan_type(plan, ty);
    if (record->kind != TYPE_KIND_RECORD)
        return (struct plan_value_option){};
    size_t prefs = sample->preferences;
    struct viewport_project_context c = {.plan = plan, .sample = sample, .prefs = prefs};
    c.posture = sample->fold.posture == 1 ? TEXT("folded") : TEXT("continuous");
    struct slice_slice_pair any = viewport_any_input(EXACT_IOS || EXACT_ANDROID);
    c.any_pointer = any.first;
    c.any_hover = any.second;
    // The display-mode bits of plan analysis's Preferences.
    c.fullscreen = ((prefs >> 11) & 7) == 2;
    if (c.fullscreen)
        c.display = TEXT("fullscreen");
    else if (EXACT_IOS)
        c.display = TEXT("standalone");
    else
        c.display = TEXT("browser");
    return viewport_collect_record(26, record->fields, viewport_project_field, &c);
}

static struct plan_value_option viewport_split_field(void *context, uint32_t id) {
    const struct viewport_split_context *c = context;
    const struct fields_row *field = plan_field(c->plan, id);
    size_t index;
    if (!slice_size(plan_str(c->plan, field->name), &index))
        return (struct plan_value_option){};
    if (index >= c->plan->route_splits.count)
        return (struct plan_value_option){};
    const struct route_splits_row *row = &c->plan->route_splits.at[index];
    struct split_spec split = {
        .route = row->route,
        .width = row->width,
        .min_width = row->min_width,
        .min_pane = row->min_pane,
        .max_pane = row->max_pane,
    };
    struct constraints_option size =
        constraints_from_points(c->sample->points.at[0], c->sample->points.at[1]);
    uint32_t width = size.some ? (uint32_t)(size.value.width / 64) : 0;
    struct viewport_geometry geometry =
        viewport_geometry_for_split(width, c->sample->fold.cols, c->sample->preferences);
    if (plan_type(c->plan, field->ty)->kind != TYPE_KIND_BOOL)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, viewport_bool(!split_spec_is_open(split, geometry))};
}

// viewport.rs:245-272
struct plan_value_option viewport_project_splits(const struct plan *plan, uint32_t ty,
                                                 const struct core_data_viewport_sample *sample) {
    const struct types_row *record = plan_type(plan, ty);
    if (!slice_equal(plan_str(plan, record->name), PLAN_SPLIT_READ))
        return viewport_project(plan, ty, sample);
    if (record->kind != TYPE_KIND_RECORD || record->fields.len != 1 || !plan->router.some)
        return (struct plan_value_option){};
    struct viewport_split_context c = {.plan = plan, .sample = sample};
    return viewport_collect_record(1, record->fields, viewport_split_field, &c);
}
