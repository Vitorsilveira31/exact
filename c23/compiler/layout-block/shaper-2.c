// layout/block/src/shaper.rs
#include "layout-block.h"
#include "../layout/job/shape-sync.h"

enum : size_t { GLYPHS_A_POLL = 4096 };
enum : size_t { SHAPER_TEXT_A_POLL = 65536 };

// `Range::len` of a range of bytes: zero when it is empty.
static size_t batch_shaper_range_len(struct size_range r) {
    return r.start < r.end ? r.end - r.start : 0;
}

// `n as u32` of a float: truncates, saturates at both ends, and NaN gives 0.
static uint32_t batch_shaper_u32_of_float(float n) {
    if (!(n > 0))
        return 0;
    if (n >= 4294967296.0f)
        return UINT32_MAX;
    return (uint32_t)n;
}

static struct shaped_run_shared_shape_failure_result_option *batch_shaper_ready_slot(
    const struct batch_shaper *self, struct shape_input input) {
    return shape_input_shaped_run_shared_shape_failure_result_option_map_get(self->ready, input);
}

// shaper.rs:313-321
void batch_shaper_reserve(struct batch_shaper *self, size_t runs) {
    if (!self->preparation)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    (void)runs;
}

// shaper.rs:322-324
void batch_shaper_collect(struct batch_shaper *self, const struct shape_request *r) {
    batch_shaper_queue(self, batch_shaper_input(self, r));
}

// shaper.rs:325-344
bool batch_shaper_poll_batch(struct batch_shaper *self) {
    struct preparation_reply *io = self->preparation;
    if (!io)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    if (io->outgoing.count) {
        // Preparation runs on the caller's stack. It must service the batch before
        // polling again because the enclosing layout job cannot resume yet.
        struct node_key_shape_input_pair_list batch = TAKE(&io->outgoing);
        io->posted = false;
        EACH (request, batch)
            PUSH(&io->answers, layout_shape_sync(self->services, &request->second));
    }
    for (int i = 0; i < 32; i++) {
        struct shaped_run_shared_shape_failure_result *answer = POP_FRONT(&io->answers);
        if (!answer)
            break;
        struct shape_input *input = POP_FRONT(&self->pending);
        if (!input)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        batch_shaper_answer(self, *input, *answer);
    }
    return !self->pending.count;
}

// shaper.rs:347-349
struct collect_shapes *batch_shaper_collector(struct batch_shaper *self) {
    return BOX(batch_shaper_as_collect_shapes(self));
}

// shaper.rs:350-370
struct shape_paragraph_option_option batch_shaper_poll_text(struct batch_shaper *self,
                                                            const struct shape_paragraph *shown) {
    if (!self->text.some)
        self->text = (struct shape_paragraph_option){true, shape_paragraph_clone(shown)};
    struct shape_paragraph *held = &self->text.value;
    struct slice new_text = shape_paragraph_as_str(shown);
    struct slice old_text = shape_paragraph_as_str(held);
    size_t new_len = new_text.length;
    size_t end = self->compared + SHAPER_TEXT_A_POLL;
    if (end > new_len)
        end = new_len;
    size_t from = self->compared < end ? self->compared : end;
    bool same = shape_paragraph_ptr_eq(held, shown);
    bool equal = same
                 || (shape_paragraph_hash(held) == shape_paragraph_hash(shown) && new_len == old_text.length
                     && slice_equal(slice_range(new_text, (uint32_t)from, (uint32_t)end),
                                    slice_range(old_text, (uint32_t)from, (uint32_t)end)));
    if (equal && end < new_len && !same) {
        self->compared = end;
        return (struct shape_paragraph_option_option){};
    }
    self->compared = 0;
    if (equal)
        return (struct shape_paragraph_option_option){true, {true, shape_paragraph_clone(held)}};
    // Another text: the runs asked for from here on are of this one.
    self->text = (struct shape_paragraph_option){true, shape_paragraph_clone(shown)};
    return (struct shape_paragraph_option_option){true, {}};
}

// shaper.rs:371-423
struct shaped_run_option batch_shaper_poll_shape(struct batch_shaper *self, const struct shape_request *r) {
    if (self->pending.count && (!self->preparation || !batch_shaper_poll_batch(self)))
        return (struct shaped_run_option){};
    struct shape_input input = batch_shaper_input(self, r);
    if (self->failed) {
        struct shaped_run_option poll = failed_run_step(self->failed);
        if (poll.some)
            self->failed = nullptr;
        return poll;
    }
    if (batch_shaper_range_len(input.target) > FALLBACK_BYTES_PER_POLL) {
        struct shaped_run_shared_shape_failure_result_option *slot = batch_shaper_ready_slot(self, input);
        if (slot && slot->some && !slot->value.ok) {
            struct deterministic_shaper shaper = batch_shaper_deterministic(self, input.font);
            self->failed = BOX(failed_run_new(input, shaper));
            return (struct shaped_run_option){};
        }
    }
    if (self->copying && !shape_input_equal(&self->copying->input, &input))
        self->copying = nullptr;
    if (!self->copying) {
        struct shaped_run_shared_shape_failure_result_option *slot = batch_shaper_ready_slot(self, input);
        if (slot && slot->some && slot->value.ok && slot->value.value->glyphs.count > GLYPHS_A_POLL) {
            self->copying = BOX(copying_new(input, SHARE(slot->value.value)));
            return (struct shaped_run_option){};
        }
    }
    if (self->copying) {
        struct shaped_run_option step = copying_step(self->copying);
        if (!step.some)
            return (struct shaped_run_option){};
        self->copying = nullptr;
        return (struct shaped_run_option){true, step.value};
    }
    struct shaped_run run = batch_shaper_shape(self, r);
    if (!self->pending.count)
        return (struct shaped_run_option){true, run};
    if (self->preparation)
        self->preparation->posted = true;
    return (struct shaped_run_option){};
}

// shaper.rs:425-441
struct shaped_run batch_shaper_shape(struct batch_shaper *self, const struct shape_request *r) {
    struct shape_input input = batch_shaper_input(self, r);
    struct shaped_run_shared_shape_failure_result_option *slot = batch_shaper_ready_slot(self, input);
    if (slot && slot->some) {
        if (slot->value.ok)
            return shaped_run_clone(slot->value.value);
    } else {
        batch_shaper_queue(self, input);
        return (struct shaped_run){.font = r->font};
    }
    struct deterministic_shaper shaper = batch_shaper_deterministic(self, r->font);
    return deterministic_shaper_shape(&shaper, r);
}

// The whole pixels of a face metric, ties rounded down.
static uint32_t batch_shaper_pixels(float n) {
    uint32_t whole = batch_shaper_u32_of_float(n);
    uint32_t up = n - (float)whole > 0.5f;
    return whole > UINT32_MAX - up ? UINT32_MAX : whole + up;
}

// shaper.rs:442-482
struct font_metrics batch_shaper_metrics(struct batch_shaper *self, struct font_instance font) {
    if (self->metrics0.some && font_instance_equal(self->metrics0.value.first, font))
        return self->metrics0.value.second;
    struct font_metrics *known = font_instance_font_metrics_map_get(self->metrics, font);
    if (known)
        return *known;
    struct font_metrics metrics;
    if (self->services) {
        struct shaper *host = self->services;
        metrics = host->metrics(host->self, font);
    } else {
        struct deterministic_shaper shaper = batch_shaper_deterministic(self, font);
        metrics = deterministic_shaper_metrics(&shaper, font);
    }
    if (isnan(metrics.ascent) || isnan(metrics.descent)) {
        // The synchronous metrics callback cannot return a refusal.
        self->undefined_metrics = true;
    } else if (self->vertical_orientation.some) {
        // Chrome rounds ties down for each face metric. A central
        // baseline leaves the extra pixel of an odd height on the right.
        uint32_t over = batch_shaper_pixels(metrics.ascent);
        uint32_t under = batch_shaper_pixels(metrics.descent);
        if (self->vertical_orientation.value == TEXT_ORIENTATION_MIXED) {
            uint32_t height = over > UINT32_MAX - under ? UINT32_MAX : over + under;
            over = height / 2 + height % 2;
            under = height / 2;
        }
        metrics.ascent = (float)over;
        metrics.descent = (float)under;
    }
    if (!self->metrics0.some)
        self->metrics0 = (struct font_instance_font_metrics_pair_option){true, {font, metrics}};
    else
        font_instance_font_metrics_map_put(&self->metrics, font, metrics);
    return metrics;
}

// shaper.rs:483-493
struct size_range_font_instance_pair_list batch_shaper_fallback(struct batch_shaper *self, struct slice text,
                                                                const struct style_font_style *style,
                                                                struct lang lang) {
    if (self->services) {
        struct shaper *host = self->services;
        return host->fallback(host->self, text, style, lang);
    }
    struct size_range_font_instance_pair_list out = {};
    struct size_range_font_instance_pair pair = {{0, text.length}, style->font};
    PUSH(&out, pair);
    return out;
}

// shaper.rs:494-498
bool batch_shaper_fallback_is_edit_local(const struct batch_shaper *self) {
    return !self->services || self->services->fallback_is_edit_local(self->services->self);
}

// shaper.rs:499-503
size_t batch_shaper_fallback_window_limit(const struct batch_shaper *self) {
    if (!self->services)
        return SIZE_MAX;
    size_t limit = self->services->fallback_window_limit(self->services->self);
    return limit < FALLBACK_BYTES_PER_POLL ? limit : FALLBACK_BYTES_PER_POLL;
}

// shaper.rs:504-516
struct size_range_font_instance_pair_list batch_shaper_fallback_window(struct batch_shaper *self,
                                                                       struct slice text,
                                                                       struct size_range target,
                                                                       const struct style_font_style *style,
                                                                       struct lang lang) {
    if (self->services) {
        struct shaper *host = self->services;
        return host->fallback_window(host->self, text, target, style, lang);
    }
    struct size_range_font_instance_pair_list out = {};
    struct size_range_font_instance_pair pair = {{0, batch_shaper_range_len(target)}, style->font};
    PUSH(&out, pair);
    return out;
}

// shaper.rs:517-521
struct segmentation_option batch_shaper_word_boundaries(struct batch_shaper *self, struct slice text,
                                                        struct lang lang) {
    if (!self->services)
        return (struct segmentation_option){};
    return self->services->word_boundaries(self->services->self, text, lang);
}

// shaper.rs:522-531
struct shaper_capabilities batch_shaper_capabilities(const struct batch_shaper *self) {
    if (self->services)
        return self->services->capabilities(self->services->self);
    return (struct shaper_capabilities){
        .range_in_context = true,
        .unsafe_to_break = true,
        .unsafe_to_concat = true,
    };
}
