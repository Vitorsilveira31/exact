// engine/core/src/layout_seam/session.rs
#include "../core.h"

static bool core_turn_restyle_box(struct core_turn *self, struct slot_id id, struct slot_id_option peer,
                                  struct core_fault *error);

struct view_regions_call {
    struct slot_id id;
    struct view_report report;
};

static bool set_view_regions_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct view_regions_call *call = context;
    struct layout_driver *driver = s->layout_links.driver;
    (void)error;
    if (driver) {
        driver->set_view_regions(driver->self, call->id, call->report);
        s->layout.needs_flush = true;
    }
    return true;
}

// session.rs:983-995
bool core_turn_set_view_regions(struct core_turn *self, struct slot_id id, struct view_report report,
                                struct core_fault *error) {
    struct view_regions_call call = {id, report};
    return core_turn_stage_unit(self, set_view_regions_stage, &call, error);
}

struct owner_call {
    struct slot_id id;
    struct owner_block_option owner;
    struct i32_i32_option_pair_option container;
};

static bool set_owner_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct owner_call *call = context;
    struct layout_driver *driver = s->layout_links.driver;
    (void)error;
    if (driver)
        driver->set_owner(driver->self, call->id, call->owner, call->container);
    s->layout.needs_flush = true;
    return true;
}

// session.rs:997-1010
bool core_turn_set_owner(struct core_turn *self, struct slot_id id, struct owner_block_option owner,
                         struct i32_i32_option_pair_option container, struct core_fault *error) {
    struct owner_call call = {id, owner, container};
    return core_turn_stage_unit(self, set_owner_stage, &call, error);
}

struct covered_call {
    struct slot_id id;
    bool covered;
};

static bool set_covered_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct covered_call *call = context;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver)
        TRY(driver->set_covered(driver->self, call->id, call->covered, error));
    s->layout.needs_flush = true;
    return true;
}

// session.rs:1012-1020
bool core_turn_set_covered(struct core_turn *self, struct slot_id id, bool covered,
                           struct core_fault *error) {
    struct covered_call call = {id, covered};
    return core_turn_stage_unit(self, set_covered_stage, &call, error);
}

static bool set_aside_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct covered_call *call = context;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver)
        TRY(driver->set_aside(driver->self, call->id, call->covered, error));
    s->layout.needs_flush = true;
    return true;
}

// session.rs:1022-1030
bool core_turn_set_aside(struct core_turn *self, struct slot_id page, bool aside, struct core_fault *error) {
    struct covered_call call = {page, aside};
    return core_turn_stage_unit(self, set_aside_stage, &call, error);
}

struct change_kind_call {
    struct slot_id id;
    enum layout_kind off;
    enum layout_kind on;
    bool enable;
};

static bool change_kind_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct change_kind_call *call = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, call->id);
    if (!row)
        return true;
    if ((row->kind == call->off || row->kind == call->on) && (row->kind == call->on) != call->enable) {
        enum layout_kind kind = call->enable ? call->on : call->off;
        struct txn_journal *j = &s->scratch.journal;
        struct layout_row *edited = nullptr;
        TRY(layout_seam_edit(&s->layout, call->id, j, &edited, error));
        edited->kind = kind;
        struct layout_driver *driver = s->layout_links.driver;
        if (driver) {
            TRY(driver->set_kind(driver->self, call->id, kind, error));
            // The driver puts a box that leaves the top layer after its siblings.
            if (layout_kind_is_top_layer(call->on) && !call->enable) {
                const struct layout_row *placed = nullptr;
                TRY(layout_seam_row(&s->layout, call->id, &placed, error));
                if (placed->parent.some) {
                    struct slot_id parent = placed->parent.value;
                    struct slot_id_option before = layout_seam_in_flow(&s->layout, placed->next);
                    TRY(driver->place_before(driver->self, call->id, parent, before, error));
                }
            }
        }
        // A computed href can change the alignment inherited by the label.
        if (call->off == LAYOUT_KIND_BUTTON_BOX)
            TRY(layout_seam_restyle(&s->layout, call->id, j, s->layout_links.driver, error));
        TRY(layout_seam_sync_paragraph_runs(&s->layout, call->id, (struct slot_id_option){}, j,
                                            s->layout_links.driver, error));
        s->layout.needs_flush = true;
    }
    return true;
}

// session.rs:1031-1070
bool core_turn_change_kind(struct core_turn *self, struct slot_id id, enum layout_kind off,
                           enum layout_kind on, bool enable, struct core_fault *error) {
    struct change_kind_call call = {id, off, on, enable};
    return core_turn_stage_unit(self, change_kind_stage, &call, error);
}

// session.rs:1072-1092
bool core_turn_layout_node(struct core_turn *self, struct slice text, struct slot_id_option parent,
                           enum layout_kind kind, struct constraints space, struct style_site site,
                           struct slot_id *out, struct core_fault *error) {
    struct slot_id id = {};
    TRY(core_turn_layout_node_before(self, text, parent, kind, space, site, (struct inline_style){},
                                     (struct slot_id_option){}, nullptr, &id, error));
    TRY(core_turn_body_paint(self, id, (struct u32_option){}, error));
    *out = id;
    return true;
}

struct layout_node_call {
    struct slice text;
    struct slot_id_option parent;
    enum layout_kind kind;
    struct constraints space;
    struct style_site site;
    struct inline_style inline_;
    struct slot_id_option peer;
    struct insert_point *before;
    struct slot_id id;
};

static bool layout_node_before_stage(void *context, struct core_session *s, struct slot_id *out,
                                     struct core_fault *error) {
    const struct layout_node_call *call = context;
    const struct journal_write *last = LAST(s->scratch.writes);
    if (!last || last->kind != JOURNAL_WRITE_CREATE) {
        *error = (struct core_fault){CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct unstyled row = {
        .kind = call->kind,
        .text = scene_delta_text_clone(&last->create.second),
        .site = call->site,
        .inline_ = call->inline_,
        .parent = call->parent,
    };
    TRY(constraints_validate(call->space, &row.space, error));
    TRY(layout_seam_mount(&s->layout, call->id, row, call->text, call->peer, &s->scratch.journal,
                          s->layout_links.driver, error));
    if (call->parent.some)
        TRY(core_session_insert_child(s, call->parent.value, call->id, call->before, error));
    *out = call->id;
    return true;
}

// session.rs:1093-1133
bool core_turn_layout_node_before(struct core_turn *self, struct slice text, struct slot_id_option parent,
                                  enum layout_kind kind, struct constraints space, struct style_site site,
                                  struct inline_style inline_, struct slot_id_option peer,
                                  struct insert_point *before, struct slot_id *out,
                                  struct core_fault *error) {
    struct slot_id id = {};
    TRY(core_turn_create_text(self, text, &id, error));
    struct layout_node_call call = {text, parent, kind, space, site, inline_, peer, before, id};
    return core_turn_stage_slot_id(self, layout_node_before_stage, &call, out, error);
}

struct body_paint_call {
    struct slot_id id;
    bool active;
};

static bool set_body_paint_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct body_paint_call *call = context;
    struct layout_seam *layout = &s->layout;
    const struct layout_row *row = nullptr;
    TRY(layout_seam_row(layout, call->id, &row, error));
    bool was = row->reads_body;
    if (was != call->active) {
        struct txn_journal *journal = &s->scratch.journal;
        bool named = layout_seam_shared_get(&row->style)->named;
        if (!named)
            TRY(layout_seam_depends(layout, call->id, was, call->active, journal, error));
        struct layout_row *edited = nullptr;
        TRY(layout_seam_edit(layout, call->id, journal, &edited, error));
        edited->reads_body = call->active;
    }
    return true;
}

// session.rs:1149-1163
bool core_turn_set_body_paint(struct core_turn *self, struct slot_id id, bool active,
                              struct core_fault *error) {
    struct body_paint_call call = {id, active};
    return core_turn_stage_unit(self, set_body_paint_stage, &call, error);
}

// session.rs:1134-1147
bool core_turn_body_paint(struct core_turn *self, struct slot_id id, struct u32_option declaration,
                          struct core_fault *error) {
    TRY(core_turn_dial_paint(self, id, declaration, error));
    struct named_held *named = self->session->layout.named;
    if (!named || !named->paint)
        return true;
    bool active = named->paint(named->paint_context, id.slot, declaration);
    return core_turn_set_body_paint(self, id, active, error);
}

// session.rs:1177-1183
struct style_operand_option core_turn_inline_style_value(const struct core_turn *self, struct slot_id id,
                                                         struct style_prop_id property) {
    const struct layout_row *row = nullptr;
    struct core_fault ignored = {};
    if (!layout_seam_row(&self->session->layout, id, &row, &ignored))
        return (struct style_operand_option){};
    return inline_style_get(&row->inline_, property);
}

static bool style_operand_is_pixels(struct style_operand_option operand) {
    return operand.some && operand.value.kind == STYLE_OPERAND_VALUE
           && value_style_value_is_pixels(operand.value.value);
}

struct set_style_call {
    struct slot_id id;
    struct style_prop_id property;
    struct style_operand_option value;
    struct slot_id_inline_changes_u8_triple_option run;
};

static bool set_style_value_stage(void *context, struct core_session *s, struct inline_changes *out,
                                  struct core_fault *error) {
    const struct set_style_call *call = context;
    const struct layout_row *held = nullptr;
    TRY(layout_seam_row(&s->layout, call->id, &held, error));
    struct style_operand_option current = inline_style_get(&held->inline_, call->property);
    if (call->value.some && style_operand_option_equal(current, call->value)) {
        *out = (struct inline_changes){INLINE_CHANGES_CLEAN};
        return true;
    }
    struct layout_row *row = nullptr;
    TRY(layout_seam_edit(&s->layout, call->id, &s->scratch.journal, &row, error));
    uint16_t p = call->property.value;
    bool top_side = p == STYLE_PROP_ID_TOP.value || p == STYLE_PROP_ID_RIGHT.value
                    || p == STYLE_PROP_ID_BOTTOM.value || p == STYLE_PROP_ID_LEFT.value;
    bool offset = call->run.some && top_side && style_operand_is_pixels(call->value)
                  && style_operand_is_pixels(current);
    uint8_t initial = call->run.some ? call->run.value.third : 1;
    bool changed = false;
    TRY(inline_style_set(&row->inline_, call->property, call->value, initial, &changed, error));
    if (!changed)
        *out = (struct inline_changes){INLINE_CHANGES_CLEAN};
    else if (offset)
        *out = (struct inline_changes){INLINE_CHANGES_OFFSETS,
                                       .offsets = (uint8_t)(1u << (p - STYLE_PROP_ID_TOP.value))};
    else
        *out = (struct inline_changes){INLINE_CHANGES_CASCADE};
    return true;
}

// session.rs:1184-1224
bool core_turn_set_style_value(struct core_turn *self, struct slot_id id, struct style_prop_id property,
                               struct style_operand_option value, struct core_fault *error) {
    struct slot_id_inline_changes_u8_triple_option run = self->style_run;
    if (run.some && !slot_id_equal(run.value.first, id))
        run = (struct slot_id_inline_changes_u8_triple_option){};
    struct set_style_call call = {id, property, value, run};
    struct inline_changes change = {};
    TRY(core_turn_stage_inline_changes(self, set_style_value_stage, &call, &change, error));
    if (change.kind == INLINE_CHANGES_CLEAN)
        return true;
    if (self->style_run.some && slot_id_equal(self->style_run.value.first, id)) {
        self->style_run.value.second = inline_changes_merge(self->style_run.value.second, change);
        return true;
    }
    return core_turn_restyle_box(self, id, (struct slot_id_option){}, error);
}

struct restyle_call {
    struct slot_id id;
    struct slot_id_option peer;
};

static bool restyle_box_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct restyle_call *call = context;
    if (call->peer.some)
        layout_seam_share_inline_style(&s->layout, call->id, call->peer.value);
    struct layout_seam_shared_option ready = {};
    if (call->peer.some)
        ready = layout_seam_matching_style(&s->layout, call->id, call->peer.value);
    return layout_seam_restyle_from(&s->layout, call->id, ready, &s->scratch.journal, s->layout_links.driver,
                                    error);
}

// session.rs:1226-1239
static bool core_turn_restyle_box(struct core_turn *self, struct slot_id id, struct slot_id_option peer,
                                  struct core_fault *error) {
    struct restyle_call call = {id, peer};
    return core_turn_stage_unit(self, restyle_box_stage, &call, error);
}

// session.rs:1241-1245
void core_turn_share_inline_style(struct core_turn *self, struct slot_id id, struct slot_id_option peer) {
    if (peer.some)
        layout_seam_share_inline_style(&self->session->layout, id, peer.value);
}

struct shifted_call {
    struct slot_id id;
    uint8_t mask;
};

static bool shifted_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct shifted_call *call = context;
    return layout_seam_shifted(&s->layout, call->id, call->mask, &s->scratch.journal, s->layout_links.driver,
                               error);
}

struct result_call {
    bool ok;
    struct core_fault error;
};

static bool result_call_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct result_call *call = context;
    (void)s;
    if (!call->ok)
        *error = call->error;
    return call->ok;
}

// session.rs:1249-1271
bool core_turn_with_style_run(struct core_turn *self, struct slot_id id, struct slot_id_option peer,
                              size_t declarations,
                              bool (*publish)(void *context, struct core_turn *, struct core_fault *error),
                              void *context, struct core_fault *error) {
    // Several bindings may write one property. Bound unused room even on a long run.
    size_t clamped = declarations < 1 ? 1 : declarations > 16 ? 16 : declarations;
    uint8_t initial = (uint8_t)clamped;
    struct slot_id_inline_changes_u8_triple_option previous = self->style_run;
    self->style_run =
        (struct slot_id_inline_changes_u8_triple_option){true, {id, {INLINE_CHANGES_CLEAN}, initial}};
    struct core_fault publish_error = {};
    bool published = publish(context, self, &publish_error);
    bool has_changes = self->style_run.some;
    struct inline_changes changes = has_changes ? self->style_run.value.second : (struct inline_changes){};
    self->style_run = previous;
    struct result_call result = {published, publish_error};
    TRY(core_turn_guarded_unit(self, result_call_stage, &result, error));
    if (has_changes && changes.kind == INLINE_CHANGES_OFFSETS && !previous.some) {
        struct shifted_call shift = {id, changes.offsets};
        return core_turn_stage_unit(self, shifted_stage, &shift, error);
    }
    if (!has_changes || changes.kind == INLINE_CHANGES_CLEAN)
        return true;
    return core_turn_restyle_box(self, id, previous.some ? (struct slot_id_option){} : peer, error);
}

struct layout_style_call {
    struct slot_id id;
    struct style_site site;
};

static bool set_layout_style_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct layout_style_call *call = context;
    struct layout_row *row = nullptr;
    TRY(layout_seam_edit(&s->layout, call->id, &s->scratch.journal, &row, error));
    row->site = call->site;
    bool last = row->parent.some && !row->next.some;
    bool ignored = false;
    TRY(style_site_last(&row->site, &row->state, last, &ignored, error));
    return layout_seam_restyle(&s->layout, call->id, &s->scratch.journal, s->layout_links.driver, error);
}

// session.rs:1273-1282
bool core_turn_set_layout_style(struct core_turn *self, struct slot_id id, struct style_site site,
                                struct core_fault *error) {
    struct layout_style_call call = {id, site};
    return core_turn_stage_unit(self, set_layout_style_stage, &call, error);
}

struct body_font_call {
    struct slot_id_list roots;
    struct body_font body;
};

static bool set_body_font_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct body_font_call *call = context;
    return layout_seam_set_body(&s->layout, call->roots, call->body, &s->scratch.journal,
                                s->layout_links.driver, error);
}

// session.rs:1283-1292
bool core_turn_set_body_font(struct core_turn *self, struct slot_id_list roots, struct body_font body,
                             struct core_fault *error) {
    struct body_font_call call = {roots, body};
    return core_turn_stage_unit(self, set_body_font_stage, &call, error);
}

struct modes_call {
    struct modes modes;
};

static bool set_modes_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct modes_call *call = context;
    return layout_seam_set_modes(&s->layout, call->modes, &s->scratch.journal, s->layout_links.driver, error);
}

// session.rs:1296-1302
bool core_turn_set_modes(struct core_turn *self, struct modes modes, struct core_fault *error) {
    struct modes_call call = {modes};
    return core_turn_stage_unit(self, set_modes_stage, &call, error);
}

// session.rs:1304-1306
const struct modes *core_turn_modes(const struct core_turn *self) {
    return core_session_modes(self->session);
}

// session.rs:1307-1309
bool core_turn_is_text(const struct core_turn *self, struct slot_id id) {
    return layout_seam_is_text_paragraph(&self->session->layout, id);
}

// session.rs:1310-1312
struct slot_id_option core_turn_layout_parent(const struct core_turn *self, struct slot_id id) {
    const struct layout_row *row = nullptr;
    struct core_fault ignored = {};
    if (!layout_seam_row(&self->session->layout, id, &row, &ignored))
        return (struct slot_id_option){};
    return row->parent;
}

// session.rs:1313-1318
bool core_turn_is_rtl(const struct core_turn *self, struct slot_id id) {
    const struct computed_style *style = layout_seam_style(&self->session->layout, id);
    return style && style->direction == VALUE_DIRECTION_RTL;
}

// session.rs:1319-1334
bool core_turn_layout_fills_root(const struct core_turn *self, struct slot_id id) {
    const struct layout_row *row = nullptr;
    struct core_fault ignored = {};
    if (!layout_seam_row(&self->session->layout, id, &row, &ignored))
        return false;
    if (!row->parent.some)
        return true;
    if (row->prev.some || row->next.some)
        return false;
    const struct layout_row *parent = nullptr;
    if (!layout_seam_row(&self->session->layout, row->parent.value, &parent, &ignored))
        return false;
    return !parent->parent.some;
}

static bool layout_rect_stage(void *context, struct core_session *s, struct layout_seam_rect *out,
                              struct core_fault *error) {
    const struct slot_id *id = context;
    TRY(core_session_flush_layout(s, error));
    struct layout_output_option output = layout_seam_output(&s->layout, *id);
    if (!output.some) {
        *error = (struct core_fault){CORE_FAULT_STALE_SLOT};
        return false;
    }
    *out = output.value.rect;
    return true;
}

// session.rs:1336-1344
bool core_turn_layout_rect(struct core_turn *self, struct slot_id id, struct layout_seam_rect *out,
                           struct core_fault *error) {
    return core_turn_guarded_layout_seam_rect(self, layout_rect_stage, &id, out, error);
}

struct constrain_root_call {
    struct slot_id id;
    struct constraints space;
};

static bool constrain_root_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct constrain_root_call *call = context;
    struct constraints space = {};
    TRY(constraints_validate(call->space, &space, error));
    const struct layout_row *row = nullptr;
    TRY(layout_seam_row(&s->layout, call->id, &row, error));
    if (row->parent.some) {
        *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    if (!constraints_equal(row->space, space)) {
        struct layout_row *edited = nullptr;
        TRY(layout_seam_edit(&s->layout, call->id, &s->scratch.journal, &edited, error));
        edited->space = space;
        struct layout_driver *driver = s->layout_links.driver;
        if (driver)
            TRY(driver->constrain_root(driver->self, call->id, space, error));
        s->layout.needs_flush = true;
    }
    return true;
}

// session.rs:1345-1361
bool core_turn_constrain_root(struct core_turn *self, struct slot_id id, struct constraints space,
                              struct core_fault *error) {
    struct constrain_root_call call = {id, space};
    return core_turn_stage_unit(self, constrain_root_stage, &call, error);
}
