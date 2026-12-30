// Decided by the platform: exact_host_appkit
// engine/core-layout/src/leaf/select.rs
#include "../core-layout.h"

#if EXACT_SELECT_CONTROL
static void core_layout_driver_collect_options(struct core_layout_driver *self,
                                               const struct node_meta *holder, struct builder *labels);
static bool core_leaf_popup_font(struct core_leaf *self, struct measure_font font, struct measure_font *out,
                                 enum leaf_failure *error);

static int32_t select_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static int32_t select_sat_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    return sum > INT32_MAX ? INT32_MAX : sum < INT32_MIN ? INT32_MIN : (int32_t)sum;
}

// select.rs:5-11
void core_layout_driver_refresh_select(struct core_layout_driver *self, struct slot_id id,
                                       struct node_key key) {
    core_layout_driver_refresh_leaf(self, id, key);
    // A column can reuse the previous cross size when the control's height is unchanged.
    struct layout_job *job = live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
    struct node_key_option parent = simple_tree_parent(layout_job_tree(job), key);
    if (parent.some)
        layout_job_mark_dirty(job, parent.value);
}

// select.rs:15-23
struct slice_option core_layout_driver_option_labels(struct core_layout_driver *self, struct slot_id id,
                                                     enum layout_kind kind) {
    if (kind != LAYOUT_KIND_SELECT || !self->native_button_sizing)
        return (struct slice_option){};
    struct node_meta *select =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!select)
        return (struct slice_option){};
    struct builder labels = {};
    core_layout_driver_collect_options(self, select, &labels);
    return (struct slice_option){true, built(&labels)};
}

// select.rs:25-43
static void core_layout_driver_collect_options(struct core_layout_driver *self,
                                               const struct node_meta *holder, struct builder *labels) {
    if (!holder->captions)
        return;
    EACH (child, *holder->captions) {
        struct node_meta *option =
            layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(*child)));
        if (!option)
            continue;
        if (option->kind == LAYOUT_KIND_CONTAINER) {
            core_layout_driver_collect_options(self, option, labels);
            continue;
        }
        struct slice text = driver_text_deref(&option->text);
        struct slice label = {};
        if (!text.length) {
            struct slice *reserved = slot_id_slice_map_get(self->reservations, *child);
            if (reserved)
                label = *reserved;
        } else {
            struct slice before = {}, after = {};
            label = slice_split_once(text, TEXT("\t\n"), &before, &after) ? before : text;
        }
        if (label.length) {
            put(labels, label);
            put_byte(labels, '\n');
        }
    }
}

// select.rs:47-73
bool core_leaf_select_size(struct core_leaf *self, struct i32_x2 default_, struct measure_font font,
                           struct i32_x2 *out, enum leaf_failure *error) {
    if (self->kind != LAYOUT_KIND_SELECT) {
        *out = default_;
        return true;
    }
    if (self->intrinsic.some) {
        struct measurement m = self->intrinsic.value.first;
        *out = (struct i32_x2){.at = {m.width, m.height}};
        return true;
    }
    struct measure_font popup = {};
    if (!core_leaf_popup_font(self, font, &popup, error))
        return false;
    struct i32_i32_pair_option bounds = {};
    if (!core_leaf_reservation_bounds(self, self->measurer, popup, &bounds, error))
        return false;
    if (!bounds.some) {
        *out = default_;
        return true;
    }
    // Measured on a regular, text-only NSPopUpButton. Small and mini add
    // 40 and 32 pt respectively. A leading image needs additional space.
    // UIKit can add title insets for some scripts even with zero configured insets.
    int32_t chrome = EXACT_HOST_APPKIT ? 48 : 40;
    struct measurement m = {
        .width = select_max(default_.at[0], select_sat_add(bounds.value.first, chrome * 64)),
        .height = select_max(default_.at[1], bounds.value.second),
    };
    self->intrinsic = (struct measurement_i32_option_pair_option){true, {m, {}}};
    *out = (struct i32_x2){.at = {m.width, m.height}};
    return true;
}

// select.rs:75-90
static bool core_leaf_popup_font(struct core_leaf *self, struct measure_font font, struct measure_font *out,
                                 enum leaf_failure *error) {
#if EXACT_HOST_APPKIT
    // SceneSelectView keeps the system font sampled when the window opens.
    struct computed_style style = computed_style_default();
    struct core_fault fault = {};
    int32_t units = 0;
    if (!points_point_units(body_font_points(self->measurer->popup_font), &units, &fault)) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    style.font_size = units;
    *out = font;
    out->size = points_font_size(LAYOUT_KIND_SELECT, &style);
    out->typography = (struct typography_rows_option){};
    return true;
#else
    (void)self;
    (void)error;
    *out = font;
    return true;
#endif
}
#endif
