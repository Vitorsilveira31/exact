// engine/core-layout/src/inline.rs
#include "core-layout.h"

LIST(inline_lang_list, struct lang);

static struct font_instance inline_face_font_id(struct text_face face, float size);
static struct layout_unit_option inline_px_unit(float px);
static struct style_text_style inline_run_text_style(const struct style_text_style *base,
                                                     const struct owned_text_run *run, struct lang lang);
static void core_layout_driver_set_transformed_text(struct layout_job *job, struct node_key key,
                                                    struct slice text, uint8_t transform);

// The open layout job behind the driver, as the job's own methods take it.
static struct layout_job *inline_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

// inline.rs:187-203
// Map a core `TextFace` (`family`, `slant`) onto a portable `FontId`: default sans upright stays
// `FontId(0)` so existing callers pay zero overhead, built-in serif/monospace/rounded/italic map
// onto `FontId::generic(...)`, and custom plan font stacks (`family >= 8`) map onto
// `FontId::custom_stack(...)`.
static struct font_instance inline_face_font_id(struct text_face face, float size) {
    bool italic = face.slant != 0;
    if (face.family >= 8)
        return font_instance_at_size(font_instance_custom_stack(face.family, italic), size);
    uint8_t family = 0;
    switch (face.family) {
    case 3:
    case 4:
        family = 1; // ui-serif / serif
        break;
    case 5:
    case 6:
        family = 2; // ui-monospace / monospace
        break;
    case 7:
        family = 3; // ui-rounded
        break;
    default:
        family = 0; // system-ui / sans-serif
        break;
    }
    if (family == 0 && !italic)
        return font_instance_at_size(shaper_font_id(0), size);
    return font_instance_at_size(font_instance_generic(family, italic), size);
}

// inline.rs:206-208
static struct layout_unit_option inline_px_unit(float px) {
    struct layout_unit value;
    enum unit_diagnostic error;
    if (!layout_unit_saturating_from_f64((double)px, ROUNDING_NEAREST_AWAY, &value, &error))
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, value};
}

// inline.rs:210-218
enum style_white_space inline_white_space(uint8_t code) {
    switch (code) {
    case 1:
        return STYLE_WHITE_SPACE_PRE_WRAP;
    case 2:
        return STYLE_WHITE_SPACE_NOWRAP;
    case 3:
        return STYLE_WHITE_SPACE_PRE_LINE;
    case 4:
        return STYLE_WHITE_SPACE_PRE;
    default:
        return STYLE_WHITE_SPACE_NORMAL;
    }
}

// inline.rs:220-223
struct layout_unit inline_letter_spacing(float px) {
    if (!isfinite(px))
        return LAYOUT_UNIT_ZERO;
    struct layout_unit_option unit = inline_px_unit(px);
    return unit.some ? unit.value : LAYOUT_UNIT_ZERO;
}

// inline.rs:225-231
enum style_overflow_wrap inline_overflow_wrap(uint8_t code) {
    switch (code) {
    case 1:
        return STYLE_OVERFLOW_WRAP_BREAK_WORD;
    case 2:
        return STYLE_OVERFLOW_WRAP_ANYWHERE;
    default:
        return STYLE_OVERFLOW_WRAP_NORMAL;
    }
}

// inline.rs:234-278
struct style_text_style inline_text_style(enum layout_kind kind, const struct computed_style *style,
                                          struct lang lang) {
    float size = font_size_points(points_font_size(kind, style));
    uint16_t weight = 400;
    if (style->text.weight)
        weight = style->text.weight;
    else if (style->text.start.weight)
        weight = style->text.start.weight;
    enum style_text_align text_align = STYLE_TEXT_ALIGN_START;
    switch (style->text.alignment) {
    case 1:
        text_align = STYLE_TEXT_ALIGN_LEFT;
        break;
    case 2:
        text_align = STYLE_TEXT_ALIGN_CENTER;
        break;
    case 3:
        text_align = STYLE_TEXT_ALIGN_RIGHT;
        break;
    case 4:
        text_align = STYLE_TEXT_ALIGN_JUSTIFY;
        break;
    case 6:
        text_align = STYLE_TEXT_ALIGN_END;
        break;
    default:
        break;
    }
    struct typography_rows typo = computed_style_typography(style);
    enum style_white_space white_space = inline_white_space(typo.whitespace);
    struct f32_option height = font_start_line_height(style->text.start, size);
    struct layout_unit_option line_height = {};
    if (height.some && isfinite(height.value) && height.value > 0.0f)
        line_height = inline_px_unit(height.value);
    enum text_wrap text_wrap = typo.text_wrap_style == 1 ? TEXT_WRAP_BALANCE : TEXT_WRAP_WRAP;
    struct style_text_style out = style_text_style_default();
    out.font = (struct style_font_style){
        .font = inline_face_font_id(style->text.face, size),
        .size = size,
        .weight = weight,
        .features = {},
    };
    out.white_space = white_space;
    out.text_wrap = text_wrap;
    out.overflow_wrap = inline_overflow_wrap(typo.overflow_wrap);
    out.text_align = text_align;
    out.letter_spacing = inline_letter_spacing(bits_float(typo.spacing));
    out.line_height = line_height;
    out.lang = lang;
    return out;
}

// inline.rs:282-307
// Build a `TextStyle` for one styled span inside a multi-run Tier-2 paragraph. The core has given
// the run what it inherits, so an unset property here is its initial value.
static struct style_text_style inline_run_text_style(const struct style_text_style *base,
                                                     const struct owned_text_run *run, struct lang lang) {
    float size = run->size;
    struct font_instance font = font_instance_at_size(base->font.font, size);
    if (run->face.family != 0 || run->face.slant != 0)
        font = inline_face_font_id(run->face, size);
    struct layout_unit_option line_height = {};
    if (run->leading.some && isfinite(run->leading.value) && run->leading.value > 0.0f)
        line_height = inline_px_unit(run->leading.value);
    struct style_text_style out = style_text_style_clone(base);
    out.font = (struct style_font_style){
        .font = font,
        .size = size,
        .weight = run->weight,
        .features = base->font.features,
    };
    out.white_space = inline_white_space(run->whitespace);
    out.overflow_wrap = inline_overflow_wrap(run->overflow_wrap);
    out.letter_spacing = inline_letter_spacing(run->letter_spacing);
    out.line_height = line_height;
    out.lang = lang;
    return out;
}

// inline.rs:504-512
struct lang core_layout_driver_language(struct core_layout_driver *self, struct language language) {
    struct inline_state *inline_ = self->inline_;
    if (!inline_ || !LANGUAGE_TEXT_LANGUAGE)
        return (struct lang){};
    struct text_language tagged = text_language_from_bytes(language_bytes(language));
    struct shaper *shaper = inline_->shaper;
    return shaper->language(shaper->self, text_language_tag(tagged));
}

// inline.rs:514-529
bool core_layout_driver_is_tier2_text(struct core_layout_driver *self, enum layout_kind kind,
                                      const struct computed_style *style) {
    if (!self->inline_)
        return false;
    // The measured leaf shrinks a text to its box, and the host draws it.
    if (!(kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT) || computed_style_text_fit(style).some)
        return false;
    if (EXACT_TIER2_TEXT && self->inline_->native_hyphens.some) {
        struct value_style_value_option hyphens = computed_style_extension(style, STYLE_PROP_ID_HYPHENS);
        if (hyphens.some && hyphens.value.kind == VALUE_STYLE_VALUE_KEYWORD
            && hyphens.value.keyword == self->inline_->native_hyphens.value)
            return false;
    }
    // The host's paragraph opens the lines of a font.
    if (EXACT_TIER2_TEXT) {
        struct f32_option height = font_start_line_height(style->text.start, 1.0f);
        if (height.some && height.value < 0.0f)
            return false;
    }
    return true;
}

// inline.rs:533-550
// A style change can move a live paragraph between the two solvers.
// Remove the old inputs before installing the new ones in the same turn.
bool core_layout_driver_switch_paragraph(struct core_layout_driver *self, struct slot_id id,
                                         struct node_key key, enum layout_kind kind,
                                         const struct computed_style *style, struct core_fault *error) {
    if (core_layout_driver_is_tier2_text(self, kind, style)) {
        layout_job_txn_set_leaf(inline_job(self), key, nullptr);
        struct node_meta *meta =
            layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)));
        meta->leaf_stale = false;
        TRY(core_layout_driver_sync_slot_inline_text(self, id, error));
    } else {
        core_layout_driver_clear_inline_on_kind(self, id, key, kind, style);
        core_layout_driver_refresh_leaf(self, id, key);
    }
    return true;
}

// inline.rs:552-554
bool core_layout_driver_uses_measured_leaf(struct core_layout_driver *self, enum layout_kind kind,
                                           const struct computed_style *style) {
    return !core_layout_driver_is_tier2_text(self, kind, style) && core_layout_driver_is_measured_leaf(kind);
}

// inline.rs:556-561
static void core_layout_driver_set_transformed_text(struct layout_job *job, struct node_key key,
                                                    struct slice text, uint8_t transform) {
    struct slice wanted = typography_apply_text_transform(text, transform);
    if (!slice_equal(simple_tree_text(layout_job_tree(job), key), wanted))
        layout_job_txn_set_text(job, key, wanted);
}

// inline.rs:563-586
void core_layout_driver_sync_inline_text(struct core_layout_driver *self, struct node_key key,
                                         enum layout_kind kind, const struct computed_style *style,
                                         const struct driver_text *text) {
    if (!core_layout_driver_is_tier2_text(self, kind, style))
        return;
    struct layout_job *job = inline_job(self);
    struct typography_rows typo = computed_style_typography(style);
    if (kind == LAYOUT_KIND_TEXT) {
        struct lang lang = core_layout_driver_language(self, typo.language);
        layout_job_txn_set_text_style(job, key, inline_text_style(kind, style, lang));
        layout_job_txn_set_paragraph_limit(job, key, (struct u32_option){typo.clamp != 0, typo.clamp});
        core_layout_driver_set_transformed_text(job, key, driver_text_deref(text),
                                                computed_style_text_transform(style));
    } else {
        layout_job_txn_set_paragraph_limit(job, key, (struct u32_option){});
        if (simple_tree_text(layout_job_tree(job), key).length)
            layout_job_txn_set_text(job, key, (struct slice){});
    }
}

// inline.rs:588-607
bool core_layout_driver_sync_slot_inline_text(struct core_layout_driver *self, struct slot_id id,
                                              struct core_fault *error) {
    const struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta)
        return true;
    if (meta->is_caption || !core_layout_driver_is_tier2_text(self, meta->kind, meta->style))
        return true;
    if (!meta->key.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct node_key key = meta->key.value;
    enum layout_kind kind = meta->kind;
    const struct computed_style *style = SHARE(meta->style);
    struct driver_text text = driver_text_clone(&meta->text);
    bool has_children = self->inline_ && slot_id_node_key_list_map_has(self->inline_->run_children, id);
    if (slot_id_owned_text_run_list_map_has(self->text_runs, id) || has_children)
        core_layout_driver_sync_inline_text_runs(self, id, key, kind, style, &text);
    else
        core_layout_driver_sync_inline_text(self, key, kind, style, &text);
    return true;
}

// inline.rs:609-634
void core_layout_driver_sync_inline_style(struct core_layout_driver *self, struct slot_id id,
                                          struct node_key key, enum layout_kind kind,
                                          const struct computed_style *style) {
    if (!core_layout_driver_is_tier2_text(self, kind, style))
        return;
    struct layout_job *job = inline_job(self);
    struct typography_rows typo = computed_style_typography(style);
    struct style_text_style base_ts =
        inline_text_style(kind, style, core_layout_driver_language(self, typo.language));
    layout_job_txn_set_paragraph_limit(job, key, (struct u32_option){typo.clamp != 0, typo.clamp});
    struct owned_text_run_list *runs = slot_id_owned_text_run_list_map_get(self->text_runs, id);
    struct node_key_list *children =
        self->inline_ ? slot_id_node_key_list_map_get(self->inline_->run_children, id) : nullptr;
    if (runs && children) {
        uint32_t count = runs->count < children->count ? runs->count : children->count;
        for (uint32_t i = 0; i < count; i++) {
            struct lang lang = core_layout_driver_language(self, runs->at[i].language);
            layout_job_txn_set_text_style(job, children->at[i],
                                          inline_run_text_style(&base_ts, &runs->at[i], lang));
        }
    }
    layout_job_txn_set_text_style(job, key, base_ts);
}

// inline.rs:639-697
// Synchronizes synthetic `Display::Inline` child nodes for multi-run Tier-2
// styled spans (`set_text_runs`), reusing `layout/block`'s full CSS inline
// formatting context with transactional rollback (`P11`).
void core_layout_driver_sync_inline_text_runs(struct core_layout_driver *self, struct slot_id id,
                                              struct node_key key, enum layout_kind kind,
                                              const struct computed_style *style,
                                              const struct driver_text *fallback_text) {
    if (!core_layout_driver_is_tier2_text(self, kind, style))
        return;
    struct layout_job *job = inline_job(self);
    struct typography_rows typo = computed_style_typography(style);
    struct style_text_style base_ts =
        inline_text_style(kind, style, core_layout_driver_language(self, typo.language));
    layout_job_txn_set_text_style(job, key, style_text_style_clone(&base_ts));
    layout_job_txn_set_paragraph_limit(job, key, (struct u32_option){typo.clamp != 0, typo.clamp});
    struct owned_text_run_list *runs = slot_id_owned_text_run_list_map_get(self->text_runs, id);
    if (!runs || !runs->count) {
        core_layout_driver_clear_inline_run_children(self, id);
        if (kind == LAYOUT_KIND_TEXT)
            core_layout_driver_set_transformed_text(job, key, driver_text_deref(fallback_text),
                                                    computed_style_text_transform(style));
        else if (simple_tree_text(layout_job_tree(job), key).length)
            layout_job_txn_set_text(job, key, (struct slice){});
        return;
    }
    if (simple_tree_text(layout_job_tree(job), key).length)
        layout_job_txn_set_text(job, key, (struct slice){});
    struct inline_lang_list langs = {};
    for (uint32_t i = 0; i < runs->count; i++)
        PUSH(&langs, core_layout_driver_language(self, runs->at[i].language));
    struct inline_state *inline_ = self->inline_;
    struct node_key_list *previous = slot_id_node_key_list_map_get(inline_->run_children, id);
    if (self->txn_active && (previous ? previous->count : 0) != runs->count) {
        struct node_key_list_option old = {};
        if (previous)
            old = (struct node_key_list_option){true, node_key_list_clone(*previous)};
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_RUN_CHILDREN, .run_children = {id, old}});
    }
    struct node_key_list *children = slot_id_node_key_list_map_entry(&inline_->run_children, id, nullptr);
    while (children->count > runs->count) {
        struct node_key child = *POP(children);
        layout_job_txn_remove_begin(job, child);
        while (!layout_job_txn_remove_step(job)) {
        }
    }
    while (children->count < runs->count)
        PUSH(children, layout_job_txn_insert_shared(job, (struct node_key_option){true, key},
                                                    SHARE(inline_->inline_box)));
    for (uint32_t i = 0; i < runs->count; i++) {
        layout_job_txn_set_text_style(job, children->at[i],
                                      inline_run_text_style(&base_ts, &runs->at[i], langs.at[i]));
        if (!slice_equal(simple_tree_text(layout_job_tree(job), children->at[i]), runs->at[i].text))
            layout_job_txn_set_text(job, children->at[i], runs->at[i].text);
    }
}

// inline.rs:699-718
void core_layout_driver_record_inline_lines(struct core_layout_driver *self, struct slot_id slot,
                                            struct lines_id_option lines) {
    struct inline_state *inline_ = self->inline_;
    if (!inline_)
        return;
    if (!lines.some && inline_->lines.count == 0)
        return;
    struct lines_id *found = slot_id_lines_id_map_get(inline_->lines, slot);
    struct lines_id_option prev = found ? (struct lines_id_option){true, *found} : (struct lines_id_option){};
    if (lines_id_option_equal(prev, lines))
        return;
    if (self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){DRIVER_UNDO_INLINE_LINES, .inline_lines = {slot, prev}});
    if (lines.some)
        slot_id_lines_id_map_put(&inline_->lines, slot, lines.value);
    else
        slot_id_lines_id_map_remove(&inline_->lines, slot, nullptr);
}

// inline.rs:720-722
void core_layout_driver_clear_inline_lines(struct core_layout_driver *self, struct slot_id slot) {
    core_layout_driver_record_inline_lines(self, slot, (struct lines_id_option){});
}

// inline.rs:724-739
void core_layout_driver_clear_inline_run_children(struct core_layout_driver *self, struct slot_id slot) {
    struct inline_state *inline_ = self->inline_;
    if (!inline_)
        return;
    struct node_key_list old_children = {};
    if (!slot_id_node_key_list_map_remove(&inline_->run_children, slot, &old_children))
        return;
    struct layout_job *job = inline_job(self);
    EACH (child, old_children) {
        layout_job_txn_remove_begin(job, *child);
        while (!layout_job_txn_remove_step(job)) {
        }
    }
    if (self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_RUN_CHILDREN,
                                                        .run_children = {slot, {true, old_children}}});
}

// inline.rs:741-761
void core_layout_driver_clear_inline_on_kind(struct core_layout_driver *self, struct slot_id id,
                                             struct node_key key, enum layout_kind kind,
                                             const struct computed_style *style) {
    if (kind != LAYOUT_KIND_TEXT && kind != LAYOUT_KIND_ABSENT_TEXT)
        core_layout_driver_clear_text_runs(self, id);
    if (!core_layout_driver_is_tier2_text(self, kind, style)) {
        core_layout_driver_clear_inline_lines(self, id);
        core_layout_driver_clear_inline_run_children(self, id);
        if (self->inline_) {
            struct layout_job *job = inline_job(self);
            layout_job_txn_set_paragraph_limit(job, key, (struct u32_option){});
            if (simple_tree_text(layout_job_tree(job), key).length)
                layout_job_txn_set_text(job, key, (struct slice){});
        }
    }
}

// inline.rs:763-767
struct env_revision core_layout_driver_inline_env_revision(struct core_layout_driver *self) {
    return (struct env_revision){self->inline_ ? self->inline_->env_revision : 0};
}

// inline.rs:769-773
void core_layout_driver_set_inline_env_revision(struct core_layout_driver *self, uint64_t rev) {
    if (self->inline_)
        self->inline_->env_revision = rev;
}
