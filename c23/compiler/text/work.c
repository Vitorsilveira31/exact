// text/engine/src/work.rs
#include "text.h"

enum : size_t { WORK_PART = 256 };

// work.rs:21-27
struct work_work work_work_scheduled(struct fragment_arena arena) {
    return (struct work_work){.can_wait_for_shaping = true, .releases = {true, arena}};
}

// work.rs:30-36
bool work_work_due(struct work_work *self) {
    if (!self->can_wait_for_shaping)
        return false;
    self->steps = (uint8_t)(self->steps + 1);
    return self->steps == 0;
}

// work.rs:39-46
bool work_work_due_chunk(struct work_work *self, size_t n) {
    if (!self->can_wait_for_shaping)
        return false;
    size_t sum = self->steps + n;
    self->steps = (uint8_t)(sum & 0xFF);
    return sum >= 256;
}

// work.rs:49-59
void work_checkpoint(void) {}

// work.rs:77-79
struct lines_line_option work_finish_steps_lines_line_option(
    struct lines_line_option_option (*step)(void *context, struct job_budget *), void *context) {
    for (;;) {
        struct job_budget budget = job_budget_new(UINT32_MAX);
        struct lines_line_option_option poll = step(context, &budget);
        if (poll.some)
            return poll.value;
    }
}

// work.rs:77-79
void work_finish_steps_unit(bool (*step)(void *context, struct job_budget *), void *context) {
    for (;;) {
        struct job_budget budget = job_budget_new(UINT32_MAX);
        if (step(context, &budget))
            return;
    }
}

// work.rs:81-89
struct lines_line_option work_finish_lines_line_option_other(struct lines_line_option future) {
    return future;
}

// work.rs:81-89
bool work_finish_prepared_prepared_layout_refusal_result_other(
    struct prepared_prepared_layout_refusal_result future, struct prepared_prepared *out,
    struct layout_refusal *error) {
    if (!future.ok) {
        *error = future.error;
        return false;
    }
    *out = future.value;
    return true;
}

// work.rs:81-89
void work_finish_unit_other(void) {}

// work.rs:95-106
bool work_is_ascii(struct slice text, struct work_work *work) {
    (void)work;
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] & 0x80)
            return false;
    }
    return true;
}

// work.rs:109-117
struct bidi_class_list work_filled_bidi_class(struct work_work *work, enum bidi_class value, size_t len) {
    (void)work;
    struct bidi_class_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct bidi_class_option_list work_filled_bidi_class_option(struct work_work *work,
                                                            struct bidi_class_option value, size_t len) {
    (void)work;
    struct bidi_class_option_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct bool_list work_filled_bool(struct work_work *work, bool value, size_t len) {
    (void)work;
    struct bool_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct f64_list work_filled_f64(struct work_work *work, double value, size_t len) {
    (void)work;
    struct f64_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct f64_f64_pair_list work_filled_f64_f64_pair(struct work_work *work, struct f64_f64_pair value,
                                                  size_t len) {
    (void)work;
    struct f64_f64_pair_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct size_list work_filled_size(struct work_work *work, size_t value, size_t len) {
    (void)work;
    struct size_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct size_option_list work_filled_size_option(struct work_work *work, struct size_option value,
                                                size_t len) {
    (void)work;
    struct size_option_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct u32_list work_filled_u32(struct work_work *work, uint32_t value, size_t len) {
    (void)work;
    struct u32_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct u8_list work_filled_u8(struct work_work *work, uint8_t value, size_t len) {
    (void)work;
    struct u8_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:109-117
struct u8_option_list work_filled_u8_option(struct work_work *work, struct u8_option value, size_t len) {
    (void)work;
    struct u8_option_list out = {};
    for (size_t i = 0; i < len; i++)
        PUSH(&out, value);
    return out;
}

// work.rs:120-125
void work_extend_bidi_class(struct work_work *work, struct bidi_class_list *out,
                            struct bidi_class_list from) {
    (void)work;
    EXTEND(out, from);
}

// work.rs:120-125
void work_extend_size(struct work_work *work, struct size_list *out, struct size_list from) {
    (void)work;
    EXTEND(out, from);
}

// work.rs:120-125
void work_extend_u8(struct work_work *work, struct u8_list *out, struct u8_list from) {
    (void)work;
    EXTEND(out, from);
}

// work.rs:120-125
void work_extend_u8_option(struct work_work *work, struct u8_option_list *out, struct u8_option_list from) {
    (void)work;
    EXTEND(out, from);
}

// work.rs:128-132
struct bidi_class_list work_copied_bidi_class(struct work_work *work, struct bidi_class_list from) {
    struct bidi_class_list out = {};
    work_extend_bidi_class(work, &out, from);
    return out;
}

// work.rs:128-132
struct u8_list work_copied_u8(struct work_work *work, struct u8_list from) {
    struct u8_list out = {};
    work_extend_u8(work, &out, from);
    return out;
}

// work.rs:135-141
void work_grow_font_metrics(struct work_work *work, struct font_metrics_list *out, struct font_metrics value,
                            size_t len) {
    (void)work;
    while (out->count < len)
        PUSH(out, value);
}

// work.rs:135-141
void work_grow_gen_script_script(struct work_work *work, struct gen_script_script_list *out,
                                 enum gen_script_script value, size_t len) {
    (void)work;
    while (out->count < len)
        PUSH(out, value);
}

// work.rs:135-141
void work_grow_size_option(struct work_work *work, struct size_option_list *out, struct size_option value,
                           size_t len) {
    (void)work;
    while (out->count < len)
        PUSH(out, value);
}

// work.rs:135-141
void work_grow_u8(struct work_work *work, struct u8_list *out, uint8_t value, size_t len) {
    (void)work;
    while (out->count < len)
        PUSH(out, value);
}

// work.rs:151-156
struct work_parts_css_break work_parts_css_break_default(void) {
    return (struct work_parts_css_break){};
}

// work.rs:151-156
struct work_parts_itemize_inline_box work_parts_itemize_inline_box_default(void) {
    return (struct work_parts_itemize_inline_box){};
}

// work.rs:151-156
struct work_parts_items_item work_parts_items_item_default(void) {
    return (struct work_parts_items_item){};
}

// work.rs:151-156
struct work_parts_scalar_size_size_option_triple work_parts_scalar_size_size_option_triple_default(void) {
    return (struct work_parts_scalar_size_size_option_triple){};
}

// work.rs:151-156
struct work_parts_size_items_item_pair work_parts_size_items_item_pair_default(void) {
    return (struct work_parts_size_items_item_pair){};
}

// work.rs:151-156
struct work_parts_size_size_pair work_parts_size_size_pair_default(void) {
    return (struct work_parts_size_size_pair){};
}

// work.rs:159-164
struct work_parts_break_point work_parts_break_point_with_capacity(size_t cap) {
    (void)cap;
    return (struct work_parts_break_point){};
}

// work.rs:159-164
struct work_parts_itemize_run work_parts_itemize_run_with_capacity(size_t cap) {
    (void)cap;
    return (struct work_parts_itemize_run){};
}

// work.rs:165-171
void work_parts_break_point_push(struct work_parts_break_point *self, struct break_point value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct break_point_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_css_break_push(struct work_parts_css_break *self, struct css_break value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct css_break_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_itemize_inline_box_push(struct work_parts_itemize_inline_box *self,
                                        struct itemize_inline_box value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct itemize_inline_box_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_itemize_run_push(struct work_parts_itemize_run *self, struct itemize_run value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct itemize_run_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_items_item_push(struct work_parts_items_item *self, struct items_item value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct items_item_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_scalar_size_size_option_triple_push(struct work_parts_scalar_size_size_option_triple *self,
                                                    struct scalar_size_size_option_triple value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct scalar_size_size_option_triple_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_size_items_item_pair_push(struct work_parts_size_items_item_pair *self,
                                          struct size_items_item_pair value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct size_items_item_pair_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:165-171
void work_parts_size_size_pair_push(struct work_parts_size_size_pair *self, struct size_size_pair value) {
    if (self->last.count == WORK_PART) {
        PUSH(&self->full, self->last);
        self->last = (struct size_size_pair_list){};
    }
    PUSH(&self->last, value);
}

// work.rs:172-174
struct items_item_ref_list work_parts_items_item_iter(const struct work_parts_items_item *self) {
    struct items_item_ref_list out = {};
    EACH (part, self->full)
        EACH (item, *part)
            PUSH(&out, item);
    EACH (item, self->last)
        PUSH(&out, item);
    return out;
}

// work.rs:172-174
struct size_size_pair_list work_parts_size_size_pair_iter(const struct work_parts_size_size_pair *self) {
    struct size_size_pair_list out = {};
    EACH (part, self->full)
        EXTEND(&out, *part);
    EXTEND(&out, self->last);
    return out;
}

// work.rs:176-178
struct size_items_item_pair_list work_parts_size_items_item_pair_into_values(
    struct work_parts_size_items_item_pair self) {
    struct size_items_item_pair_list out = {};
    EACH (part, self.full)
        EXTEND(&out, *part);
    EXTEND(&out, self.last);
    return out;
}

// work.rs:179-181
const struct items_item *work_parts_items_item_last(const struct work_parts_items_item *self) {
    return LAST(self->last);
}

// work.rs:182-187
void work_parts_items_item_retire(struct work_parts_items_item self, const struct fragment_arena *arena) {
    struct items_item_list_list values = self.full;
    PUSH(&values, self.last);
    fragment_arena_retire_values_items_item_list(arena, values);
}

// work.rs:189-194
struct scalar_size_size_option_triple_option work_parts_scalar_size_size_option_triple_pop(
    struct work_parts_scalar_size_size_option_triple *self) {
    if (!self->last.count) {
        struct scalar_size_size_option_triple_list *part = POP(&self->full);
        if (!part)
            return (struct scalar_size_size_option_triple_option){};
        self->last = *part;
    }
    struct scalar_size_size_option_triple *value = POP(&self->last);
    if (!value)
        return (struct scalar_size_size_option_triple_option){};
    return (struct scalar_size_size_option_triple_option){true, *value};
}

// work.rs:195-197
size_t work_parts_break_point_len(const struct work_parts_break_point *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:195-197
size_t work_parts_css_break_len(const struct work_parts_css_break *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:195-197
size_t work_parts_itemize_inline_box_len(const struct work_parts_itemize_inline_box *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:195-197
size_t work_parts_itemize_run_len(const struct work_parts_itemize_run *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:195-197
size_t work_parts_scalar_size_size_option_triple_len(
    const struct work_parts_scalar_size_size_option_triple *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:195-197
size_t work_parts_size_items_item_pair_len(const struct work_parts_size_items_item_pair *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:195-197
size_t work_parts_size_size_pair_len(const struct work_parts_size_size_pair *self) {
    return self->full.count * WORK_PART + self->last.count;
}

// work.rs:198-200
struct itemize_run *work_parts_itemize_run_last_mut(struct work_parts_itemize_run *self) {
    return LAST(self->last);
}

// `self.last[index]` of Rust: a part that is not full is indexed with a check.
static size_t work_last_index(size_t count, size_t at) {
    size_t index = at % WORK_PART;
    if (index >= count)
        panic(format("index out of bounds: the len is {} but the index is {}", count, index));
    return index;
}

// work.rs:201-206
struct itemize_inline_box *work_parts_itemize_inline_box_get_mut(struct work_parts_itemize_inline_box *self,
                                                                 size_t at) {
    size_t part = at / WORK_PART;
    if (part < self->full.count)
        return &self->full.at[part].at[at % WORK_PART];
    return &self->last.at[work_last_index(self->last.count, at)];
}

// work.rs:201-206
struct scalar_size_size_option_triple *work_parts_scalar_size_size_option_triple_get_mut(
    struct work_parts_scalar_size_size_option_triple *self, size_t at) {
    size_t part = at / WORK_PART;
    if (part < self->full.count)
        return &self->full.at[part].at[at % WORK_PART];
    return &self->last.at[work_last_index(self->last.count, at)];
}

// work.rs:201-206
struct size_size_pair *work_parts_size_size_pair_get_mut(struct work_parts_size_size_pair *self, size_t at) {
    size_t part = at / WORK_PART;
    if (part < self->full.count)
        return &self->full.at[part].at[at % WORK_PART];
    return &self->last.at[work_last_index(self->last.count, at)];
}

// work.rs:208-213
void work_parts_scalar_size_size_option_triple_discard(struct work_parts_scalar_size_size_option_triple self,
                                                       struct work_work *work) {
    (void)self;
    (void)work;
}

// work.rs:208-213
void work_parts_size_size_pair_discard(struct work_parts_size_size_pair self, struct work_work *work) {
    (void)self;
    (void)work;
}

// work.rs:214-232
struct break_point_list work_parts_break_point_gather(struct work_parts_break_point self,
                                                      struct work_work *work) {
    (void)work;
    struct break_point_list out = {};
    EACH (part, self.full)
        EXTEND(&out, *part);
    EXTEND(&out, self.last);
    return out;
}

// work.rs:214-232
struct css_break_list work_parts_css_break_gather(struct work_parts_css_break self, struct work_work *work) {
    (void)work;
    struct css_break_list out = {};
    EACH (part, self.full)
        EXTEND(&out, *part);
    EXTEND(&out, self.last);
    return out;
}

// work.rs:214-232
struct itemize_inline_box_list work_parts_itemize_inline_box_gather(struct work_parts_itemize_inline_box self,
                                                                    struct work_work *work) {
    (void)work;
    struct itemize_inline_box_list out = {};
    EACH (part, self.full)
        EXTEND(&out, *part);
    EXTEND(&out, self.last);
    return out;
}

// work.rs:214-232
struct itemize_run_list work_parts_itemize_run_gather(struct work_parts_itemize_run self,
                                                      struct work_work *work) {
    (void)work;
    struct itemize_run_list out = {};
    EACH (part, self.full)
        EXTEND(&out, *part);
    EXTEND(&out, self.last);
    return out;
}

// work.rs:235-242
struct bidi_class_list work_collect_bidi_class(struct work_work *work, struct bidi_class_list iter) {
    (void)work;
    struct bidi_class_list out = {};
    EXTEND(&out, iter);
    return out;
}

// work.rs:235-242
struct checkpoint_list work_collect_checkpoint(struct work_work *work, struct checkpoint_list iter) {
    (void)work;
    struct checkpoint_list out = {};
    EXTEND(&out, iter);
    return out;
}

// work.rs:235-242
struct font_metrics_list work_collect_font_metrics(struct work_work *work, struct font_metrics_list iter) {
    (void)work;
    struct font_metrics_list out = {};
    EXTEND(&out, iter);
    return out;
}

// work.rs:235-242
struct scalar_list work_collect_scalar(struct work_work *work, struct scalar_list iter) {
    (void)work;
    struct scalar_list out = {};
    EXTEND(&out, iter);
    return out;
}

// work.rs:235-242
struct u8_list work_collect_u8(struct work_work *work, struct u8_list iter) {
    (void)work;
    struct u8_list out = {};
    EXTEND(&out, iter);
    return out;
}

// work.rs:235-242
struct u8_option_list work_collect_u8_option(struct work_work *work, struct u8_option_list iter) {
    (void)work;
    struct u8_option_list out = {};
    EXTEND(&out, iter);
    return out;
}
