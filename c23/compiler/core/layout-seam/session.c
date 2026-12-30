// engine/core/src/layout_seam/session.rs
#include "../core.h"

static uint64_t session_style_val_hash(struct value_style_value v);

static void session_style_mix(uint64_t *h, uint64_t v) {
    *h ^= v;
    *h *= 0x100000001b3u;
}

// session.rs:8-27
static uint64_t session_style_val_hash(struct value_style_value v) {
    switch (v.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        return 1u | ((uint64_t)(uint32_t)v.length << 8);
    case VALUE_STYLE_VALUE_PERCENT:
        return 2u | ((uint64_t)(uint32_t)v.percent << 8);
    case VALUE_STYLE_VALUE_AUTO:
        return 3;
    case VALUE_STYLE_VALUE_POINTS:
        return 4u | ((uint64_t)v.points << 8);
    case VALUE_STYLE_VALUE_FACTOR:
        return 5u | ((uint64_t)v.factor << 8);
    case VALUE_STYLE_VALUE_KEYWORD:
        return 6u | ((uint64_t)v.keyword << 8);
    case VALUE_STYLE_VALUE_COLOR:
        return 7u | ((uint64_t)v.color << 8);
    case VALUE_STYLE_VALUE_CALC:
        return 8u
               | (((uint64_t)(uint32_t)v.calc.length << 8) ^ ((uint64_t)(uint32_t)v.calc.basis_points << 32));
    case VALUE_STYLE_VALUE_EM:
        return 9u | ((uint64_t)v.em << 8);
    case VALUE_STYLE_VALUE_REM:
        return 10u | ((uint64_t)v.rem << 8);
    case VALUE_STYLE_VALUE_INSET:
        return 11u | ((uint64_t)v.inset.edge << 8) | ((uint64_t)(uint32_t)v.inset.adjustment << 16);
    default:
        return 15;
    }
}

// session.rs:30-80
uint64_t session_style_hash(const struct computed_style *s) {
    uint64_t h = 0xcbf29ce484222325u;
    uint64_t flags = (uint64_t)(uint8_t)s->display | ((uint64_t)(uint8_t)s->flex_direction << 4)
                     | ((uint64_t)(uint8_t)s->align << 8) | ((uint64_t)(uint8_t)s->direction << 12)
                     | ((uint64_t)s->position << 16) | ((uint64_t)s->appearance << 24)
                     | ((uint64_t)s->relative << 32) | ((uint64_t)s->border_box << 33)
                     | ((uint64_t)s->named << 34) | ((uint64_t)s->inherits << 40);
    session_style_mix(&h, flags);
    session_style_mix(&h, (uint64_t)s->color | ((uint64_t)s->dark << 32));
    session_style_mix(&h, (uint64_t)(uint32_t)s->font_size | ((uint64_t)s->text.weight << 32)
                              | ((uint64_t)text_presentation_flags(s->text) << 48)
                              | ((uint64_t)s->text.alignment << 56));
    session_style_mix(&h, (uint64_t)s->grow_bits | ((uint64_t)s->shrink_bits << 32));
    uint32_t border_style = 0;
    memcpy(&border_style, s->border_style.at, sizeof border_style);
    session_style_mix(&h, (uint64_t)s->justify | ((uint64_t)s->overflow.at[0] << 16)
                              | ((uint64_t)s->overflow.at[1] << 32) | ((uint64_t)border_style << 48));
    session_style_mix(&h, session_style_val_hash(s->width));
    session_style_mix(&h, session_style_val_hash(s->height));
    session_style_mix(&h, session_style_val_hash(s->padding.at[0]));
    session_style_mix(&h, session_style_val_hash(s->margin.at[0]));
    session_style_mix(&h, session_style_val_hash(s->gap.at[0]));
    // Often all that tells one placed row from another.
    if (REFRESHES)
        for (uint32_t i = 0; i < 4; i++)
            session_style_mix(&h, session_style_val_hash(s->insets.at[i]));
    session_style_mix(&h, (uint64_t)s->border_width.at[0] ^ ((uint64_t)s->border_width.at[2] << 32));
    return h;
}

// session.rs:90-101
bool stored_style_new(struct computed_style style, struct computed_style *retained, struct stored_style *out,
                      struct core_fault *error) {
    (void)error;
    if (retained && computed_style_equal(retained, &style)) {
        *out = (struct stored_style){.kind = STORED_STYLE_DRIVER, .driver = retained};
        return true;
    }
    struct computed_style_list local = {};
    PUSH(&local, style);
    *out = (struct stored_style){.kind = STORED_STYLE_LOCAL, .local = local};
    return true;
}

// session.rs:103-108
const struct computed_style *stored_style_get(const struct stored_style *self) {
    if (self->kind == STORED_STYLE_LOCAL)
        return &self->local.at[0];
    return self->driver;
}

// session.rs:113-130
bool layout_row_try_copy(const struct layout_row *self, struct layout_row *out, struct core_fault *error) {
    *out = *self;
    out->text = scene_delta_text_clone(&self->text);
    out->site = style_site_clone(&self->site);
    if (!selector_state_try_copy(&self->state, &out->state, error))
        return false;
    out->style = layout_seam_shared_clone(&self->style);
    if (!subscribers_try_copy(&self->subscribers, &out->subscribers, error))
        return false;
    if (!inline_style_try_copy(&self->inline_, &out->inline_, error))
        return false;
    out->interior = nullptr;
    if (self->interior)
        out->interior = BOX(*self->interior);
#if EXACT_INLINE_ATOMS
    out->atoms = self->atoms ? SHARE(self->atoms) : nullptr;
#endif
    return true;
}

// session.rs:143-149
struct inline_changes inline_changes_merge(struct inline_changes self, struct inline_changes next) {
    if (self.kind == INLINE_CHANGES_CLEAN)
        return next;
    if (next.kind == INLINE_CHANGES_CLEAN)
        return self;
    if (self.kind == INLINE_CHANGES_OFFSETS && next.kind == INLINE_CHANGES_OFFSETS)
        return (struct inline_changes){.kind = INLINE_CHANGES_OFFSETS,
                                       .offsets = (uint8_t)(self.offsets | next.offsets)};
    return (struct inline_changes){.kind = INLINE_CHANGES_CASCADE};
}

// session.rs:153-192
bool layout_seam_shifted(struct layout_seam *self, struct slot_id id, uint8_t mask,
                         struct txn_journal *journal, struct layout_driver *driver,
                         struct core_fault *error) {
    const struct layout_row *row;
    if (!layout_seam_row(self, id, &row, error))
        return false;
    struct computed_style style = computed_style_clone(layout_seam_shared_get(&row->style));
    const struct style_prop_id properties[4] = {STYLE_PROP_ID_TOP, STYLE_PROP_ID_RIGHT, STYLE_PROP_ID_BOTTOM,
                                                STYLE_PROP_ID_LEFT};
    for (uint32_t index = 0; index < 4; index++) {
        if ((mask & (1u << index)) != 0) {
            struct style_operand_option operand = inline_style_get(&row->inline_, properties[index]);
            if (!operand.some || operand.value.kind != STYLE_OPERAND_VALUE) {
                *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
                return false;
            }
            if (!computed_style_apply(&style, properties[index], operand.value.value, 0.f, error))
                return false;
        }
    }
    if (value_style_value_x4_equal(&style.insets, &layout_seam_shared_get(&row->style)->insets))
        return true;
    // These four lengths neither inherit nor feed another property.
    // Store the new style on the box and leave its subscribers alone.
    layout_seam_clear_mount_memo(self);
    struct computed_style *retained = nullptr;
    if (driver && !driver->set_and_retain_style(driver->self, id, &style, &retained, error))
        return false;
    struct stored_style stored = {};
    if (!stored_style_new(style, retained, &stored, error))
        return false;
    struct layout_seam_shared ready = {.value = BOX(stored)};
    struct layout_row *edited;
    if (!layout_seam_edit(self, id, journal, &edited, error))
        return false;
    edited->style = ready;
    self->needs_flush = true;
    return layout_seam_sync_paragraph_runs(self, id, (struct slot_id_option){}, journal, driver, error);
}

// session.rs:195-218
void layout_seam_share_inline_style(struct layout_seam *self, struct slot_id id, struct slot_id peer) {
    if (slot_id_equal(id, peer) || id.slot == peer.slot)
        return;
    const struct layout_row *a = paged_column_layout_row_get(&self->rows, id);
    const struct layout_row *b = paged_column_layout_row_get(&self->rows, peer);
    bool equal =
        a && b && !inline_style_is_empty(&a->inline_) && inline_style_equal(&a->inline_, &b->inline_);
    if (!equal)
        return;
    struct u32_layout_row_pair_option *peer_entry =
        core_slot_pages_u32_layout_row_pair_option_get_mut(&self->rows.rows, peer.slot);
    if (!peer_entry || !peer_entry->some)
        return;
    struct inline_style peer_inline = TAKE(&peer_entry->value.second.inline_);
    struct u32_layout_row_pair_option *id_entry =
        core_slot_pages_u32_layout_row_pair_option_get_mut(&self->rows.rows, id.slot);
    if (id_entry && id_entry->some)
        inline_style_share_with(&id_entry->value.second.inline_, &peer_inline);
    peer_entry->value.second.inline_ = peer_inline;
}

// session.rs:222-235
struct layout_seam_shared_option layout_seam_matching_style(const struct layout_seam *self, struct slot_id id,
                                                            struct slot_id peer) {
    if (slot_id_equal(id, peer))
        return (struct layout_seam_shared_option){};
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row)
        return (struct layout_seam_shared_option){};
    return layout_seam_peer_style(self, peer, row->parent, row->kind, &row->site, &row->state, &row->inline_);
}

// session.rs:237-262
struct layout_seam_shared_option layout_seam_peer_style(const struct layout_seam *self, struct slot_id peer,
                                                        struct slot_id_option parent, enum layout_kind kind,
                                                        const struct style_site *site,
                                                        const struct selector_state *state,
                                                        const struct inline_style *inline_) {
    const struct layout_row *other = paged_column_layout_row_get(&self->rows, peer);
    if (!other)
        return (struct layout_seam_shared_option){};
    if (kind != other->kind || style_site_ptr_key(site) != style_site_ptr_key(&other->site)
        || (!selector_state_equal(state, &other->state) && style_site_reads_state(site))
        || !inline_style_equal(inline_, &other->inline_))
        return (struct layout_seam_shared_option){};
    if (!slot_id_option_equal(parent, other->parent)) {
        if (!parent.some)
            return (struct layout_seam_shared_option){};
        const struct layout_row *parent_row = paged_column_layout_row_get(&self->rows, parent.value);
        if (!parent_row)
            return (struct layout_seam_shared_option){};
        if (!other->parent.some)
            return (struct layout_seam_shared_option){};
        const struct layout_row *previous = paged_column_layout_row_get(&self->rows, other->parent.value);
        if (!previous)
            return (struct layout_seam_shared_option){};
        if (parent_row->style.value != previous->style.value)
            return (struct layout_seam_shared_option){};
    }
    return (struct layout_seam_shared_option){true, layout_seam_shared_clone(&other->style)};
}

#if EXACT_BUTTON_METRICS
// session.rs:317-319
struct button_metrics *text_source_buttons(const struct text_source *self) {
    return self->buttons;
}
#endif

#if EXACT_APPLE
// session.rs:323-328
float text_source_pixels(const struct text_source *self) {
    if (self->host && self->host->kind == HOST_TEXT_PLATFORM && self->host->platform.values)
        return *self->host->platform.values;
    return 1.f;
}
#endif

// session.rs:331-333
bool text_source_uses_default_grid(const struct text_source *self) {
    return self->host == nullptr;
}

// session.rs:336-338
bool text_source_uses_custom_measurer(const struct text_source *self) {
    return self->host && self->host->kind == HOST_TEXT_CUSTOM;
}

// session.rs:344-350
struct text_measurer *text_source_deref(const struct text_source *self) {
    if (!self->host)
        return BOX(grid_layout_seam_monospace_as_text_measurer(&MONOSPACE));
    if (self->host->kind == HOST_TEXT_CUSTOM)
        return self->host->custom;
    return BOX(platform_text_as_text_measurer(&self->host->platform.name));
}

// session.rs:363-371
void layout_links_poll_retired(struct layout_links *self) {
    if (self->retiring && layout_links_poll_queue(self->retiring))
        self->retiring = nullptr;
}

// session.rs:373-378
bool layout_links_poll_queue(struct pending_step_list *owners) {
    struct pending_step *front = FIRST(*owners);
    if (front && front->call(front->context))
        (void)POP_FRONT(owners);
    return owners->count == 0;
}

// session.rs:418-444
struct session_inputs session_inputs_from_u64(uint64_t id) {
    return (struct session_inputs){.id = id, .body = body_font_default()};
}

// session.rs:447-452
struct session_inputs_option session_inputs_with_column(uint64_t id, size_t index) {
    struct font_column_option column = font_column_from_index(index);
    if (!column.some)
        return (struct session_inputs_option){};
    struct session_inputs inputs = session_inputs_from_u64(id);
    inputs.column = column.value;
    return (struct session_inputs_option){true, inputs};
}

// session.rs:457-490
struct core_session session_inputs_with_links(struct session_inputs self,
                                              struct border_paint (*borders)(const struct computed_style *),
                                              const struct named_named *styles) {
    struct core_session result = core_session_unlinked(self.id);
    layout_seam_link(&result.layout, self.column, styles);
    result.layout.body = self.body;
#if EXACT_MARKDOWN_RUNS
    result.layout.markdown_runs = self.markdown_runs;
    result.layout.markdown_runs_context = self.markdown_runs_context;
#endif
    result.layout.border_grid = self.border_grid;
    struct host_text *host = nullptr;
    if (self.measure)
#if EXACT_APPLE
        host = BOX((struct host_text){
            .kind = HOST_TEXT_PLATFORM,
            .platform = {.name = {self.measure, self.measure_context}, .values = self.pixels}});
#else
        host = BOX((struct host_text){.kind = HOST_TEXT_PLATFORM,
                                      .platform = {.name = {self.measure, self.measure_context}}});
#endif
#if EXACT_SWITCH_CONTROL
    struct i32_x2 switch_size = {};
    if (self.switch_size.some)
        switch_size = self.switch_size.value;
#endif
    result.layout_links.text =
#if EXACT_BUTTON_METRICS && EXACT_SWITCH_CONTROL && !(EXACT_HOST_APPKIT && EXACT_SELECT_CONTROL)
        (struct text_source){.host = host, .buttons = self.buttons, .switch_size = switch_size};
#else
        (struct text_source){
            .host = host,
#if EXACT_BUTTON_METRICS
            .buttons = self.buttons,
#endif
#if EXACT_SWITCH_CONTROL
            .switch_size = switch_size,
#endif
#if EXACT_HOST_APPKIT && EXACT_SELECT_CONTROL
            .popup_font = self.body,
#endif
        };
#endif
    result.layout_links.borders = borders;
    result.layout.native_button_sizing = self.native_button_sizing;
    core_session_set_layout_factory(&result, self.driver);
    return result;
}

// session.rs:495-497
void core_session_link_modes(struct core_session *self, struct modes modes) {
    self->layout.modes->modes = modes;
}

// session.rs:499-501
const struct modes *core_session_modes(const struct core_session *self) {
    return &self->layout.modes->modes;
}

// session.rs:504-510
void core_session_link_body_paint(struct core_session *self,
                                  bool (*reads)(void *context, uint32_t, struct u32_option), void *context) {
    if (!self->layout.named)
        self->layout.named = BODY_READERS->hold(BODY_READERS);
    struct named_held *held = self->layout.named;
    held->paint = reads;
    held->paint_context = context;
}

// session.rs:513-517
void core_session_clear_body_paint(struct core_session *self) {
    if (self->layout.named)
        self->layout.named->paint = nullptr;
}
