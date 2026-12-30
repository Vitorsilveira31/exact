// engine/core-layout/src/inline.rs
#include "core-layout.h"

static struct font_metrics late_shaper_with_shaper_font_metrics(
    const struct late_shaper *self, struct font_metrics (*f)(void *context, struct shaper **), void *context);
static struct segmentation_option late_shaper_with_shaper_segmentation_option(
    const struct late_shaper *self, struct segmentation_option (*f)(void *context, struct shaper **),
    void *context);
static struct shaped_run late_shaper_with_shaper_shaped_run(
    const struct late_shaper *self, struct shaped_run (*f)(void *context, struct shaper **), void *context);
static struct shaper_capabilities late_shaper_with_shaper_shaper_capabilities(
    const struct late_shaper *self, struct shaper_capabilities (*f)(void *context, struct shaper **),
    void *context);
static struct size_range_font_instance_pair_list late_shaper_with_shaper_size_range_font_instance_pair_list(
    const struct late_shaper *self,
    struct size_range_font_instance_pair_list (*f)(void *context, struct shaper **), void *context);
static struct balance_policy inline_default_balance_policy(void);
static struct solver_frame *inline_tier2_block_frame(const struct question_kind *kind, struct shaper **slot);

// The shaper of a layout slot, which holds the host shaper once `attach_shaper` has set it.
// `self` is the cell of the slot; the vtable of the slot points at it.
static struct shaper late_shaper_as_shaper(struct late_shaper *self);

// The encoder and the width search of `CoreLayoutDriver`, as `inline.c` declares them.
struct slice_option core_layout_driver_encode_slot_glyph_lines(struct core_layout_driver *self,
                                                               struct slot_id id, uint8_t extra_decorations);
struct i32_option core_layout_driver_compute_tight_text_width(struct core_layout_driver *self,
                                                              struct slot_id id, int32_t max_width,
                                                              int32_t precision);

// `as u32` of a float: negative and NaN give 0, and a value past the range gives the maximum.
static uint32_t inline_as_u32(float value) {
    if (!(value > 0))
        return 0;
    if (value >= 4294967296.0f)
        return UINT32_MAX;
    return (uint32_t)value;
}

// inline.rs:14-19
static struct font_metrics late_shaper_with_shaper_font_metrics(const struct late_shaper *self,
                                                                struct font_metrics (*f)(void *context,
                                                                                         struct shaper **),
                                                                void *context) {
    if (!self->value)
        UNREACHABLE("Tier-2 layout driver invoked before attach_shaper");
    return f(context, (struct shaper **)&self->value);
}

// inline.rs:14-19
static struct segmentation_option late_shaper_with_shaper_segmentation_option(
    const struct late_shaper *self, struct segmentation_option (*f)(void *context, struct shaper **),
    void *context) {
    if (!self->value)
        UNREACHABLE("Tier-2 layout driver invoked before attach_shaper");
    return f(context, (struct shaper **)&self->value);
}

// inline.rs:14-19
static struct shaped_run late_shaper_with_shaper_shaped_run(
    const struct late_shaper *self, struct shaped_run (*f)(void *context, struct shaper **), void *context) {
    if (!self->value)
        UNREACHABLE("Tier-2 layout driver invoked before attach_shaper");
    return f(context, (struct shaper **)&self->value);
}

// inline.rs:14-19
static struct shaper_capabilities late_shaper_with_shaper_shaper_capabilities(
    const struct late_shaper *self, struct shaper_capabilities (*f)(void *context, struct shaper **),
    void *context) {
    if (!self->value)
        UNREACHABLE("Tier-2 layout driver invoked before attach_shaper");
    return f(context, (struct shaper **)&self->value);
}

// inline.rs:14-19
static struct size_range_font_instance_pair_list late_shaper_with_shaper_size_range_font_instance_pair_list(
    const struct late_shaper *self,
    struct size_range_font_instance_pair_list (*f)(void *context, struct shaper **), void *context) {
    if (!self->value)
        UNREACHABLE("Tier-2 layout driver invoked before attach_shaper");
    return f(context, (struct shaper **)&self->value);
}

// The closures of the methods of `LateShaper`, each called on the host shaper.
static struct shaped_run late_shaper_shape_on_host(void *context, struct shaper **host) {
    return (*host)->shape((*host)->self, context);
}

static struct font_metrics late_shaper_metrics_on_host(void *context, struct shaper **host) {
    return (*host)->metrics((*host)->self, *(struct font_instance *)context);
}

struct late_shaper_fallback_args {
    struct slice text;
    const struct style_font_style *style;
    struct lang lang;
};

static struct size_range_font_instance_pair_list late_shaper_fallback_on_host(void *context,
                                                                              struct shaper **host) {
    struct late_shaper_fallback_args *a = context;
    return (*host)->fallback((*host)->self, a->text, a->style, a->lang);
}

struct late_shaper_boundaries_args {
    struct slice text;
    struct lang lang;
};

static struct segmentation_option late_shaper_boundaries_on_host(void *context, struct shaper **host) {
    struct late_shaper_boundaries_args *a = context;
    return (*host)->word_boundaries((*host)->self, a->text, a->lang);
}

static struct shaper_capabilities late_shaper_capabilities_on_host(void *context, struct shaper **host) {
    (void)context;
    return (*host)->capabilities((*host)->self);
}

// inline.rs:23-25
struct shaped_run late_shaper_shape(struct late_shaper *self, const struct shape_request *req) {
    return late_shaper_with_shaper_shaped_run(self, late_shaper_shape_on_host, (void *)req);
}

// inline.rs:26-35
struct font_metrics late_shaper_metrics(struct late_shaper *self, struct font_instance font) {
    struct font_metrics m = late_shaper_with_shaper_font_metrics(self, late_shaper_metrics_on_host, &font);
    // As a browser does. On a 1x display a fractional height can round down and cut a descender.
    if (EXACT_HOST_APPKIT) {
        float *extents[] = {&m.ascent, &m.descent, &m.line_gap};
        for (size_t i = 0; i < 3; i++)
            *extents[i] = (float)inline_as_u32(*extents[i] + 0.5f);
    }
    return m;
}

// inline.rs:36-43
struct size_range_font_instance_pair_list late_shaper_fallback(struct late_shaper *self, struct slice text,
                                                               const struct style_font_style *style,
                                                               struct lang lang) {
    struct late_shaper_fallback_args args = {text, style, lang};
    return late_shaper_with_shaper_size_range_font_instance_pair_list(self, late_shaper_fallback_on_host,
                                                                      &args);
}

// inline.rs:44-46
struct segmentation_option late_shaper_word_boundaries(struct late_shaper *self, struct slice text,
                                                       struct lang lang) {
    struct late_shaper_boundaries_args args = {text, lang};
    return late_shaper_with_shaper_segmentation_option(self, late_shaper_boundaries_on_host, &args);
}

// inline.rs:47-49
struct shaper_capabilities late_shaper_capabilities(const struct late_shaper *self) {
    return late_shaper_with_shaper_shaper_capabilities(self, late_shaper_capabilities_on_host, nullptr);
}

// inline.rs:67-81
// The glyph encoder and the width search take the driver as `&self`; the field's type says so.
static struct slice_option inline_glyph_lines(const struct core_layout_driver *self, struct slot_id id,
                                              uint8_t extra) {
    return core_layout_driver_encode_slot_glyph_lines((struct core_layout_driver *)self, id, extra);
}

static struct i32_option inline_tight_width(const struct core_layout_driver *self, struct slot_id id,
                                            int32_t max_width, int32_t precision) {
    return core_layout_driver_compute_tight_text_width((struct core_layout_driver *)self, id, max_width,
                                                       precision);
}

// inline.rs:67-81
struct inline_state inline_state_new(struct shaper *shaper) {
    struct style_box_style inline_box = style_box_style_default();
    inline_box.display = STYLE_DISPLAY_INLINE;
    return (struct inline_state){
        .shaper = shaper,
        .glyph_lines = inline_glyph_lines,
        .tight_width = inline_tight_width,
        .inline_box = BOX(inline_box),
    };
}

// inline.rs:84-89
static struct balance_policy inline_default_balance_policy(void) {
    return (struct balance_policy){
        .select = text_balance_search,
        .max_lines = 6,
    };
}

// inline.rs:91-99
static struct solver_frame *inline_tier2_block_frame(const struct question_kind *kind, struct shaper **slot) {
    struct block_frame frame = block_frame_new(kind);
    frame = block_frame_with_paragraph_clamping(frame);
    frame = block_frame_with_block_alignment(frame);
    frame = block_frame_with_font_services(frame, *slot);
    frame = block_frame_with_inline_policies(
        frame, nullptr, (struct balance_policy_option){true, inline_default_balance_policy()});
    return BOX(block_frame_as_solver_frame(BOX(frame)));
}

// The configured factory of a Tier-2 driver with buttons: the buttons and the solver factories of
// the registry, and the late shaper that the block frames read.
struct tier2_buttons {
    struct node_key_bool_solver_pair_map *buttons;
    bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    bool (*grid)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    struct shaper *shaper;
};

// The solver of one button and the late shaper of its frames.
struct tier2_button {
    struct node_key node;
    enum solver inner;
    bool (*flex)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    bool (*grid)(struct node_key, const struct question_kind *, struct solver_frame **out,
                 struct layout_refusal *error);
    struct shaper *shaper;
};

// inline.rs:109-119
static bool tier2_button_make(void *context, const struct question_kind *kind, struct solver_frame **out,
                              struct layout_refusal *error) {
    struct tier2_button *b = context;
    switch (b->inner) {
    case SOLVER_FLEX:
        return b->flex(b->node, kind, out, error);
    case SOLVER_GRID:
        return b->grid(b->node, kind, out, error);
    default:
        *out = inline_tier2_block_frame(kind, &b->shaper);
        return true;
    }
}

// inline.rs:109-122
static struct solver_frame_mut_layout_refusal_result_option tier2_configured_factory(
    void *context, const struct job_question *q) {
    struct tier2_buttons *c = context;
    struct bool_solver_pair *entry = node_key_bool_solver_pair_map_get(*c->buttons, q->node);
    if (entry) {
        bool fits = entry->first;
        struct tier2_button *make = BOX(((struct tier2_button){
            .node = q->node,
            .inner = entry->second,
            .flex = c->flex,
            .grid = c->grid,
            .shaper = c->shaper,
        }));
        struct button_frame frame =
            button_frame_with_inline_labels(button_frame_new(&q->kind, fits, tier2_button_make, make));
        struct solver_frame_mut_layout_refusal_result ok = {
            .ok = true,
            .value = BOX(button_frame_as_solver_frame(BOX(frame))),
        };
        return (struct solver_frame_mut_layout_refusal_result_option){true, ok};
    }
    if (q->solver != SOLVER_BLOCK)
        return (struct solver_frame_mut_layout_refusal_result_option){};
    struct solver_frame_mut_layout_refusal_result ok = {
        .ok = true,
        .value = inline_tier2_block_frame(&q->kind, &c->shaper),
    };
    return (struct solver_frame_mut_layout_refusal_result_option){true, ok};
}

// inline.rs:101-133, with BUTTONS = true
struct layout_driver *inline_finish_tier2(struct solver_registry reg) {
    struct shaper *slot = BOX(late_shaper_as_shaper(NEW(struct late_shaper)));
    struct shaper *shaper = slot;
    struct node_key_bool_solver_pair_map *buttons = NEW(struct node_key_bool_solver_pair_map);
    struct tier2_buttons *context = BOX(((struct tier2_buttons){
        .buttons = buttons,
        .flex = reg.flex,
        .grid = reg.grid,
        .shaper = shaper,
    }));
    reg = solver_registry_with_configured_factory(reg, tier2_configured_factory, context);
    struct core_layout_driver driver = core_layout_driver_new(reg, buttons);
    driver.late_shaper = (struct shaper_mut_option){true, slot};
    return BOX(core_layout_driver_as_layout_driver(BOX(driver)));
}

// inline.rs:145-150
bool inline_attach_shaper(struct layout_driver *driver, struct shaper *shaper, struct layout_driver **out,
                          struct slice *error) {
    return inline_attach_shaper_with_label_breaks(driver, shaper, (struct u16_option){}, out, error);
}

// inline.rs:154-175
bool inline_attach_shaper_with_label_breaks(struct layout_driver *driver, struct shaper *shaper,
                                            struct u16_option native_hyphens, struct layout_driver **out,
                                            struct slice *error) {
    if (driver->kind != ANY_CORE_LAYOUT_DRIVER) {
        *error = TEXT("attach_shaper requires CoreLayoutDriver");
        return false;
    }
    struct core_layout_driver *core = driver->self;
    if (!core->late_shaper.some) {
        *error = TEXT("attach_shaper requires a Tier-2 driver constructor (driver_*_tier2)");
        return false;
    }
    struct shaper *slot = core->late_shaper.value;
    ((struct late_shaper *)slot->self)->value = shaper;
    layout_job_set_shaper(live_job_simple_tree_layout_releases_deref(driver_job_deref(&core->job)), slot);
    struct inline_state inline_ = inline_state_new(shaper);
    inline_.native_hyphens = native_hyphens;
    core->inline_ = BOX(inline_);
    *out = driver;
    return true;
}

// inline.rs:179-181
struct layout_driver *inline_driver_all_with_inline(struct shaper *shaper) {
    struct layout_driver *out = nullptr;
    struct slice error = {};
    if (!inline_attach_shaper(drivers_driver_all_tier2(), shaper, &out, &error))
        UNREACHABLE("driver_all_tier2 accepts attach_shaper");
    return out;
}

// inline.rs:14-49 (the trait's methods that `LateShaper` does not override take the trait's defaults)
static struct collect_shapes *late_shaper_as_shaper__collector(void *self) {
    (void)self;
    return nullptr;
}

static struct shaped_run late_shaper_as_shaper__shape(void *self, const struct shape_request *req) {
    return late_shaper_shape(self, req);
}

static struct shaped_run_option late_shaper_as_shaper__poll_shape(void *self,
                                                                  const struct shape_request *req) {
    return (struct shaped_run_option){true, late_shaper_shape(self, req)};
}

static struct shape_paragraph_option_option late_shaper_as_shaper__poll_text(
    void *self, const struct shape_paragraph *text) {
    (void)self;
    (void)text;
    return (struct shape_paragraph_option_option){true, {}};
}

static struct font_metrics late_shaper_as_shaper__metrics(void *self, struct font_instance font) {
    return late_shaper_metrics(self, font);
}

static struct size_range_font_instance_pair_list late_shaper_as_shaper__fallback(
    void *self, struct slice text, const struct style_font_style *style, struct lang lang) {
    return late_shaper_fallback(self, text, style, lang);
}

static size_t late_shaper_as_shaper__fallback_window_limit(void *self) {
    (void)self;
    return SIZE_MAX;
}

static bool late_shaper_as_shaper__fallback_is_edit_local(void *self) {
    (void)self;
    return false;
}

static struct size_range_font_instance_pair_list late_shaper_as_shaper__fallback_window(
    void *self, struct slice text, struct size_range target, const struct style_font_style *style,
    struct lang lang) {
    return late_shaper_fallback(self, slice_range(text, target.start, target.end), style, lang);
}

static struct segmentation_option late_shaper_as_shaper__word_boundaries(void *self, struct slice text,
                                                                         struct lang lang) {
    return late_shaper_word_boundaries(self, text, lang);
}

static struct lang late_shaper_as_shaper__language(void *self, struct slice tag) {
    (void)self;
    (void)tag;
    return (struct lang){};
}

static struct shaper_capabilities late_shaper_as_shaper__capabilities(void *self) {
    return late_shaper_capabilities(self);
}

static struct shaper late_shaper_as_shaper(struct late_shaper *self) {
    return (struct shaper){
        .self = self,
        .collector = late_shaper_as_shaper__collector,
        .shape = late_shaper_as_shaper__shape,
        .poll_shape = late_shaper_as_shaper__poll_shape,
        .poll_text = late_shaper_as_shaper__poll_text,
        .metrics = late_shaper_as_shaper__metrics,
        .fallback = late_shaper_as_shaper__fallback,
        .fallback_window_limit = late_shaper_as_shaper__fallback_window_limit,
        .fallback_is_edit_local = late_shaper_as_shaper__fallback_is_edit_local,
        .fallback_window = late_shaper_as_shaper__fallback_window,
        .word_boundaries = late_shaper_as_shaper__word_boundaries,
        .language = late_shaper_as_shaper__language,
        .capabilities = late_shaper_as_shaper__capabilities,
    };
}
