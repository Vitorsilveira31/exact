// engine/core/src/scene_delta.rs
#include "../core-engine/core-engine.h"

const uint8_t EDIT_RECORD_ORIGINAL = 128;

static struct edit_record *scene_delta_tree_edit_record_find_in(
    const struct scene_delta_link_edit_record *link, uint32_t shift, uint32_t slot);
static struct pending_splices *scene_delta_tree_pending_splices_find_in(
    const struct scene_delta_link_pending_splices *link, uint32_t shift, uint32_t slot);
static struct text_node *scene_delta_tree_text_node_find_in(const struct scene_delta_link_text_node *link,
                                                            uint32_t shift, uint32_t slot);
static bool scene_delta_tree_edit_record_handles_while(const struct scene_delta_tree_edit_record *self,
                                                       bool (*f)(void *context, struct edit_record *),
                                                       void *context);
static void reader_projection_for_each_in(const struct reader_projection *self, enum directed_members set,
                                          void (*f)(void *context, const struct text_node *), void *context);

// scene_delta.rs:30-32
bool scene_delta_text_try_string(const struct scene_delta_text *self, struct slice *out,
                                 struct core_fault *error) {
    return scene_delta_owned_text(self->value, out, error);
}

// scene_delta.rs:33-35
struct slice core_scene_delta_text_with_str_slice(const struct scene_delta_text *self,
                                                  struct slice (*read)(void *context, struct slice),
                                                  void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_bool(const struct scene_delta_text *self,
                                    bool (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_bool_core_fault_result(const struct scene_delta_text *self,
                                                      bool (*read)(void *context, struct slice, bool *out,
                                                                   struct core_fault *error),
                                                      void *context, bool *out, struct core_fault *error) {
    return read(context, self->value, out, error);
}

// scene_delta.rs:33-35
struct decorations_resolved scene_delta_text_with_str_decorations_resolved(
    const struct scene_delta_text *self, struct decorations_resolved (*read)(void *context, struct slice),
    void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
float scene_delta_text_with_str_f32(const struct scene_delta_text *self,
                                    float (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
double scene_delta_text_with_str_f64(const struct scene_delta_text *self,
                                     double (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct f64_option scene_delta_text_with_str_f64_option(const struct scene_delta_text *self,
                                                       struct f64_option (*read)(void *context, struct slice),
                                                       void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct i64_option scene_delta_text_with_str_i64_option(const struct scene_delta_text *self,
                                                       struct i64_option (*read)(void *context, struct slice),
                                                       void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
enum image_loading scene_delta_text_with_str_image_loading(const struct scene_delta_text *self,
                                                           enum image_loading (*read)(void *context,
                                                                                      struct slice),
                                                           void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct inset_value_option scene_delta_text_with_str_inset_value_option(
    const struct scene_delta_text *self, struct inset_value_option (*read)(void *context, struct slice),
    void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct lift_background_option scene_delta_text_with_str_lift_background_option(
    const struct scene_delta_text *self, struct lift_background_option (*read)(void *context, struct slice),
    void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct orientation_request_option scene_delta_text_with_str_orientation_request_option(
    const struct scene_delta_text *self,
    struct orientation_request_option (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct owned_text_run_list scene_delta_text_with_str_owned_text_run_list(
    const struct scene_delta_text *self, struct owned_text_run_list (*read)(void *context, struct slice),
    void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct plan_value scene_delta_text_with_str_plan_value(const struct scene_delta_text *self,
                                                       struct plan_value (*read)(void *context, struct slice),
                                                       void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
size_t scene_delta_text_with_str_size(const struct scene_delta_text *self,
                                      size_t (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct size_option scene_delta_text_with_str_size_option(const struct scene_delta_text *self,
                                                         struct size_option (*read)(void *context,
                                                                                    struct slice),
                                                         void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_slice_core_fault_result(
    const struct scene_delta_text *self,
    bool (*read)(void *context, struct slice, struct slice *out, struct core_fault *error), void *context,
    struct slice *out, struct core_fault *error) {
    return read(context, self->value, out, error);
}

// scene_delta.rs:33-35
struct slice_list scene_delta_text_with_str_slice_list(const struct scene_delta_text *self,
                                                       struct slice_list (*read)(void *context, struct slice),
                                                       void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct slice_option scene_delta_text_with_str_slice_option(const struct scene_delta_text *self,
                                                           struct slice_option (*read)(void *context,
                                                                                       struct slice),
                                                           void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct stack_presentation_option scene_delta_text_with_str_stack_presentation_option(
    const struct scene_delta_text *self,
    struct stack_presentation_option (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
uint32_t scene_delta_text_with_str_u32(const struct scene_delta_text *self,
                                       uint32_t (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_u32_core_fault_result(const struct scene_delta_text *self,
                                                     bool (*read)(void *context, struct slice, uint32_t *out,
                                                                  struct core_fault *error),
                                                     void *context, uint32_t *out, struct core_fault *error) {
    return read(context, self->value, out, error);
}

// scene_delta.rs:33-35
struct u32_option scene_delta_text_with_str_u32_option(const struct scene_delta_text *self,
                                                       struct u32_option (*read)(void *context, struct slice),
                                                       void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct u32_option_option scene_delta_text_with_str_u32_option_option(
    const struct scene_delta_text *self, struct u32_option_option (*read)(void *context, struct slice),
    void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_u32_slice_result(const struct scene_delta_text *self,
                                                bool (*read)(void *context, struct slice, uint32_t *out,
                                                             struct slice *error),
                                                void *context, uint32_t *out, struct slice *error) {
    return read(context, self->value, out, error);
}

// scene_delta.rs:33-35
uint64_t scene_delta_text_with_str_u64(const struct scene_delta_text *self,
                                       uint64_t (*read)(void *context, struct slice), void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
struct u64_option scene_delta_text_with_str_u64_option(const struct scene_delta_text *self,
                                                       struct u64_option (*read)(void *context, struct slice),
                                                       void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_u64_unit_result(const struct scene_delta_text *self,
                                               bool (*read)(void *context, struct slice, uint64_t *out),
                                               void *context, uint64_t *out) {
    return read(context, self->value, out);
}

// scene_delta.rs:33-35
struct u8_list_option scene_delta_text_with_str_u8_list_option(const struct scene_delta_text *self,
                                                               struct u8_list_option (*read)(void *context,
                                                                                             struct slice),
                                                               void *context) {
    return read(context, self->value);
}

// scene_delta.rs:33-35
void scene_delta_text_with_str_unit(const struct scene_delta_text *self,
                                    void (*read)(void *context, struct slice), void *context) {
    read(context, self->value);
}

// scene_delta.rs:33-35
bool scene_delta_text_with_str_unit_core_fault_result(const struct scene_delta_text *self,
                                                      bool (*read)(void *context, struct slice,
                                                                   struct core_fault *error),
                                                      void *context, struct core_fault *error) {
    return read(context, self->value, error);
}

// scene_delta.rs:36-38
bool scene_delta_text_starts_with(const struct scene_delta_text *self, struct slice prefix) {
    return slice_starts(self->value, prefix);
}

// scene_delta.rs:39-41
size_t scene_delta_text_len(const struct scene_delta_text *self) {
    return self->value.length;
}

// scene_delta.rs:43-48
bool scene_delta_owned_text(struct slice s, struct slice *out, struct core_fault *error) {
    // Text is immutable, so the owned copy can share the bytes; memory cannot run out here.
    (void)error;
    *out = s;
    return true;
}

// scene_delta.rs:50-52
bool scene_delta_text_equal(const struct scene_delta_text *self, const struct scene_delta_text *other) {
    return slice_equal(self->value, other->value);
}

// scene_delta.rs:56-58
bool scene_delta_text_equal_slice(const struct scene_delta_text *self, struct slice other) {
    return slice_equal(self->value, other);
}

// scene_delta.rs:61-63
void scene_delta_text_debug(struct builder *b, const struct scene_delta_text *self) {
    put_text_debug(b, self->value);
}

#if EXACT_MOVED_ROWS
// scene_delta.rs:89-105
struct scene_delta_moved_option text_node_moved(const struct text_node *self, const struct text_node *was,
                                                uint16_t field) {
    bool same = slot_id_equal(self->id, was->id) && self->mount_generation == was->mount_generation
                && self->number == was->number && layout_output_option_equal(self->layout, was->layout)
                && scene_delta_text_equal(&self->text, &was->text);
    if (!same)
        return (struct scene_delta_moved_option){};
    struct u32_x2_x2_option pair = properties_properties_moved(&self->properties, &was->properties, field);
    if (!pair.some || properties_properties_navigates(&self->properties))
        return (struct scene_delta_moved_option){};
    struct scene_delta_moved moved = {
        .id = self->id,
        .number = self->number,
        .from = pair.value.at[0],
        .to = pair.value.at[1],
    };
    return (struct scene_delta_moved_option){true, moved};
}
#endif

// scene_delta.rs:153-161
struct scene_delta_tree_edit_record scene_delta_tree_edit_record_default(void) {
    return (struct scene_delta_tree_edit_record){};
}

// scene_delta.rs:153-161
struct scene_delta_tree_pending_splices scene_delta_tree_pending_splices_default(void) {
    return (struct scene_delta_tree_pending_splices){};
}

// scene_delta.rs:153-161
struct scene_delta_tree_text_node scene_delta_tree_text_node_default(void) {
    return (struct scene_delta_tree_text_node){};
}

// scene_delta.rs:164-166
bool scene_delta_tree_edit_record_give_back(const struct scene_delta_tree_edit_record *self) {
    (void)self;
    return false;
}

// scene_delta.rs:164-166
bool scene_delta_tree_pending_splices_give_back(const struct scene_delta_tree_pending_splices *self) {
    (void)self;
    return false;
}

// scene_delta.rs:164-166
bool scene_delta_tree_text_node_give_back(const struct scene_delta_tree_text_node *self) {
    (void)self;
    return false;
}

// scene_delta.rs:167-175
struct scene_delta_tree_edit_record scene_delta_tree_edit_record_empty_like(
    const struct scene_delta_tree_edit_record *self) {
    return (struct scene_delta_tree_edit_record){};
}

// scene_delta.rs:167-175
struct scene_delta_tree_pending_splices scene_delta_tree_pending_splices_empty_like(
    const struct scene_delta_tree_pending_splices *self) {
    return (struct scene_delta_tree_pending_splices){};
}

// scene_delta.rs:176-180
const struct edit_record *scene_delta_tree_edit_record_read_row(
    const struct scene_delta_tree_edit_record *self, struct edit_record *value) {
    (void)self;
    return value;
}

// scene_delta.rs:176-180
const struct pending_splices *scene_delta_tree_pending_splices_read_row(
    const struct scene_delta_tree_pending_splices *self, struct pending_splices *value) {
    (void)self;
    return value;
}

// scene_delta.rs:176-180
const struct text_node *scene_delta_tree_text_node_read_row(const struct scene_delta_tree_text_node *self,
                                                            struct text_node *value) {
    (void)self;
    return value;
}

// scene_delta.rs:181-183
uint32_t scene_delta_tree_edit_record_shift(const struct scene_delta_tree_edit_record *self) {
    return self->root.some ? self->root.value.shift : 0;
}

// scene_delta.rs:181-183
uint32_t scene_delta_tree_pending_splices_shift(const struct scene_delta_tree_pending_splices *self) {
    return self->root.some ? self->root.value.shift : 0;
}

// scene_delta.rs:181-183
uint32_t scene_delta_tree_text_node_shift(const struct scene_delta_tree_text_node *self) {
    return self->root.some ? self->root.value.shift : 0;
}

// scene_delta.rs:184-186
uint32_t scene_delta_tree_edit_record_len(const struct scene_delta_tree_edit_record *self) {
    return self->root.some ? self->root.value.len : 0;
}

// scene_delta.rs:184-186
uint32_t scene_delta_tree_pending_splices_len(const struct scene_delta_tree_pending_splices *self) {
    return self->root.some ? self->root.value.len : 0;
}

// scene_delta.rs:184-186
uint32_t scene_delta_tree_text_node_len(const struct scene_delta_tree_text_node *self) {
    return self->root.some ? self->root.value.len : 0;
}

// scene_delta.rs:223-240
static struct edit_record *scene_delta_tree_edit_record_find_in(
    const struct scene_delta_link_edit_record *link, uint32_t shift, uint32_t slot) {
    for (;;) {
        uint32_t i = (slot >> shift) & 15;
        struct scene_delta_page_edit_record *page = link->page;
        if (page->kind == SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH && shift != 0) {
            const struct scene_delta_link_edit_record_option *child = &page->branch.at[i];
            if (!child->some)
                return nullptr;
            link = &child->value;
            shift -= 4;
        } else if (page->kind == SCENE_DELTA_PAGE_EDIT_RECORD_LEAF && shift == 0) {
            return page->leaf.rows.at[i];
        } else {
            return nullptr;
        }
    }
}

// scene_delta.rs:223-240
static struct pending_splices *scene_delta_tree_pending_splices_find_in(
    const struct scene_delta_link_pending_splices *link, uint32_t shift, uint32_t slot) {
    for (;;) {
        uint32_t i = (slot >> shift) & 15;
        struct scene_delta_page_pending_splices *page = link->page;
        if (page->kind == SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH && shift != 0) {
            const struct scene_delta_link_pending_splices_option *child = &page->branch.at[i];
            if (!child->some)
                return nullptr;
            link = &child->value;
            shift -= 4;
        } else if (page->kind == SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF && shift == 0) {
            return page->leaf.rows.at[i];
        } else {
            return nullptr;
        }
    }
}

// scene_delta.rs:223-240
static struct text_node *scene_delta_tree_text_node_find_in(const struct scene_delta_link_text_node *link,
                                                            uint32_t shift, uint32_t slot) {
    for (;;) {
        uint32_t i = (slot >> shift) & 15;
        struct scene_delta_page_text_node *page = link->page;
        if (page->kind == SCENE_DELTA_PAGE_TEXT_NODE_BRANCH && shift != 0) {
            const struct scene_delta_link_text_node_option *child = &page->branch.at[i];
            if (!child->some)
                return nullptr;
            link = &child->value;
            shift -= 4;
        } else if (page->kind == SCENE_DELTA_PAGE_TEXT_NODE_LEAF && shift == 0) {
            return page->leaf.rows.at[i];
        } else {
            return nullptr;
        }
    }
}

// The row under `slot`, or null when the tree holds none there.
static struct edit_record *scene_delta_tree_edit_record_row(const struct scene_delta_tree_edit_record *self,
                                                            uint32_t slot) {
    if (!self->root.some || slot >> (self->root.value.shift + 4) != 0)
        return nullptr;
    return scene_delta_tree_edit_record_find_in(&self->root.value, self->root.value.shift, slot);
}

// The row under `slot`, or null when the tree holds none there.
static struct pending_splices *scene_delta_tree_pending_splices_row(
    const struct scene_delta_tree_pending_splices *self, uint32_t slot) {
    if (!self->root.some || slot >> (self->root.value.shift + 4) != 0)
        return nullptr;
    return scene_delta_tree_pending_splices_find_in(&self->root.value, self->root.value.shift, slot);
}

// The row under `slot`, or null when the tree holds none there.
static struct text_node *scene_delta_tree_text_node_row(const struct scene_delta_tree_text_node *self,
                                                        uint32_t slot) {
    if (!self->root.some || slot >> (self->root.value.shift + 4) != 0)
        return nullptr;
    return scene_delta_tree_text_node_find_in(&self->root.value, self->root.value.shift, slot);
}

// scene_delta.rs:241-243
struct pending_splices_option scene_delta_tree_pending_splices_get(
    const struct scene_delta_tree_pending_splices *self, uint32_t slot) {
    struct pending_splices *row = scene_delta_tree_pending_splices_row(self, slot);
    return row ? (struct pending_splices_option){true, pending_splices_clone(row)}
               : (struct pending_splices_option){};
}

// scene_delta.rs:241-243
struct text_node_option scene_delta_tree_text_node_get(const struct scene_delta_tree_text_node *self,
                                                       uint32_t slot) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct text_node_option){true, text_node_clone(row)} : (struct text_node_option){};
}

// scene_delta.rs:244-252
struct bool_option scene_delta_tree_edit_record_at_bool(const struct scene_delta_tree_edit_record *self,
                                                        uint32_t slot,
                                                        bool (*read)(void *context, struct edit_record *),
                                                        void *context) {
    struct edit_record *row = scene_delta_tree_edit_record_row(self, slot);
    return row ? (struct bool_option){true, read(context, row)} : (struct bool_option){};
}

// scene_delta.rs:244-252
struct edit_record *scene_delta_tree_edit_record_at_edit_record_shared(
    const struct scene_delta_tree_edit_record *self, uint32_t slot,
    struct edit_record *(*read)(void *context, struct edit_record *), void *context) {
    struct edit_record *row = scene_delta_tree_edit_record_row(self, slot);
    return row ? read(context, row) : nullptr;
}

// scene_delta.rs:244-252
struct pending_splices_option scene_delta_tree_pending_splices_at_pending_splices(
    const struct scene_delta_tree_pending_splices *self, uint32_t slot,
    struct pending_splices (*read)(void *context, struct pending_splices *), void *context) {
    struct pending_splices *row = scene_delta_tree_pending_splices_row(self, slot);
    return row ? (struct pending_splices_option){true, read(context, row)}
               : (struct pending_splices_option){};
}

// scene_delta.rs:244-252
struct bool_option scene_delta_tree_text_node_at_bool(const struct scene_delta_tree_text_node *self,
                                                      uint32_t slot,
                                                      bool (*read)(void *context, struct text_node *),
                                                      void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct bool_option){true, read(context, row)} : (struct bool_option){};
}

// scene_delta.rs:244-252
struct bool_option_option scene_delta_tree_text_node_at_bool_option(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct bool_option (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct bool_option_option){true, read(context, row)} : (struct bool_option_option){};
}

// scene_delta.rs:244-252
struct f32_x4_option_option scene_delta_tree_text_node_at_f32_x4_option(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct f32_x4_option (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct f32_x4_option_option){true, read(context, row)} : (struct f32_x4_option_option){};
}

// scene_delta.rs:244-252
struct slot_id_option scene_delta_tree_text_node_at_slot_id(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct slot_id (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct slot_id_option){true, read(context, row)} : (struct slot_id_option){};
}

// scene_delta.rs:244-252
struct slot_id_option_option scene_delta_tree_text_node_at_slot_id_option(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct slot_id_option (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct slot_id_option_option){true, read(context, row)} : (struct slot_id_option_option){};
}

// scene_delta.rs:244-252
struct slot_id_option_option_option scene_delta_tree_text_node_at_slot_id_option_option(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct slot_id_option_option (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct slot_id_option_option_option){true, read(context, row)}
               : (struct slot_id_option_option_option){};
}

// scene_delta.rs:244-252
struct text_node_option scene_delta_tree_text_node_at_text_node(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct text_node (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct text_node_option){true, read(context, row)} : (struct text_node_option){};
}

// scene_delta.rs:244-252
struct text_node *scene_delta_tree_text_node_at_text_node_shared(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct text_node *(*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? read(context, row) : nullptr;
}

// scene_delta.rs:244-252
struct u32_option scene_delta_tree_text_node_at_u32(const struct scene_delta_tree_text_node *self,
                                                    uint32_t slot,
                                                    uint32_t (*read)(void *context, struct text_node *),
                                                    void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct u32_option){true, read(context, row)} : (struct u32_option){};
}

// scene_delta.rs:244-252
struct u32_option_option scene_delta_tree_text_node_at_u32_option(
    const struct scene_delta_tree_text_node *self, uint32_t slot,
    struct u32_option (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    return row ? (struct u32_option_option){true, read(context, row)} : (struct u32_option_option){};
}

// scene_delta.rs:244-252
bool scene_delta_tree_text_node_at_unit(const struct scene_delta_tree_text_node *self, uint32_t slot,
                                        void (*read)(void *context, struct text_node *), void *context) {
    struct text_node *row = scene_delta_tree_text_node_row(self, slot);
    if (!row)
        return false;
    read(context, row);
    return true;
}

// The visit of `scene_delta_tree_edit_record_for_each_while`.
struct scene_delta_edit_visit {
    bool (*f)(void *context, const struct edit_record *);
    void *context;
};

static bool scene_delta_edit_visit_row(void *context, struct edit_record *row) {
    const struct scene_delta_edit_visit *visit = context;
    return visit->f(visit->context, row);
}

// scene_delta.rs:287-302
static bool scene_delta_tree_edit_record_walk(const struct scene_delta_link_edit_record *link,
                                              bool (*f)(void *context, struct edit_record *), void *context) {
    struct scene_delta_page_edit_record *page = link->page;
    if (page->kind == SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH) {
        for (uint32_t i = 0; i < 16; i++) {
            const struct scene_delta_link_edit_record_option *child = &page->branch.at[i];
            if (child->some && !scene_delta_tree_edit_record_walk(&child->value, f, context))
                return false;
        }
        return true;
    }
    for (uint32_t i = 0; i < 16; i++)
        if (page->leaf.rows.at[i] && !f(context, page->leaf.rows.at[i]))
            return false;
    return true;
}

// scene_delta.rs:284-286
bool scene_delta_tree_edit_record_for_each_while(const struct scene_delta_tree_edit_record *self,
                                                 bool (*f)(void *context, const struct edit_record *),
                                                 void *context) {
    struct scene_delta_edit_visit visit = {f, context};
    return scene_delta_tree_edit_record_handles_while(self, scene_delta_edit_visit_row, &visit);
}

// scene_delta.rs:287-302
static bool scene_delta_tree_edit_record_handles_while(const struct scene_delta_tree_edit_record *self,
                                                       bool (*f)(void *context, struct edit_record *),
                                                       void *context) {
    return !self->root.some || scene_delta_tree_edit_record_walk(&self->root.value, f, context);
}

// scene_delta.rs:303-305
struct encode_tree_cursor_edit_record scene_delta_tree_edit_record_iter(
    const struct scene_delta_tree_edit_record *self) {
    return encode_tree_cursor_edit_record_new(self);
}

// scene_delta.rs:303-305
struct encode_tree_cursor_pending_splices scene_delta_tree_pending_splices_iter(
    const struct scene_delta_tree_pending_splices *self) {
    return encode_tree_cursor_pending_splices_new(self);
}

// scene_delta.rs:306-312
bool scene_delta_tree_edit_record_set(struct scene_delta_tree_edit_record *self, uint32_t slot,
                                      struct edit_record_option value,
                                      struct core_fault *error) {
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct edit_record *row = value.some ? BOX(value.value) : nullptr;
    return scene_delta_tree_edit_record_set_handle(self, slot, row, error);
}

// scene_delta.rs:306-312
bool scene_delta_tree_pending_splices_set(struct scene_delta_tree_pending_splices *self, uint32_t slot,
                                          struct pending_splices_option value,
                                          struct core_fault *error) {
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct pending_splices *row = value.some ? BOX(value.value) : nullptr;
    return scene_delta_tree_pending_splices_set_handle(self, slot, row, error);
}

// scene_delta.rs:313-356
bool scene_delta_tree_edit_record_set_handle(struct scene_delta_tree_edit_record *self, uint32_t slot,
                                             struct edit_record *value,
                                             struct core_fault *error) {
    // Stage new directory levels above a held root. Keep that root
    // intact until the new branch and its row have both succeeded.
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    uint32_t original = scene_delta_tree_edit_record_shift(self);
    uint32_t shift = original;
    struct scene_delta_link_edit_record_option root = {};
    if (slot >> (shift + 4) == 0) {
        root = TAKE(&self->root);
    } else {
        if (!value)
            return true;
        struct scene_delta_link_edit_record_option branch = self->root;
        if (branch.some)
            (void)SHARE(branch.value.page);
        uint32_t len = scene_delta_tree_edit_record_len(self);
        while (slot >> (shift + 4) != 0) {
            shift += 4;
            if (branch.some) {
                struct scene_delta_link_edit_record_option_x16 children = {};
                children.at[0] = branch;
                struct scene_delta_page_edit_record page = {.kind = SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH,
                                                            .branch = children};
                branch = (struct scene_delta_link_edit_record_option){
                    true, {.page = BOX(page), .len = len, .shift = shift}};
            }
        }
        root = branch;
    }
    bool ok = scene_delta_tree_edit_record_write(self, &root, shift, slot, value, error);
    if (shift == original || ok)
        self->root = root;
    return ok;
}

// scene_delta.rs:313-356
bool scene_delta_tree_pending_splices_set_handle(struct scene_delta_tree_pending_splices *self, uint32_t slot,
                                                 struct pending_splices *value,
                                                 struct core_fault *error) {
    // Stage new directory levels above a held root. Keep that root
    // intact until the new branch and its row have both succeeded.
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    uint32_t original = scene_delta_tree_pending_splices_shift(self);
    uint32_t shift = original;
    struct scene_delta_link_pending_splices_option root = {};
    if (slot >> (shift + 4) == 0) {
        root = TAKE(&self->root);
    } else {
        if (!value)
            return true;
        struct scene_delta_link_pending_splices_option branch = self->root;
        if (branch.some)
            (void)SHARE(branch.value.page);
        uint32_t len = scene_delta_tree_pending_splices_len(self);
        while (slot >> (shift + 4) != 0) {
            shift += 4;
            if (branch.some) {
                struct scene_delta_link_pending_splices_option_x16 children = {};
                children.at[0] = branch;
                struct scene_delta_page_pending_splices page = {
                    .kind = SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH, .branch = children};
                branch = (struct scene_delta_link_pending_splices_option){
                    true, {.page = BOX(page), .len = len, .shift = shift}};
            }
        }
        root = branch;
    }
    bool ok = scene_delta_tree_pending_splices_write(self, &root, shift, slot, value, error);
    if (shift == original || ok)
        self->root = root;
    return ok;
}

// scene_delta.rs:313-356
bool scene_delta_tree_text_node_set_handle(struct scene_delta_tree_text_node *self, uint32_t slot,
                                           struct text_node *value,
                                           struct core_fault *error) {
    // Stage new directory levels above a held root. Keep that root
    // intact until the new branch and its row have both succeeded.
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    uint32_t original = scene_delta_tree_text_node_shift(self);
    uint32_t shift = original;
    struct scene_delta_link_text_node_option root = {};
    if (slot >> (shift + 4) == 0) {
        root = TAKE(&self->root);
    } else {
        if (!value)
            return true;
        struct scene_delta_link_text_node_option branch = self->root;
        if (branch.some)
            (void)SHARE(branch.value.page);
        uint32_t len = scene_delta_tree_text_node_len(self);
        while (slot >> (shift + 4) != 0) {
            shift += 4;
            if (branch.some) {
                struct scene_delta_link_text_node_option_x16 children = {};
                children.at[0] = branch;
                struct scene_delta_page_text_node page = {.kind = SCENE_DELTA_PAGE_TEXT_NODE_BRANCH,
                                                          .branch = children};
                branch = (struct scene_delta_link_text_node_option){
                    true, {.page = BOX(page), .len = len, .shift = shift}};
            }
        }
        root = branch;
    }
    bool ok = scene_delta_tree_text_node_write(self, &root, shift, slot, value, error);
    if (shift == original || ok)
        self->root = root;
    return ok;
}

// scene_delta.rs:358-361
bool scene_delta_tree_edit_record_holds(const struct scene_delta_tree_edit_record *self,
                                        const struct scene_delta_link_edit_record *link, uint32_t shift,
                                        uint32_t slot) {
    (void)self;
    return scene_delta_tree_edit_record_find_in(link, shift, slot) != nullptr;
}

// scene_delta.rs:358-361
bool scene_delta_tree_pending_splices_holds(const struct scene_delta_tree_pending_splices *self,
                                            const struct scene_delta_link_pending_splices *link,
                                            uint32_t shift, uint32_t slot) {
    (void)self;
    return scene_delta_tree_pending_splices_find_in(link, shift, slot) != nullptr;
}

// scene_delta.rs:358-361
bool scene_delta_tree_text_node_holds(const struct scene_delta_tree_text_node *self,
                                      const struct scene_delta_link_text_node *link, uint32_t shift,
                                      uint32_t slot) {
    (void)self;
    return scene_delta_tree_text_node_find_in(link, shift, slot) != nullptr;
}

// scene_delta.rs:369-453
bool scene_delta_tree_edit_record_write(const struct scene_delta_tree_edit_record *self,
                                        struct scene_delta_link_edit_record_option *link, uint32_t shift,
                                        uint32_t slot, struct edit_record *value, struct core_fault *error) {
    if (!value) {
        if (!link->some)
            return true;
        if (link->value.len == 1 && scene_delta_tree_edit_record_holds(self, &link->value, shift, slot)) {
            *link = (struct scene_delta_link_edit_record_option){};
            return true;
        }
    }
    // A page another tree shares is copied first; a place with no page takes an empty one.
    if (!link->some || is_shared(link->value.page)) {
        struct scene_delta_page_edit_record page = {};
        uint32_t len = 0;
        if (link->some) {
            page = scene_delta_page_edit_record_clone(link->value.page);
            len = link->value.len;
        } else {
            page.kind = shift == 0 ? SCENE_DELTA_PAGE_EDIT_RECORD_LEAF : SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH;
        }
        *link = (struct scene_delta_link_edit_record_option){true,
                                                             {.page = BOX(page), .len = len, .shift = shift}};
    }
    if (!link->some)
        UNREACHABLE("the link was set above");
    struct scene_delta_link_edit_record *own = &link->value;
    struct scene_delta_page_edit_record *page = own->page;
    uint32_t i = (slot >> shift) & 15;
    bool ok = true;
    if (page->kind == SCENE_DELTA_PAGE_EDIT_RECORD_LEAF) {
        // The row replaced is dropped once the page is written.
        uint16_t bit = (uint16_t)(1u << i);
        page->leaf.occupied = (uint16_t)((page->leaf.occupied & ~bit) | (value ? bit : 0));
        page->leaf.rows.at[i] = value;
        own->len = (uint32_t)__builtin_popcount(page->leaf.occupied);
    } else {
        // The child under the slot is taken out, written, and put back.
        struct scene_delta_link_edit_record_option child = page->branch.at[i];
        page->branch.at[i] = (struct scene_delta_link_edit_record_option){};
        uint32_t siblings = own->len - (child.some ? child.value.len : 0);
        if (shift >= 4) {
            ok = scene_delta_tree_edit_record_write(self, &child, shift - 4, slot, value, error);
        } else {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            ok = false;
        }
        own->len = siblings + (child.some ? child.value.len : 0);
        page->branch.at[i] = child;
    }
    if (own->len == 0)
        *link = (struct scene_delta_link_edit_record_option){};
    return ok;
}

// scene_delta.rs:369-453
bool scene_delta_tree_pending_splices_write(const struct scene_delta_tree_pending_splices *self,
                                            struct scene_delta_link_pending_splices_option *link,
                                            uint32_t shift, uint32_t slot, struct pending_splices *value, struct core_fault *error) {
    if (!value) {
        if (!link->some)
            return true;
        if (link->value.len == 1 && scene_delta_tree_pending_splices_holds(self, &link->value, shift, slot)) {
            *link = (struct scene_delta_link_pending_splices_option){};
            return true;
        }
    }
    // A page another tree shares is copied first; a place with no page takes an empty one.
    if (!link->some || is_shared(link->value.page)) {
        struct scene_delta_page_pending_splices page = {};
        uint32_t len = 0;
        if (link->some) {
            page = scene_delta_page_pending_splices_clone(link->value.page);
            len = link->value.len;
        } else {
            page.kind =
                shift == 0 ? SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF : SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH;
        }
        *link = (struct scene_delta_link_pending_splices_option){
            true, {.page = BOX(page), .len = len, .shift = shift}};
    }
    if (!link->some)
        UNREACHABLE("the link was set above");
    struct scene_delta_link_pending_splices *own = &link->value;
    struct scene_delta_page_pending_splices *page = own->page;
    uint32_t i = (slot >> shift) & 15;
    bool ok = true;
    if (page->kind == SCENE_DELTA_PAGE_PENDING_SPLICES_LEAF) {
        // The row replaced is dropped once the page is written.
        uint16_t bit = (uint16_t)(1u << i);
        page->leaf.occupied = (uint16_t)((page->leaf.occupied & ~bit) | (value ? bit : 0));
        page->leaf.rows.at[i] = value;
        own->len = (uint32_t)__builtin_popcount(page->leaf.occupied);
    } else {
        // The child under the slot is taken out, written, and put back.
        struct scene_delta_link_pending_splices_option child = page->branch.at[i];
        page->branch.at[i] = (struct scene_delta_link_pending_splices_option){};
        uint32_t siblings = own->len - (child.some ? child.value.len : 0);
        if (shift >= 4) {
            ok = scene_delta_tree_pending_splices_write(self, &child, shift - 4, slot, value, error);
        } else {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            ok = false;
        }
        own->len = siblings + (child.some ? child.value.len : 0);
        page->branch.at[i] = child;
    }
    if (own->len == 0)
        *link = (struct scene_delta_link_pending_splices_option){};
    return ok;
}

// scene_delta.rs:369-453
bool scene_delta_tree_text_node_write(const struct scene_delta_tree_text_node *self,
                                      struct scene_delta_link_text_node_option *link, uint32_t shift,
                                      uint32_t slot, struct text_node *value,
                                      struct core_fault *error) {
    if (!value) {
        if (!link->some)
            return true;
        if (link->value.len == 1 && scene_delta_tree_text_node_holds(self, &link->value, shift, slot)) {
            *link = (struct scene_delta_link_text_node_option){};
            return true;
        }
    }
    // A page another tree shares is copied first; a place with no page takes an empty one.
    if (!link->some || is_shared(link->value.page)) {
        struct scene_delta_page_text_node page = {};
        uint32_t len = 0;
        if (link->some) {
            page = scene_delta_page_text_node_clone(link->value.page);
            len = link->value.len;
        } else {
            page.kind = shift == 0 ? SCENE_DELTA_PAGE_TEXT_NODE_LEAF : SCENE_DELTA_PAGE_TEXT_NODE_BRANCH;
        }
        *link =
            (struct scene_delta_link_text_node_option){true, {.page = BOX(page), .len = len, .shift = shift}};
    }
    if (!link->some)
        UNREACHABLE("the link was set above");
    struct scene_delta_link_text_node *own = &link->value;
    struct scene_delta_page_text_node *page = own->page;
    uint32_t i = (slot >> shift) & 15;
    bool ok = true;
    if (page->kind == SCENE_DELTA_PAGE_TEXT_NODE_LEAF) {
        // The row replaced is dropped once the page is written.
        uint16_t bit = (uint16_t)(1u << i);
        page->leaf.occupied = (uint16_t)((page->leaf.occupied & ~bit) | (value ? bit : 0));
        page->leaf.rows.at[i] = value;
        own->len = (uint32_t)__builtin_popcount(page->leaf.occupied);
    } else {
        // The child under the slot is taken out, written, and put back.
        struct scene_delta_link_text_node_option child = page->branch.at[i];
        page->branch.at[i] = (struct scene_delta_link_text_node_option){};
        uint32_t siblings = own->len - (child.some ? child.value.len : 0);
        if (shift >= 4) {
            ok = scene_delta_tree_text_node_write(self, &child, shift - 4, slot, value, error);
        } else {
            *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
            ok = false;
        }
        own->len = siblings + (child.some ? child.value.len : 0);
        page->branch.at[i] = child;
    }
    if (own->len == 0)
        *link = (struct scene_delta_link_text_node_option){};
    return ok;
}

// scene_delta.rs:454-484
struct text_node_option scene_delta_tree_text_node_select(const struct scene_delta_tree_text_node *self,
                                                          uint32_t index) {
    if (!self->root.some)
        return (struct text_node_option){};
    const struct scene_delta_link_text_node *link = &self->root.value;
    for (uint32_t level = self->root.value.shift / 4; level > 0; level--) {
        struct scene_delta_page_text_node *page = link->page;
        if (page->kind != SCENE_DELTA_PAGE_TEXT_NODE_BRANCH)
            return (struct text_node_option){};
        const struct scene_delta_link_text_node *next = nullptr;
        for (uint32_t i = 0; i < 16 && !next; i++) {
            const struct scene_delta_link_text_node_option *child = &page->branch.at[i];
            if (!child->some)
                continue;
            if (index < child->value.len)
                next = &child->value;
            else
                index -= child->value.len;
        }
        if (!next)
            return (struct text_node_option){};
        link = next;
    }
    struct scene_delta_page_text_node *page = link->page;
    if (page->kind != SCENE_DELTA_PAGE_TEXT_NODE_LEAF)
        return (struct text_node_option){};
    uint16_t remaining = page->leaf.occupied;
    for (uint32_t n = 0; n < index; n++) {
        if (!remaining)
            return (struct text_node_option){};
        remaining = (uint16_t)(remaining & (remaining - 1));
    }
    uint32_t bit = remaining ? (uint32_t)__builtin_ctz(remaining) : 16;
    struct text_node *row = bit < 16 ? page->leaf.rows.at[bit] : nullptr;
    if (!row)
        return (struct text_node_option){};
    return (struct text_node_option){true, text_node_clone(row)};
}

// scene_delta.rs:521-523
struct child_order reader_projection_child_order(const struct reader_projection *self,
                                                 struct slot_id parent) {
    const struct child_order *order =
        directory_directory_child_order_get(&self->orders, slot_id_bits(parent));
    return order ? child_order_clone(order) : (struct child_order){};
}

// scene_delta.rs:524-526
bool reader_projection_is_member(const struct reader_projection *self, enum directed_members set,
                                 uint32_t slot) {
    return self->sets.some && node_sets_contains(&self->sets.value, set, slot);
}

// scene_delta.rs:528-530
void reader_projection_for_each_pane(const struct reader_projection *self,
                                     void (*f)(void *context, const struct text_node *), void *context) {
    reader_projection_for_each_in(self, DIRECTED_MEMBERS_PANE, f, context);
}

// scene_delta.rs:532-534
void reader_projection_for_each_named(const struct reader_projection *self,
                                      void (*f)(void *context, const struct text_node *), void *context) {
    reader_projection_for_each_in(self, DIRECTED_MEMBERS_NAMED, f, context);
}

// The visit of `reader_projection_for_each_in`: the visitor and the reader's nodes it walks.
struct reader_visit {
    const struct reader_projection *self;
    void (*f)(void *context, const struct text_node *);
    void *context;
};

static void reader_projection_visit_node(void *context, struct text_node *row) {
    const struct reader_visit *visit = context;
    visit->f(visit->context, scene_delta_tree_text_node_read_row(&visit->self->nodes, row));
}

static void reader_projection_visit_slot(void *context, uint32_t slot) {
    const struct reader_visit *visit = context;
    scene_delta_tree_text_node_at_unit(&visit->self->nodes, slot, reader_projection_visit_node,
                                       (void *)visit);
}

// scene_delta.rs:535-541
static void reader_projection_for_each_in(const struct reader_projection *self, enum directed_members set,
                                          void (*f)(void *context, const struct text_node *), void *context) {
    if (!self->sets.some)
        return;
    struct reader_visit visit = {self, f, context};
    node_sets_for_each(&self->sets.value, set, reader_projection_visit_slot, &visit);
}
