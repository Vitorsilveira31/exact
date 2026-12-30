// engine/core/src/layout_seam/insets.rs
#include "../core.h"

static bool insets_update_font_viewport(struct insets *self, struct f32_x2 viewport, struct txn_journal *j,
                                        bool *out, struct core_fault *error);
static uint8_t layout_seam_diff_edges(struct i32_x4 a, struct i32_x4 b);
static bool layout_seam_apply_env(struct layout_seam *self, struct slot_id_list readers,
                                  struct txn_journal *j, struct layout_driver *driver,
                                  struct core_fault *error);

static int slot_id_list_order(const void *a, const void *b) {
    return slot_id_compare(*(const struct slot_id *)a, *(const struct slot_id *)b);
}

// The safe area in points, from its 1/64 point units.
static struct f32_x4 insets_safe_area(struct i32_x4 values) {
    struct f32_x4 out = {};
    for (int i = 0; i < 4; i++)
        out.at[i] = (float)values.at[i] / 64.0f;
    return out;
}

// The insets of a layout seam that has been linked; the Rust expects them to exist.
static struct insets *linked_insets(struct layout_seam *self) {
    if (!self->insets)
        UNREACHABLE("linked safe-area state");
    return self->insets;
}

// insets.rs:46-60
bool subscribed_mark(struct subscribed *self, struct slot_id id, const struct computed_style *before,
                     const struct computed_style *after, struct txn_journal *j, struct core_fault *error) {
    uint8_t was = before ? computed_style_inset_readers(before) : 0;
    uint8_t now = after ? computed_style_inset_readers(after) : 0;
    if (was != now) {
        TRY(txn_journal_before_inset_reader(j, id, now, was, error));
        subscribed_restore(self, id, was, now);
    }
    return true;
}

// insets.rs:62-75
void subscribed_restore(struct subscribed *self, struct slot_id id, uint8_t before, uint8_t after) {
    for (uint32_t edge = 0; edge < 6; edge++) {
        uint8_t bit = 1 << edge;
        struct slot_id_set *readers = &self->value.at[edge];
        bool was = (before & bit) != 0, now = (after & bit) != 0;
        if (!was && now)
            slot_id_set_add(readers, id);
        else if (was && !now)
            slot_id_set_remove(readers, id);
    }
}

// insets.rs:77-99
bool subscribed_reading(const struct subscribed *self, uint8_t edges, struct slot_id_list *out,
                        struct core_fault *error) {
    // The Rust reserves the result first (`try_reserve_exact`); an allocation here is never refused.
    (void)error;
    uint32_t count = 0, total = 0;
    for (uint32_t edge = 0; edge < 6; edge++) {
        if ((edges & (1 << edge)) && self->value.at[edge].count) {
            count++;
            total += self->value.at[edge].count;
        }
    }
    *out = (struct slot_id_list){};
    if (!total)
        return true;
    for (uint32_t edge = 0; edge < 6; edge++) {
        if (edges & (1 << edge)) {
            EACH (id, self->value.at[edge])
                PUSH(out, *id);
        }
    }
    if (count > 1) {
        SORT(out, slot_id_list_order);
        DEDUP(out, slot_id_list_order);
    }
    return true;
}

// insets.rs:103-111
struct font_calculation_option insets_font(const struct insets *self, struct u32_f64_pair arg1, float root,
                                           float parent) {
    if (!self->font.some)
        return (struct font_calculation_option){};
    const struct font_calculator_f32_x2_pair *font = &self->font.value;
    return font->first.call(arg1.first, arg1.second, font->second, root, parent);
}

// insets.rs:113-130
static bool insets_update_font_viewport(struct insets *self, struct f32_x2 viewport, struct txn_journal *j,
                                        bool *out, struct core_fault *error) {
    *out = false;
    if (!self->font.some)
        return true;
    for (int i = 0; i < 2; i++) {
        if (!isfinite(viewport.at[i]) || viewport.at[i] < 0.0f) {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            return false;
        }
    }
    struct f32_x2 *current = &self->font.value.second;
    if (f32_x2_equal(current, &viewport))
        return true;
    TRY(txn_journal_before_font_viewport(j, *current, error));
    *current = viewport;
    *out = true;
    return true;
}

// insets.rs:132-134
bool insets_root_font_readers(const struct insets *self, struct slot_id_list *out, struct core_fault *error) {
    return self->readers->reading(self->readers->self, FONT_ROOT, out, error);
}

// insets.rs:137-145
bool insets_mark(struct insets *self, struct slot_id id, const struct computed_style *before,
                 const struct computed_style *after, struct txn_journal *j, struct core_fault *error) {
    return self->readers->mark(self->readers->self, id, before, after, j, error);
}

// insets.rs:149-151
static uint8_t layout_seam_diff_edges(struct i32_x4 a, struct i32_x4 b) {
    uint8_t mask = 0;
    for (int i = 0; i < 4; i++)
        mask |= (uint8_t)((a.at[i] != b.at[i]) << i);
    return mask;
}

// insets.rs:153-168
static bool layout_seam_apply_env(struct layout_seam *self, struct slot_id_list readers,
                                  struct txn_journal *j, struct layout_driver *driver,
                                  struct core_fault *error) {
    if (driver)
        TRY(driver->set_env(driver->self, &linked_insets(self)->env, error));
    layout_seam_clear_mount_memo(self);
    self->needs_flush = true;
    EACH (id, readers)
        TRY(layout_seam_restyle(self, *id, j, driver, error));
    return true;
}

// insets.rs:170-188
bool layout_seam_set_insets(struct layout_seam *self, struct i32_x4 values, struct txn_journal *j,
                            struct layout_driver *driver, struct core_fault *error) {
    if (!self->insets) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct insets *held = self->insets;
    if (i32_x4_equal(&values, &held->values))
        return true;
    struct slot_id_list readers = {};
    TRY(held->readers->reading(held->readers->self, layout_seam_diff_edges(values, held->values), &readers,
                               error));
    TRY(txn_journal_before_insets(j, held->values, error));
    TRY(txn_journal_before_layout_env(j, held->env, error));
    held->values = values;
    held->env.safe_area = insets_safe_area(values);
    return layout_seam_apply_env(self, readers, j, driver, error);
}

// insets.rs:190-219
bool layout_seam_set_layout_env(struct layout_seam *self, struct env_layout_env env, struct txn_journal *j,
                                struct layout_driver *driver, struct core_fault *error) {
    struct slice message = {};
    if (!env_layout_env_validate(&env, &message)) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct i32_x4_option units = env_layout_env_safe_area_units(&env);
    if (!units.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct i32_x4 values = units.value;
    if (!self->insets) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct insets *held = self->insets;
    bool font_changed = false;
    TRY(insets_update_font_viewport(held, env.viewport, j, &font_changed, error));
    if (env_layout_env_equal(&held->env, &env) && i32_x4_equal(&held->values, &values) && !font_changed)
        return true;
    uint8_t changed = layout_seam_diff_edges(values, held->values) | (font_changed ? FONT_VIEWPORT : 0);
    struct slot_id_list readers = {};
    if (changed)
        TRY(held->readers->reading(held->readers->self, changed, &readers, error));
    if (!i32_x4_equal(&held->values, &values)) {
        TRY(txn_journal_before_insets(j, held->values, error));
        held->values = values;
    }
    TRY(txn_journal_before_layout_env(j, held->env, error));
    held->env = env;
    return layout_seam_apply_env(self, readers, j, driver, error);
}

// insets.rs:221-225
void layout_seam_restore_font_viewport(struct layout_seam *self, struct f32_x2 previous) {
    if (self->insets && self->insets->font.some)
        self->insets->font.value.second = previous;
}

// insets.rs:227-229
void layout_seam_restore_insets(struct layout_seam *self, struct i32_x4 values) {
    linked_insets(self)->values = values;
}

// insets.rs:231-233
void layout_seam_restore_layout_env(struct layout_seam *self, struct env_layout_env env) {
    linked_insets(self)->env = env;
}

// insets.rs:235-241
void layout_seam_restore_inset_reader(struct layout_seam *self, struct slot_id id, uint8_t before,
                                      uint8_t after) {
    struct insets *held = linked_insets(self);
    held->readers->restore(held->readers->self, id, before, after);
}

// insets.rs:248-254
void insets_enable(struct core_session *session, struct i32_x4 values) {
    struct env_layout_env env = env_layout_env_default();
    env.safe_area = insets_safe_area(values);
    insets_install(session, env, values);
}

// insets.rs:257-259
void insets_enable_with_env(struct core_session *session, struct env_layout_env env) {
    struct i32_x4_option units = env_layout_env_safe_area_units(&env);
    insets_install(session, env, units.some ? units.value : (struct i32_x4){});
}

// insets.rs:261-272
void insets_install(struct core_session *session, struct env_layout_env env, struct i32_x4 values) {
    layout_seam_clear_mount_memo(&session->layout);
    struct subscribed *subscribed = BOX((struct subscribed){});
    session->layout.insets = BOX((struct insets){
        .values = values,
        .env = env,
        .readers = BOX(subscribed_as_insets_readers(subscribed)),
    });
    struct layout_driver *driver = session->layout_links.driver;
    if (driver) {
        struct core_fault ignored = {};
        (void)driver->set_env(driver->self, &env, &ignored);
    }
}

// insets.rs:276-281
void core_session_link_font_calculations(struct core_session *self,
                                         struct font_calculation_option (*resolve)(uint32_t, double,
                                                                                   struct f32_x2, float,
                                                                                   float),
                                         struct f32_x2 viewport) {
    layout_seam_clear_mount_memo(&self->layout);
    if (self->layout.insets)
        self->layout.insets->font = (struct font_calculator_f32_x2_pair_option){
            .some = true,
            .value = {.first = {.call = resolve}, .second = viewport},
        };
}

// insets.rs:285-301
static bool core_turn_set_font_viewport_stage(void *context, struct core_session *s,
                                              struct core_fault *error) {
    const struct f32_x2 *viewport = context;
    struct insets *held = s->layout.insets;
    if (!held)
        return true;
    bool changed = false;
    TRY(insets_update_font_viewport(held, *viewport, &s->scratch.journal, &changed, error));
    if (!changed)
        return true;
    struct slot_id_list readers = {};
    TRY(held->readers->reading(held->readers->self, FONT_VIEWPORT, &readers, error));
    layout_seam_clear_mount_memo(&s->layout);
    EACH (id, readers)
        TRY(layout_seam_restyle(&s->layout, *id, &s->scratch.journal, s->layout_links.driver, error));
    return true;
}

// insets.rs:285-301
bool core_turn_set_font_viewport(struct core_turn *self, struct f32_x2 viewport, struct core_fault *error) {
    return core_turn_stage_unit(self, core_turn_set_font_viewport_stage, &viewport, error);
}

// insets.rs:303-308
static bool core_turn_set_safe_area_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct i32_x4 *values = context;
    return layout_seam_set_insets(&s->layout, *values, &s->scratch.journal, s->layout_links.driver, error);
}

// insets.rs:303-308
bool core_turn_set_safe_area(struct core_turn *self, struct i32_x4 values, struct core_fault *error) {
    return core_turn_stage_unit(self, core_turn_set_safe_area_stage, &values, error);
}

// insets.rs:310-315
static bool core_turn_set_layout_env_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct env_layout_env *env = context;
    return layout_seam_set_layout_env(&s->layout, *env, &s->scratch.journal, s->layout_links.driver, error);
}

// insets.rs:310-315
bool core_turn_set_layout_env(struct core_turn *self, struct env_layout_env env, struct core_fault *error) {
    return core_turn_stage_unit(self, core_turn_set_layout_env_stage, &env, error);
}
