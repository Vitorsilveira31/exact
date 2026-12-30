// engine/core/src/layout_seam/session.rs
#include "../core.h"

// Stage closures of the turn's layout functions: each captures what its Rust closure reads.
struct intrinsic_stage {
    struct slot_id id;
    struct f32_f32_pair_option size;
};

struct baseline_stage {
    struct slot_id id;
    struct f32_option baseline;
};

struct titles_stage {
    struct slot_id id;
    struct slice_option titles;
};

struct reservation_stage {
    struct slot_id id;
    struct slice_option reservation;
};

struct markdown_stage {
    struct slot_id id;
    bool enabled;
};

struct rows_stage {
    struct slot_id id;
    struct u32_option rows;
};

struct span_stage {
    struct slot_id id;
    bool row_span;
    struct u32_option span;
};

#if EXACT_NATIVE || (EXACT_SELECT_CONTROL && !EXACT_HOST_APPKIT)
// Text of an authored value: `Some(&Text)` as a present slice, `None` as an absent one.
static struct slice_option optional_text(const struct scene_delta_text *value) {
    return value ? (struct slice_option){true, value->value} : (struct slice_option){};
}
#endif

// session.rs:520-525
void core_session_set_native_button_sizing(struct core_session *self, bool enabled) {
    self->layout.native_button_sizing = enabled;
    struct layout_driver *driver = self->layout_links.driver;
    if (driver)
        driver->set_native_button_sizing(driver->self, enabled);
}

static bool poll_retirement(void *context) {
    return layout_links_poll_queue(context);
}

// session.rs:528-536
struct pending_step core_session_take_layout_retirement(struct core_session *self) {
    struct layout_links *links = &self->layout_links;
    struct layout_driver *driver = links->driver;
    links->driver = nullptr;
    struct pending_step current = driver ? driver->retire(driver->self) : (struct pending_step){};
    struct pending_step_list *owners = links->retiring;
    if (!owners)
        return current;
    links->retiring = nullptr;
    if (driver)
        PUSH(owners, current);
    return (struct pending_step){poll_retirement, owners};
}

// session.rs:539-541
struct layout_driver *core_session_layout_driver(const struct core_session *self) {
    return self->layout_links.driver;
}

// session.rs:542-559
void core_session_set_layout_driver(struct core_session *self, struct layout_driver *driver) {
    if (driver) {
        driver->set_native_button_sizing(driver->self, self->layout.native_button_sizing);
        driver->set_text_source(driver->self, &self->layout_links.text);
        bool root_changed = false;
        struct core_fault fault = {};
        if (!driver->set_root_font(driver->self, self->layout.body, &root_changed, &fault))
            UNREACHABLE("an empty layout driver accepts the session root font");
        if (self->layout.insets) {
            struct core_fault ignored = {};
            driver->set_env(driver->self, &self->layout.insets->env, &ignored);
        }
    }
    struct layout_driver *previous = self->layout_links.driver;
    self->layout_links.driver = driver;
    if (previous) {
        if (!self->layout_links.retiring)
            self->layout_links.retiring = NEW(struct pending_step_list);
        PUSH(self->layout_links.retiring, previous->retire(previous->self));
    }
}

// session.rs:562-570
bool core_session_require_region_parent(const struct core_session *self, struct slot_id id,
                                        struct core_fault *error) {
    struct core_fault refusal = {};
    if (layout_seam_require_container(&self->layout, id, &refusal))
        return true;
    *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
    return false;
}

// session.rs:571-573
void core_session_set_layout_factory(struct core_session *self, struct layout_driver *(*factory)(void)) {
    core_session_set_layout_driver(self, factory ? factory() : nullptr);
}

// session.rs:580-583
struct scroll_port_option core_session_scroll_port(const struct core_session *self, struct slot_id id) {
    struct layout_output_option output = layout_seam_output(&self->layout, id);
    if (!output.some)
        return (struct scroll_port_option){};
    struct extended_option extended =
        layout_seam_extended_with(&self->layout, id, self->layout_links.borders);
    return (struct scroll_port_option){true, layout_output_scroll_port(output.value, extended)};
}

// session.rs:585-587
struct layout_output_option core_session_layout_output(const struct core_session *self, struct slot_id id) {
    return layout_seam_output(&self->layout, id);
}

// session.rs:589-592
struct layout_seam_rect_slot_id_option_pair_option core_session_geometry_box(const struct core_session *self,
                                                                             struct slot_id id) {
    const struct layout_row *row = nullptr;
    struct core_fault error = {};
    if (!layout_seam_row(&self->layout, id, &row, &error))
        return (struct layout_seam_rect_slot_id_option_pair_option){};
    bool top_layer = layout_kind_is_top_layer(row->kind);
    struct slot_id_option parent = top_layer ? (struct slot_id_option){} : row->parent;
    return (struct layout_seam_rect_slot_id_option_pair_option){true, {row->rect, parent}};
}

// session.rs:594-596
bool core_session_is_scroller(const struct core_session *self, struct slot_id id) {
    const struct layout_row *row = nullptr;
    struct core_fault error = {};
    return layout_seam_row(&self->layout, id, &row, &error) && row->kind == LAYOUT_KIND_SCROLL;
}

// session.rs:599-601
struct extended_option core_session_layout_extended(const struct core_session *self, struct slot_id id) {
    return layout_seam_extended_with(&self->layout, id, self->layout_links.borders);
}

// session.rs:603-605
struct body_font core_session_body_font(const struct core_session *self) {
    return self->layout.body;
}

// session.rs:613-615
const struct computed_style *core_session_computed_style(const struct core_session *self, struct slot_id id) {
    return layout_seam_style(&self->layout, id);
}

#if EXACT_BUTTON_METRICS
// session.rs:652-662
bool core_session_replace_button_metrics(struct core_session *self, struct button_metrics *next,
                                         struct core_verdict *error) {
    struct button_metrics *old = self->layout_links.text.buttons;
    self->layout_links.text.buttons = next;
    if (!core_session_remeasure_text(self, error)) {
        self->layout_links.text.buttons = old;
        return false;
    }
    return true;
}
#endif

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
static bool remeasure_text_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    (void)context;
    (void)error;
    struct core_session *session = turn->session;
    struct layout_driver *driver = session->layout_links.driver;
    if (driver) {
        driver->remeasure_text(driver->self);
        session->layout.needs_flush = true;
    }
    return true;
}
#endif

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
// session.rs:666-675
bool core_session_remeasure_text(struct core_session *self, struct core_verdict *error) {
    return core_session_turn_unit(self, remeasure_text_turn, nullptr, error);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
// session.rs:691-739
bool core_session_project_control_content(struct core_session *self, struct slot_id id,
                                          enum string_property field, const struct scene_delta_text *value,
                                          struct core_fault *error) {
    if (field == STRING_PROPERTY_IMAGE_SOURCE) {
        struct layout_driver *driver = self->layout_links.driver;
        if (driver) {
            bool changed = false;
            struct slice symbol = value ? value->value : TEXT("");
            if (!driver->set_button_symbol(driver->self, id, symbol, &changed, error))
                return false;
            self->layout.needs_flush |= changed;
        }
        return true;
    }
#if EXACT_NATIVE
    if (field != STRING_PROPERTY_VALUE && field != STRING_PROPERTY_PLACEHOLDER)
        return true;
    const struct layout_row *row = paged_column_layout_row_get(&self->layout.rows, id);
    if (!row || !(row->kind == LAYOUT_KIND_FIELD || row->kind == LAYOUT_KIND_TEXT_AREA)
        || !computed_style_content_sized_field(layout_seam_shared_get(&row->style)))
        return true;
    if (field == STRING_PROPERTY_VALUE) {
        struct scene_delta_text text = {};
        if (value)
            text = scene_delta_text_clone(value);
        else if (!core_session_text(self, TEXT(""), &text, error))
            return false;
        return layout_seam_set_text(&self->layout, id, &text, &self->scratch.journal,
                                    self->layout_links.driver, error);
    }
    struct layout_driver *driver = self->layout_links.driver;
    if (driver) {
        if (!driver->set_text_reservation(driver->self, id, optional_text(value), error))
            return false;
        self->layout.needs_flush = true;
    }
#endif
    return true;
}
#endif

#if !EXACT_MACOS
// The row that holds `row`, or null when it has no parent.
static const struct layout_row *layout_holder(const struct layout_seam *layout,
                                              const struct layout_row *row) {
    return row->parent.some ? paged_column_layout_row_get(&layout->rows, row->parent.value) : nullptr;
}

// An option stands in the select or in one of its groups.
static bool layout_in_select(const struct layout_seam *layout, const struct layout_row *row) {
    const struct layout_row *holder = layout_holder(layout, row);
    if (!holder)
        return false;
    if (holder->kind == LAYOUT_KIND_SELECT)
        return true;
    const struct layout_row *group = layout_holder(layout, holder);
    return group && group->kind == LAYOUT_KIND_SELECT;
}

#endif

#if EXACT_SELECT_CONTROL && !EXACT_HOST_APPKIT
// session.rs:743-768
// UIKit shows an option's value when it has no label.
bool core_session_reserve_select_value(struct core_session *self, struct slot_id id,
                                       const struct scene_delta_text *value, struct core_fault *error) {
#if EXACT_MACOS
    (void)self;
    (void)id;
    (void)value;
    (void)error;
    return true;
#else
    if (!self->layout.native_button_sizing)
        return true;
    const struct layout_row *row = paged_column_layout_row_get(&self->layout.rows, id);
    if (!row || !layout_in_select(&self->layout, row))
        return true;
    struct layout_driver *driver = self->layout_links.driver;
    if (driver) {
        if (!driver->set_text_reservation(driver->self, id, optional_text(value), error))
            return false;
        self->layout.needs_flush = true;
    }
    return true;
#endif
}
#endif

// session.rs:770-773
bool core_session_flush_layout(struct core_session *self, struct core_fault *error) {
    return layout_seam_flush(&self->layout, &self->scratch.journal, &self->layout_links, error);
}

// session.rs:799-801
bool core_turn_text_present(struct core_turn *self, struct slot_id id, bool present,
                            struct core_fault *error) {
    return core_turn_change_kind(self, id, LAYOUT_KIND_ABSENT_TEXT, LAYOUT_KIND_TEXT, present, error);
}

// session.rs:803-805
bool core_turn_progress_present(struct core_turn *self, struct slot_id id, bool present,
                                struct core_fault *error) {
    return core_turn_change_kind(self, id, LAYOUT_KIND_PROGRESS, LAYOUT_KIND_PROGRESS_BAR, present, error);
}

// session.rs:806-808
bool core_turn_field_multiline(struct core_turn *self, struct slot_id id, bool multiline,
                               struct core_fault *error) {
    return core_turn_change_kind(self, id, LAYOUT_KIND_FIELD, LAYOUT_KIND_TEXT_AREA, multiline, error);
}

// session.rs:809-811
bool core_turn_pressable_link(struct core_turn *self, struct slot_id id, bool linked,
                              struct core_fault *error) {
    return core_turn_change_kind(self, id, LAYOUT_KIND_BUTTON_BOX, LAYOUT_KIND_LINK, linked, error);
}

// session.rs:813-815
bool core_turn_dialog_block(struct core_turn *self, struct slot_id id, bool modal, struct core_fault *error) {
    return core_turn_change_kind(self, id, LAYOUT_KIND_CONTAINER, LAYOUT_KIND_DIALOG, modal, error);
}

static bool stage_intrinsic_size(void *context, struct core_session *s, struct core_fault *error) {
    const struct intrinsic_stage *c = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, c->id);
    if (!row)
        return true;
    if (row->kind != LAYOUT_KIND_IMAGE && row->kind != LAYOUT_KIND_SVG && row->kind != LAYOUT_KIND_WEB_VIEW
        && row->kind != LAYOUT_KIND_NATIVE_VIEW) {
        *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    struct layout_driver *driver = s->layout_links.driver;
    if (driver && !driver->set_intrinsic_size(driver->self, c->id, c->size, error))
        return false;
    s->layout.needs_flush = true;
    return true;
}

// session.rs:816-837
bool core_turn_set_intrinsic_size(struct core_turn *self, struct slot_id id, struct f32_f32_pair_option size,
                                  struct core_fault *error) {
    struct intrinsic_stage context = {id, size};
    return core_turn_stage_unit(self, stage_intrinsic_size, &context, error);
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
static bool stage_native_baseline(void *context, struct core_session *s, struct core_fault *error) {
    const struct baseline_stage *c = context;
    struct layout_driver *driver = s->layout_links.driver;
    return driver ? driver->set_native_baseline(driver->self, c->id, c->baseline, error) : true;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
// session.rs:840-851
bool core_turn_set_native_measurement(struct core_turn *self, struct slot_id id,
                                      struct f32_f32_pair_option size, struct f32_option baseline,
                                      struct core_fault *error) {
    if (!core_turn_set_intrinsic_size(self, id, size, error))
        return false;
    struct baseline_stage context = {id, baseline};
    return core_turn_stage_unit(self, stage_native_baseline, &context, error);
}
#endif

static bool stage_sizing_titles(void *context, struct core_session *s, struct core_fault *error) {
    const struct titles_stage *c = context;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver && !driver->set_text_reservation(driver->self, c->id, c->titles, error))
        return false;
    s->layout.needs_flush = true;
    return true;
}

// session.rs:853-861
bool core_turn_set_sizing_titles(struct core_turn *self, struct slot_id id, struct slice_option titles,
                                 struct core_fault *error) {
    struct titles_stage context = {id, titles};
    return core_turn_stage_unit(self, stage_sizing_titles, &context, error);
}

static bool stage_text_reservation(void *context, struct core_session *s, struct core_fault *error) {
    const struct reservation_stage *c = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, c->id);
    if (!row || (row->kind != LAYOUT_KIND_TEXT && row->kind != LAYOUT_KIND_ABSENT_TEXT))
        return true;
    // A live time owns the run while formatted. Keep its fallback
    // mounted so a later invalid instant can reveal it again.
    if (row->formatted_time != c->reservation.some) {
        struct layout_row *edited = nullptr;
        if (!layout_seam_edit(&s->layout, c->id, &s->scratch.journal, &edited, error))
            return false;
        edited->formatted_time = c->reservation.some;
        if (!layout_seam_sync_paragraph_runs(&s->layout, c->id, (struct slot_id_option){},
                                             &s->scratch.journal, s->layout_links.driver, error))
            return false;
    }
    struct layout_driver *driver = s->layout_links.driver;
    if (driver && !driver->set_text_reservation(driver->self, c->id, c->reservation, error))
        return false;
    s->layout.needs_flush = true;
    return true;
}

// session.rs:863-892
bool core_turn_set_text_reservation(struct core_turn *self, struct slot_id id,
                                    struct slice_option reservation, struct core_fault *error) {
    struct reservation_stage context = {id, reservation};
    return core_turn_stage_unit(self, stage_text_reservation, &context, error);
}

static bool stage_markdown(void *context, struct core_session *s, struct core_fault *error) {
    const struct markdown_stage *c = context;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver) {
        bool changed = false;
        if (!driver->set_markdown(driver->self, c->id, c->enabled, &changed, error))
            return false;
        s->layout.needs_flush |= changed;
    }
    return true;
}

// session.rs:894-905
bool core_turn_set_markdown(struct core_turn *self, struct slot_id id, bool enabled,
                            struct core_fault *error) {
#if EXACT_MARKDOWN_RUNS
    if (self->session->layout.markdown_runs)
        return core_turn_set_markdown_runs(self, id, enabled, error);
#endif
    struct markdown_stage context = {id, enabled};
    return core_turn_stage_unit(self, stage_markdown, &context, error);
}

static bool stage_svg_view_box(void *context, struct core_session *s, struct core_fault *error) {
    const struct intrinsic_stage *c = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, c->id);
    if (!row || row->kind != LAYOUT_KIND_SVG)
        return true;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver && !driver->set_intrinsic_size(driver->self, c->id, c->size, error))
        return false;
    s->layout.needs_flush = true;
    return true;
}

// session.rs:927-945
bool core_turn_set_svg_view_box(struct core_turn *self, struct slot_id id, struct f32_f32_pair_option size,
                                struct core_fault *error) {
    struct intrinsic_stage context = {id, size};
    return core_turn_stage_unit(self, stage_svg_view_box, &context, error);
}

static bool stage_textarea_rows(void *context, struct core_session *s, struct core_fault *error) {
    const struct rows_stage *c = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, c->id);
    if (!row || (row->kind != LAYOUT_KIND_FIELD && row->kind != LAYOUT_KIND_TEXT_AREA))
        return true;
    struct f32_f32_pair_option size = {};
    if (c->rows.some)
        size = (struct f32_f32_pair_option){true, {(float)c->rows.value, 1.0f}};
    struct layout_driver *driver = s->layout_links.driver;
    if (driver && !driver->set_intrinsic_size(driver->self, c->id, size, error))
        return false;
    s->layout.needs_flush = true;
    return true;
}

// session.rs:947-961
bool core_turn_set_textarea_rows(struct core_turn *self, struct slot_id id, struct u32_option rows,
                                 struct core_fault *error) {
    struct rows_stage context = {id, rows};
    return core_turn_stage_unit(self, stage_textarea_rows, &context, error);
}

static bool stage_table_span(void *context, struct core_session *s, struct core_fault *error) {
    const struct span_stage *c = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, c->id);
    if (!row || row->kind != LAYOUT_KIND_TABLE_CELL)
        return true;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver && !driver->set_table_span(driver->self, c->id, c->row_span, c->span, error))
        return false;
    s->layout.needs_flush = true;
    return true;
}

// session.rs:963-982
bool core_turn_set_table_span(struct core_turn *self, struct slot_id id, bool row_span,
                              struct u32_option span, struct core_fault *error) {
    struct span_stage context = {id, row_span, span};
    return core_turn_stage_unit(self, stage_table_span, &context, error);
}
