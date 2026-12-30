// engine/core-plan/src/lib.rs
#include "check-profile.h"

static struct core_plan_links core_plan_links_with_provider(struct core_plan_links self, uint32_t bit,
                                                            bool linked);

// lib.rs:86-93
struct text_method_option core_plan_text_method(struct slice name) {
    if (slice_is(name, "selectText"))
        return (struct text_method_option){true, TEXT_METHOD_SELECT};
    if (slice_is(name, "setSelectionRange"))
        return (struct text_method_option){true, TEXT_METHOD_SELECTION_RANGE};
    if (slice_is(name, "setRangeText"))
        return (struct text_method_option){true, TEXT_METHOD_RANGE_TEXT};
    return (struct text_method_option){};
}

// lib.rs:96-105
bool core_plan_appkit_command(struct slice name) {
    return slice_in(name, "hideWindow", "setWindowOpacity", "exitFullscreen", "requestFullscreen.window")
           || slice_equal(name, PAGE_ZOOM_COMMAND);
}

// lib.rs:228-231
// The iOS column needs literal colours even when the build host can carry roles.
bool core_plan_supports_colour_roles(struct metrics_column_option column) {
    return !(EXACT_IOS || EXACT_NO_SCENE_COLOURS) && !(column.some && column.value == METRICS_COLUMN_IOS);
}

// lib.rs:234-254
struct plan_value core_plan_input_record(const struct plan_value *value, bool checked, struct size_x2 arg2,
                                         struct slice direction, struct slice kind, struct slice_option data,
                                         bool composing) {
    return plan_value_record(LIST_OF(
        struct plan_value_list, plan_value_clone(value),
        (struct plan_value){PLAN_VALUE_BOOL, .bool_ = checked},
        (struct plan_value){PLAN_VALUE_NUMBER, .number = (double)arg2.at[0]},
        (struct plan_value){PLAN_VALUE_NUMBER, .number = (double)arg2.at[1]}, plan_value_str(direction),
        plan_value_str(kind), data.some ? plan_value_some(plan_value_str(data.value)) : PLAN_VALUE_NONE,
        (struct plan_value){PLAN_VALUE_BOOL, .bool_ = false},
        (struct plan_value){PLAN_VALUE_BOOL, .bool_ = composing}));
}

// lib.rs:344-346
struct decoder decoder_new(uint32_t properties, bool paged) {
    return decoder_select(properties, paged, false, false);
}

// lib.rs:354-356
struct decoder decoder_with_timer_delays(uint32_t properties, bool paged, bool failures) {
    return decoder_select(properties, paged, failures, true);
}

// lib.rs:359-382
struct decoder decoder_select(uint32_t properties, bool paged, bool failures, bool timer_delays) {
    // The plan's validator is not a field of the decoder: a PlanView supplies it.
    struct tables tables = {
        .components = (properties & DECODE_COMPONENTS) != 0,
        .paginated = (properties & PAGINATED) != 0,
        .failures = failures,
        .timer_delays = timer_delays,
        .refusals = false,
        .lives = false,
        .timeouts = false,
        .field_defaults = false,
        .functions = false,
    };
    return (struct decoder){.tables = tables, .paged = paged, .kinds = {}};
}

// lib.rs:392-409
struct decoder decoder_with_field_defaults(struct decoder self) {
    self.tables.field_defaults = true;
    return self;
}

// lib.rs:412-422
struct decoder decoder_with_functions(struct decoder self) {
    self.tables.functions = true;
    return self;
}

// lib.rs:426-433
struct decoder decoder_with_live_reads(struct decoder self) {
    self.tables.lives = true;
    return self;
}

// lib.rs:437-444
struct decoder decoder_with_timeouts(struct decoder self) {
    self.tables.timeouts = true;
    return self;
}

// lib.rs:447-451
struct decoder decoder_with_refusals(struct decoder self) {
    self.tables.refusals = true;
    return self;
}

// lib.rs:523-525
bool core_plan_button_role(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_BUTTON_ROLE);
}

// lib.rs:528-530
bool core_plan_critical_alert(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_SEVERITY);
}

// lib.rs:533-536
bool core_plan_button_spinner(const struct plan *plan) {
    EACH (s, plan->strings)
        if (slice_starts(*s, BUTTON_SPINNER))
            return true;
    return false;
}

// lib.rs:539-541
bool core_plan_default_focus(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_DEFAULT_FOCUS);
}

// lib.rs:549-551
bool core_plan_slider_neutral(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_NEUTRAL_VALUE);
}

// lib.rs:563-565
bool core_plan_access_actions(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS);
}

// lib.rs:589-591
bool core_plan_access_details(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_DETAILS);
}

// lib.rs:594-596
bool core_plan_speak_as(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS);
}

// lib.rs:599-601
bool core_plan_app_region(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_APP_REGION);
}

// lib.rs:610-627
// Whether a `:hover` block writes something that a native host draws. It draws no `box-shadow` and
// no `outline`.
bool core_plan_hover_looks(const struct plan *plan) {
    EACH (look, plan->looks) {
        if (looks_row_held(look) != 1)
            continue;
        EACH (id, bindings_range_iter(look->bindings)) {
            struct generated_style_id_option style = bindings_row_style_id(plan_binding(plan, *id));
            if (style.some
                && (style.value == GENERATED_STYLE_ID_BACKGROUND_COLOR
                    || style.value == GENERATED_STYLE_ID_TEXT_COLOR
                    || style.value == GENERATED_STYLE_ID_OPACITY || style.value == GENERATED_STYLE_ID_SCALE
                    || style.value == GENERATED_STYLE_ID_BORDER_COLOR_TOP
                    || style.value == GENERATED_STYLE_ID_BORDER_COLOR_RIGHT
                    || style.value == GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM
                    || style.value == GENERATED_STYLE_ID_BORDER_COLOR_LEFT))
                return true;
        }
    }
    return false;
}

// lib.rs:640-642
bool core_plan_input_labels(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_INPUT_LABELS);
}

// lib.rs:645-647
bool core_plan_button_value(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_VALUE);
}

// lib.rs:650-652
bool core_plan_activation_point(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT);
}

// lib.rs:664-668
bool core_plan_binds_property(const struct plan *plan, enum generated_prop_id prop) {
    EACH (b, plan->bindings)
        if (b->kind == BINDING_KIND_PROP && b->id == prop)
            return true;
    return false;
}

// lib.rs:671-673
bool core_plan_wakelock_required(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_WAKELOCK);
}

// lib.rs:701-703
bool core_plan_orientationlock_required(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ORIENTATIONLOCK);
}

// lib.rs:705-707
bool core_plan_sets_root_font(struct slice_size_map used) {
    return slice_size_map_has(used, ROOT_FONT_KEY);
}

// lib.rs:710-712
bool core_plan_url_opener(enum admission_host host, bool apple, bool preview) {
    return preview || apple || (URL_ROWS && host == ADMISSION_HOST_ANDROID_CANVAS);
}

// lib.rs:716-722
bool core_plan_links_paged_code(const struct core_plan_links *self) {
    // The assert always holds: `PAGING_AVAILABLE` is `!cfg!(exact_flat_code)` and that flag is off.
    return self->decoder.paged;
}

// lib.rs:724-731
static struct core_plan_links core_plan_links_with_provider(struct core_plan_links self, uint32_t bit,
                                                            bool linked) {
    if (linked)
        self.property_mask |= bit;
    else
        self.property_mask &= ~bit;
    return self;
}

// lib.rs:733-735
struct core_plan_links core_plan_links_with_clipboard_writer(struct core_plan_links self, bool linked) {
    return core_plan_links_with_provider(self, CLIPBOARD_WRITER, linked);
}

// lib.rs:737-739
struct core_plan_links core_plan_links_with_orientationlock(struct core_plan_links self, bool linked) {
    return core_plan_links_with_provider(self, ORIENTATIONLOCK, linked);
}

// lib.rs:741-743
struct core_plan_links core_plan_links_with_wakelock(struct core_plan_links self, bool linked) {
    return core_plan_links_with_provider(self, WAKELOCK, linked);
}

// lib.rs:749-758
unsigned __int128 core_plan_links_admitted_tables_mask(const struct core_plan_links *self) {
    struct tables tables = self->decoder.tables;
    tables.components = (self->property_mask & DECODE_COMPONENTS) != 0;
    tables.paginated = (self->property_mask & PAGINATED) != 0;
    tables.failures = self->data && self->data->failures;
    tables.timer_delays = (self->property_mask & LINKS_TIMERS) != 0 && self->decoder.tables.timer_delays;
    return tables_mask(tables);
}

// lib.rs:760-794
uint32_t core_plan_links_selection(const struct core_plan_links *self) {
    uint32_t selection = 0;
    if (self->styles) {
        const struct style_unit *s = self->styles;
        if (s->bind && (!self->product.some || (self->property_mask & POSITION_CHOICES) != 0))
            selection |= BOUND_STYLE;
        else if (s->bind || (s->paint && s->paint->bind))
            selection |= STYLE_MASK;
        else
            selection |= STYLED;
        if (s->baked || s->paint || (self->native && self->native->sheet_headers))
            selection |= MOUNTED_STYLE;
        if (s->borders)
            selection |= BORDERS;
    }
    if (self->run)
        selection |= STATEFUL;
    if (self->columns)
        selection |= LINKS_CARRIED;
    selection |= self->property_mask & PROPERTY_SELECTION;
    if (self->data && self->data->mutation_owners)
        selection |= MUTATION_OWNERS;
    if (self->data && self->data->schedule)
        selection |= SCHEDULED;
    return selection;
}

// lib.rs:804-808
struct core_plan_links core_plan_links_in_column(struct core_plan_links self, enum metrics_column column) {
    self.style_column = (struct metrics_column_option){true, column};
    return self;
}

// lib.rs:811-827
unsigned __int128 core_plan_links_inspection_tables(uint32_t select, const struct core_plan_links *self) {
    unsigned __int128 tables = self->product.some ? core_plan_links_admitted_tables_mask(self) : ALL_MASK;
    if (!(self->data && self->data->failures))
        tables &= ~FAILURE_MASK;
    // `admits_pages::<SELECT>` with this call's `select`.
    bool admits_pages =
        (select & self->property_mask & PAGINATED) != 0 && self->data && self->data->paginated;
    if (!admits_pages)
        tables &= ~PAGINATED_MASK;
    return tables;
}

// lib.rs:829-832
bool core_plan_links_admits_pages(const struct core_plan_links *self) {
    // The program has one value of SELECT, u32::MAX, so the header takes no select.
    return (self->property_mask & PAGINATED) != 0 && self->data && self->data->paginated;
}
