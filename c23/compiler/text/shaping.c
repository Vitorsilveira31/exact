// text/engine/src/shaping.rs
#include "text.h"

static struct shape_request shaping_plain_request(const struct shape_paragraph *text,
                                                  const struct itemize_run *run,
                                                  const struct style_text_style *style,
                                                  struct size_range range, struct font_instance font);
static bool shaping_has_no_hidden(struct slice slice, struct work_work *work);

// The bytes of a character in UTF-8 (`char::len_utf8`).
static size_t shaping_utf8_len(uint32_t ch) {
    return ch < 0x80 ? 1 : ch < 0x800 ? 2 : ch < 0x10000 ? 3 : 4;
}

// The text of `range` when both of its ends are character boundaries (`str::get`).
static bool shaping_range_text(const struct shape_paragraph *text, struct size_range range,
                               struct slice *out) {
    struct slice whole = shape_paragraph_as_str(text);
    if (range.start > range.end || range.end > whole.length)
        return false;
    if (!slice_is_boundary(whole, (uint32_t)range.start) || !slice_is_boundary(whole, (uint32_t)range.end))
        return false;
    *out = slice_range(whole, (uint32_t)range.start, (uint32_t)range.end);
    return true;
}

// shaping.rs:11-24
struct shape_input shaping_block_ellipsis(const struct style_text_style *style, uint64_t revision) {
    struct slice text = TEXT("…");
    return (struct shape_input){
        .paragraph = shape_paragraph_from_slice(text),
        .target = {0, text.length},
        .context = {0, text.length},
        .font = font_instance_at_size(style->font.font, style->font.size),
        .features = style->font.features,
        .level = {0},
        .script = {GEN_SCRIPT_SCRIPT_COMMON},
        .lang = style->lang,
        .metric_revision = revision,
    };
}

// shaping.rs:51-57
bool shaping_cursive(const struct itemize_run *run) {
    switch (run->script) {
    case GEN_SCRIPT_SCRIPT_ARABIC:
    case GEN_SCRIPT_SCRIPT_HANIFI_ROHINGYA:
    case GEN_SCRIPT_SCRIPT_MANDAIC:
    case GEN_SCRIPT_SCRIPT_MONGOLIAN:
    case GEN_SCRIPT_SCRIPT_NKO:
    case GEN_SCRIPT_SCRIPT_PHAGS_PA:
    case GEN_SCRIPT_SCRIPT_SYRIAC:
        return true;
    default:
        return false;
    }
}

// shaping.rs:59-66
bool shaping_joining_run(const struct itemize_run *run) {
    if (shaping_cursive(run))
        return true;
    switch (run->script) {
    case GEN_SCRIPT_SCRIPT_MANICHAEAN:
    case GEN_SCRIPT_SCRIPT_PSALTER_PAHLAVI:
    case GEN_SCRIPT_SCRIPT_ADLAM:
    case GEN_SCRIPT_SCRIPT_SOGDIAN:
    case GEN_SCRIPT_SCRIPT_OLD_UYGHUR:
        return true;
    default:
        return false;
    }
}

// shaping.rs:69-76
bool shaping_letter_spaced(const struct itemize_run *run, uint32_t base) {
    if (shaping_cursive(run))
        return base == ' ' || base == 0xa0;
    // A standalone variation selector or combining grapheme joiner takes no gap.
    return !shaping_hidden(base) && base != 0x34f && !(base >= 0xfe00 && base <= 0xfe0f)
           && !(base >= 0xe0100 && base <= 0xe01ef);
}

// shaping.rs:79-81
bool shaping_hidden(uint32_t c) {
    return c == 0xad || c == 0x200b || c == 0x2060 || c == 0xfeff || c == 0x61c || c == 0x200e || c == 0x200f
           || (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069);
}

// shaping.rs:101-119
static struct shape_request shaping_plain_request(const struct shape_paragraph *text,
                                                  const struct itemize_run *run,
                                                  const struct style_text_style *style,
                                                  struct size_range range, struct font_instance font) {
    return (struct shape_request){
        .paragraph = shape_paragraph_as_str(text),
        .shared = text,
        .context = range,
        .target = range,
        .font = font,
        .features = style->font.features,
        .level = run->level,
        .script = (struct shaper_script){run->script},
        .lang = style->lang,
    };
}

// shaping.rs:121-136
static bool shaping_has_no_hidden(struct slice slice, struct work_work *work) {
    for (uint32_t start = 0; start < slice.length; start += 256) {
        uint32_t end = start + 256 < slice.length ? start + 256 : slice.length;
        if (!work_is_ascii(slice_range(slice, start, end), work)) {
            // Every preceding chunk was ASCII, so this is a scalar boundary.
            for (uint32_t at = start; at < slice.length;) {
                if (shaping_hidden(next_code_point(slice, &at)))
                    return false;
            }
            break;
        }
    }
    return true;
}

// shaping.rs:138-205
bool shaping_isolated_steps(struct shaper *shaper, const struct shape_paragraph *text,
                            const struct itemize_run *run, const struct style_text_style *style,
                            struct size_range range, struct shaping_edges edges, struct work_work *work,
                            struct shaped_run *out, enum shape_failure *error) {
    if (!edges.join_start && !edges.join_end) {
        struct slice slice;
        if (shaping_range_text(text, range, &slice) && shaping_has_no_hidden(slice, work)) {
            struct font_instance font = run->font;
            for (int attempt = 0; attempt < 2; attempt++) {
                struct shape_request request = shaping_plain_request(text, run, style, range, font);
                if (!shape_request_is_valid(&request)) {
                    *error = SHAPE_FAILURE_INVALID_REPLY;
                    return false;
                }
                struct shaped_run reply = {};
                for (;;) {
                    if (!work->can_wait_for_shaping) {
                        reply = shaper->shape(shaper->self, &request);
                        break;
                    }
                    struct shaped_run_option polled = shaper->poll_shape(shaper->self, &request);
                    if (polled.some) {
                        reply = polled.value;
                        break;
                    }
                }
                struct u32_option previous = {};
                for (uint32_t i = 0; i < reply.glyphs.count; i++) {
                    struct glyph glyph = reply.glyphs.at[i];
                    if (!shape_request_accepts_glyph(&request, glyph, previous)) {
                        *error = SHAPE_FAILURE_INVALID_REPLY;
                        return false;
                    }
                    previous = (struct u32_option){true, glyph.cluster};
                }
                if (attempt == 0 && !font_instance_equal(reply.font, font)) {
                    font = reply.font;
                    continue;
                }
                *out = reply;
                return true;
            }
        }
    }
    struct isolated_shape shape = isolated_shape_new(run, style, range, range, edges);
    for (;;) {
        struct shaped_run_shape_failure_result_option_bool_pair step =
            isolated_shape_step(&shape, shaper, text, !work->can_wait_for_shaping);
        if (step.first.some) {
            if (!step.first.value.ok) {
                *error = step.first.value.error;
                return false;
            }
            *out = step.first.value.value;
            return true;
        }
    }
}

// The visitor of `collect_request`: hands the request to the collector and never delivers a run.
struct shaping_collect_context {
    struct collect_shapes *collector;
    bool collected;
};

static struct shaped_run_option shaping_collect_one(void *context, const struct shape_request *request) {
    struct shaping_collect_context *c = context;
    c->collector->collect(c->collector->self, request);
    c->collected = true;
    return (struct shaped_run_option){};
}

// shaping.rs:208-242
void shaping_collect_request(struct collect_shapes *collector, const struct shape_paragraph *text,
                             const struct itemize_run *run, const struct style_text_style *style,
                             struct size_range range, struct shaping_edges edges, struct work_work *work) {
    if (!edges.join_start && !edges.join_end) {
        struct slice slice;
        if (shaping_range_text(text, range, &slice)) {
            struct shape_request request = shaping_plain_request(text, run, style, range, run->font);
            if (!shape_request_is_valid(&request))
                return;
            if (shaping_has_no_hidden(slice, work)) {
                collector->collect(collector->self, &request);
                return;
            }
        }
    }
    struct shaping_collect_context c = {collector, false};
    struct isolated_shape shape = isolated_shape_new(run, style, range, range, edges);
    for (;;) {
        c.collected = false;
        struct shaped_run_shape_failure_result_option step =
            isolated_shape_advance(&shape, shape_paragraph_as_str(text), text, shaping_collect_one, &c);
        if (c.collected || step.some)
            return;
    }
}

// shaping.rs:260-266
void shape_buffer_push(struct shape_buffer *self, uint32_t ch, struct u32_option source) {
    shape_paragraph_push(&self->text, ch);
    // `NonZeroU32::new(byte + 1)`: a sum that wraps to zero has no source.
    struct u32_option stored = {};
    if (source.some && source.value + 1 != 0)
        stored = (struct u32_option){true, source.value + 1};
    PUSH(&self->sources, stored);
    for (size_t i = 1; i < shaping_utf8_len(ch); i++)
        PUSH(&self->sources, (struct u32_option){});
}

// shaping.rs:287-310
struct isolated_shape isolated_shape_new(const struct itemize_run *run, const struct style_text_style *style,
                                         struct size_range target, struct size_range selected,
                                         struct shaping_edges edges) {
    return (struct isolated_shape){
        .cursor = target.start,
        .target = target,
        .selected = selected,
        .edges = edges,
        .font = run->font,
        .level = run->level,
        .script = (struct shaper_script){run->script},
        .lang = style->lang,
        .features = style->font.features,
        .stage = SHAPE_STAGE_START,
    };
}

// shaping.rs:312-328
struct shape_request isolated_shape_request(const struct isolated_shape *self, struct slice text) {
    struct slice paragraph = text;
    struct size_range target = self->target;
    const struct shape_paragraph *shared = nullptr;
    if (self->buffer.some) {
        paragraph = shape_paragraph_as_str(&self->buffer.value.text);
        target = (struct size_range){0, paragraph.length};
        shared = &self->buffer.value.text;
    }
    return (struct shape_request){
        .paragraph = paragraph,
        .shared = shared,
        .context = target,
        .target = target,
        .font = self->font,
        .features = self->features,
        .level = self->level,
        .script = self->script,
        .lang = self->lang,
    };
}

// shaping.rs:330-341
void isolated_shape_build(struct isolated_shape *self) {
    struct shape_buffer buffer = shape_buffer_default();
    if (self->edges.join_start)
        shape_buffer_push(&buffer, 0x200d, (struct u32_option){});
    self->cursor = self->target.start;
    self->buffer = (struct shape_buffer_option){true, buffer};
    self->stage = SHAPE_STAGE_BUILD;
}

// The host's reply for one request of `IsolatedShape::step`, and whether it was pending.
struct shaping_step_context {
    struct shaper *shaper;
    bool synchronous;
    bool waiting;
};

static struct shaped_run_option shaping_step_request(void *context, const struct shape_request *request) {
    struct shaping_step_context *c = context;
    struct shaped_run_option reply = {};
    if (c->synchronous)
        reply = (struct shaped_run_option){true, c->shaper->shape(c->shaper->self, request)};
    else
        reply = c->shaper->poll_shape(c->shaper->self, request);
    c->waiting = !reply.some;
    return reply;
}

// shaping.rs:343-360
struct shaped_run_shape_failure_result_option_bool_pair isolated_shape_step(
    struct isolated_shape *self, struct shaper *shaper, const struct shape_paragraph *text,
    bool synchronous) {
    struct shaping_step_context context = {shaper, synchronous, false};
    struct shaped_run_shape_failure_result_option progress =
        isolated_shape_advance(self, shape_paragraph_as_str(text), text, shaping_step_request, &context);
    return (struct shaped_run_shape_failure_result_option_bool_pair){progress, context.waiting};
}
