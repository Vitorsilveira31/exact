// layout/block/src/shaper.rs
#include "layout-block.h"

enum : size_t { GLYPHS_A_POLL = 4096 };

static void batch_shaper_em_set(struct batch_shaper *self, struct font_instance font, float size);

// shaper.rs:25-33
struct preparation_reply preparation_reply_new(struct node_key node, struct fragment_arena releases) {
    return (struct preparation_reply){.node = node, .releases = releases};
}

// shaper.rs:34-38
struct frame_step_option preparation_reply_take_post(struct preparation_reply *self) {
    bool posted = self->posted;
    self->posted = false;
    if (!posted)
        return (struct frame_step_option){};
    return (struct frame_step_option){true, {.kind = FRAME_STEP_SHAPE, .shape = TAKE(&self->outgoing)}};
}

// shaper.rs:39-47
bool preparation_reply_receive(struct preparation_reply *self,
                               struct shaped_run_shared_shape_failure_result_list results) {
    size_t start = self->answers.count;
    for (size_t i = start; i < results.count && i < start + 32; i++)
        PUSH(&self->answers, shaped_run_shared_shape_failure_result_clone(&results.at[i]));
    return self->answers.count == results.count;
}

// shaper.rs:51-54
void preparation_reply_drop(struct preparation_reply *self) {
    fragment_arena_retire_values_node_key_shape_input_pair(&self->releases, TAKE(&self->outgoing));
    fragment_arena_retire_values_shaped_run_shared_shape_failure_result(&self->releases,
                                                                        TAKE(&self->answers));
}

// shaper.rs:69-77
struct copying copying_new(struct shape_input input, struct shaped_run *from) {
    struct copying copying = {.input = input, .from = from};
    copying.flags.at[0].some = from->unsafe_to_break.some;
    copying.flags.at[1].some = from->unsafe_to_concat.some;
    return copying;
}

// Copies the glyphs of `from` that `to` lacks, at most GLYPHS_A_POLL of them; whether `to` is whole.
static bool glyphs_part(struct glyph_list *to, const struct glyph_list *from) {
    size_t more = from->count - to->count;
    if (more > GLYPHS_A_POLL)
        more = GLYPHS_A_POLL;
    EXTEND(to, SUBLIST(*from, to->count, to->count + more));
    return to->count == from->count;
}

// The same for one safety flag list.
static bool flags_part(struct bool_list *to, const struct bool_list *from) {
    size_t more = from->count - to->count;
    if (more > GLYPHS_A_POLL)
        more = GLYPHS_A_POLL;
    EXTEND(to, SUBLIST(*from, to->count, to->count + more));
    return to->count == from->count;
}

// shaper.rs:79-100
struct shaped_run_option copying_step(struct copying *self) {
    bool whole = glyphs_part(&self->glyphs, &self->from->glyphs);
    const struct bool_list_option from[2] = {self->from->unsafe_to_break, self->from->unsafe_to_concat};
    for (size_t k = 0; k < 2; k++) {
        if (self->flags.at[k].some && from[k].some)
            whole &= flags_part(&self->flags.at[k].value, &from[k].value);
    }
    if (!whole)
        return (struct shaped_run_option){};
    struct bool_list_option_x2 flags = TAKE(&self->flags);
    return (struct shaped_run_option){true,
                                      {
                                          .glyphs = TAKE(&self->glyphs),
                                          .font = self->from->font,
                                          .unsafe_to_break = flags.at[0],
                                          .unsafe_to_concat = flags.at[1],
                                      }};
}

// shaper.rs:119-128
struct failed_run failed_run_new(struct shape_input input, struct deterministic_shaper shaper) {
    return (struct failed_run){.input = input, .shaper = shaper, .at = input.target.start};
}

// The largest character boundary at or before `at`, and the smallest one at or after it.
static size_t floor_boundary(struct slice text, size_t at) {
    if (at >= text.length)
        return text.length;
    while (!slice_is_boundary(text, at))
        at--;
    return at;
}

static size_t ceil_boundary(struct slice text, size_t at) {
    if (at >= text.length)
        return text.length;
    while (!slice_is_boundary(text, at))
        at++;
    return at;
}

// shaper.rs:130-188
struct shaped_run_option failed_run_step(struct failed_run *self) {
    struct slice text = shape_paragraph_as_str(&self->input.paragraph);
    const struct size_range *target = &self->input.target;
    if (!self->result.some) {
        size_t reach = self->at + FALLBACK_BYTES_PER_POLL;
        size_t end = floor_boundary(text, reach < target->end ? reach : target->end);
        self->count += slice_characters(slice_range(text, self->at, end));
        self->at = end;
        if (end == target->end) {
            self->at = self->input.level.value % 2 == 0 ? target->start : target->end;
            self->result = (struct shaped_run_builder_option){.some = true};
        }
        return (struct shaped_run_option){};
    }
    struct shaped_run_builder *result = &self->result.value;
    bool forward = self->input.level.value % 2 == 0;
    size_t start, end;
    if (forward) {
        size_t reach = self->at + FALLBACK_BYTES_PER_POLL;
        start = self->at;
        end = floor_boundary(text, reach < target->end ? reach : target->end);
    } else {
        size_t back = self->at > FALLBACK_BYTES_PER_POLL ? self->at - FALLBACK_BYTES_PER_POLL : 0;
        start = ceil_boundary(text, back > target->start ? back : target->start);
        end = self->at;
    }
    struct shape_request request = shape_input_request(&self->input);
    request.target = (struct size_range){start, end};
    struct shaped_run part = deterministic_shaper_shape(&self->shaper, &request);
    EXTEND(&result->glyphs, part.glyphs);
    struct bool_list_option flags[2] = {part.unsafe_to_break, part.unsafe_to_concat};
    for (size_t k = 0; k < 2; k++) {
        if (!flags[k].some)
            UNREACHABLE("deterministic shaping supplies safety flags");
        EXTEND(&result->flags.at[k], flags[k].value);
    }
    self->at = forward ? end : start;
    if (result->glyphs.count != self->count)
        return (struct shaped_run_option){};
    struct shaped_run_builder builder = TAKE(&self->result).value;
    return (struct shaped_run_option){true,
                                      {
                                          .font = self->input.font,
                                          .glyphs = builder.glyphs,
                                          .unsafe_to_break = {true, builder.flags.at[0]},
                                          .unsafe_to_concat = {true, builder.flags.at[1]},
                                      }};
}

// shaper.rs:217-222
struct f32_option batch_shaper_em_get(const struct batch_shaper *self, struct font_instance font) {
    if (self->em0.some && font_instance_equal(self->em0.value.first, font))
        return (struct f32_option){true, self->em0.value.second};
    float *size = font_instance_f32_map_get(self->em, font);
    return size ? (struct f32_option){true, *size} : (struct f32_option){};
}

// shaper.rs:224-232
static void batch_shaper_em_set(struct batch_shaper *self, struct font_instance font, float size) {
    if (!self->em0.some || font_instance_equal(self->em0.value.first, font))
        self->em0 = (struct font_instance_f32_pair_option){true, {font, size}};
    else
        font_instance_f32_map_put(&self->em, font, size);
}

static uint64_t u64_rotate_left(uint64_t n, unsigned by) {
    return (n << by) | (n >> (64 - by));
}

// shaper.rs:233-251
size_t batch_shaper_configure(struct batch_shaper *self, struct style_text_style_list styles, size_t at,
                              struct env_revision env, struct epoch epoch) {
    if (at == 0)
        self->revision = u64_rotate_left(env.value, 29) ^ epoch.value;
    size_t end = at + 32 < styles.count ? at + 32 : styles.count;
    if (at > end)
        panic(format("slice index starts at {} but ends at {}", at, end));
    for (size_t i = at; i < end; i++) {
        const struct style_text_style *s = &styles.at[i];
        batch_shaper_em_set(self, s->font.font, s->font.size);
        self->revision = u64_rotate_left(self->revision, 7) ^ float_bits(s->font.size) ^ s->font.weight;
    }
    return end;
}

// shaper.rs:252-256
struct deterministic_shaper batch_shaper_deterministic(const struct batch_shaper *self,
                                                       struct font_instance font) {
    struct f32_option em = batch_shaper_em_get(self, font);
    return (struct deterministic_shaper){em.some ? em.value : 16.0f};
}

// shaper.rs:257-265
void batch_shaper_answer(struct batch_shaper *self, struct shape_input input,
                         struct shaped_run_shared_shape_failure_result result) {
    if (result.ok && !batch_shaper_em_get(self, result.value->font).some) {
        struct f32_option size = batch_shaper_em_get(self, input.font);
        batch_shaper_em_set(self, result.value->font, size.some ? size.value : 16.0f);
    }
    struct shaped_run_shared_shape_failure_result_option *slot =
        shape_input_shaped_run_shared_shape_failure_result_option_map_get(self->ready, input);
    if (!slot)
        UNREACHABLE("requested run");
    *slot = (struct shaped_run_shared_shape_failure_result_option){true, result};
}

// shaper.rs:266-272
void batch_shaper_deliver(struct batch_shaper *self,
                          struct shaped_run_shared_shape_failure_result_list runs) {
    if (self->pending.count != runs.count)
        panic(format("assertion `left == right` failed\n  left: {}\n right: {}", self->pending.count,
                     runs.count));
    for (size_t i = 0; i < runs.count; i++) {
        struct shape_input *next = POP_FRONT(&self->pending);
        if (!next)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        struct shape_input input = *next;
        batch_shaper_answer(self, input, shaped_run_shared_shape_failure_result_clone(&runs.at[i]));
    }
}

// shaper.rs:273-275
struct frame_step batch_shaper_batch(const struct batch_shaper *self, struct node_key node) {
    struct node_key_shape_input_pair_list shape = {};
    EACH (input, self->pending)
        PUSH(&shape, ((struct node_key_shape_input_pair){node, shape_input_clone(input)}));
    return (struct frame_step){.kind = FRAME_STEP_SHAPE, .shape = shape};
}

static bool same_text(struct slice a, struct slice b) {
    return a.at == b.at && a.length == b.length;
}

// shaper.rs:276-292
struct shape_input batch_shaper_input(const struct batch_shaper *self, const struct shape_request *r) {
    struct shape_paragraph paragraph = r->shared && same_text(shape_paragraph_as_str(r->shared), r->paragraph)
                                           ? shape_paragraph_clone(r->shared)
                                           : shape_paragraph_from_slice(r->paragraph);
    return (struct shape_input){
        .paragraph = paragraph,
        .target = size_range_clone(r->target),
        .context = size_range_clone(r->context),
        .font = r->font,
        .features = r->features,
        .level = r->level,
        .script = r->script,
        .lang = r->lang,
        .metric_revision = self->revision,
    };
}

// shaper.rs:293-302
void batch_shaper_queue(struct batch_shaper *self, struct shape_input input) {
    bool fresh = false;
    shape_input_shaped_run_shared_shape_failure_result_option_map_entry(&self->ready,
                                                                        shape_input_clone(&input), &fresh);
    if (!fresh)
        return;
    if (self->preparation)
        PUSH(&self->preparation->outgoing,
             ((struct node_key_shape_input_pair){self->preparation->node, shape_input_clone(&input)}));
    PUSH(&self->pending, input);
}

// shaper.rs:305-310
void batch_shaper_drop(struct batch_shaper *self) {
    if (!self->releases.some)
        return;
    struct shape_input_shaped_run_shared_shape_failure_result_option_map ready = TAKE(&self->ready);
    struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list pairs = {};
    EACH (entry, ready)
        PUSH(&pairs, ((struct shape_input_shaped_run_shared_shape_failure_result_option_pair){entry->key,
                                                                                              entry->value}));
    fragment_arena_retire_values_shape_input_shaped_run_shared_shape_failure_result_option_pair(
        &self->releases.value, pairs);
    fragment_arena_retire_values_shape_input(&self->releases.value, TAKE(&self->pending));
}
