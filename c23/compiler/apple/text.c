// apple/src/text.rs
#include "apple.h"

// What stands between the words of a run and the tag of their language.
#define LANGUAGE_MARK TEXT("﷑")

static struct measure_paragraph_f32_pair text_fill_styled(
    const struct text_measure_request *r, uint32_t field, void (*push_run)(void *context, struct measure_run),
    void *push_run_context, struct u32_u32_pair (*push)(void *context, struct slice), void *push_context);
static size_t text_default_arena_size(const struct text_measure_request *r);
static struct measure_run_list_measure_paragraph_u8_list_f32_tuple text_styled_measurement(
    const struct text_measure_request *r, uint32_t field);

// text.rs:14-40
struct resolved_style text_style(struct schema_text_text_style s,
                                 struct u32_u32_pair (*push)(void *context, struct slice), void *context) {
    struct slice variations = font_variations_is_empty(&s.font_variations)
                                  ? TEXT("normal")
                                  : font_variations_css(&s.font_variations);
    struct slice features =
        font_features_is_empty(&s.font_features) ? TEXT("normal") : font_features_css(&s.font_features);
    struct u32_u32_pair variations_at = push(context, variations);
    struct u32_u32_pair features_at = push(context, features);
    return (struct resolved_style){
        .size = s.font_size,
        .weight = s.font_weight,
        .slant = s.font_style,
        .stretch = s.font_stretch,
        .optical = s.font_optical_sizing,
        .family = s.font_family,
        .line_height_set = s.line_height.some,
        .line_height = s.line_height.some ? s.line_height.value : 0,
        .spacing = s.letter_spacing,
        .numeric = s.font_variant_numeric,
        .ligatures = s.font_variant_ligatures,
        .bold = s.bold_text,
        .variations_offset = variations_at.first,
        .variations_count = variations_at.second,
        .features_offset = features_at.first,
        .features_count = features_at.second,
    };
}

// text.rs:47-50
// The tag of a run in a build whose Swift code takes it off the words. A run without words needs
// none, and its count stays zero.
struct slice_option text_language(const struct text_run *run) {
    bool linked = EXACT_TEXT_LANGUAGE || !EXACT_CORE_PRODUCT;
    struct slice tag = text_language_tag(run->style.language);
    if (!linked || !tag.length || !run->text.length)
        return (struct slice_option){};
    return (struct slice_option){true, tag};
}

// text.rs:52-98
static struct measure_paragraph_f32_pair text_fill_styled(
    const struct text_measure_request *r, uint32_t field, void (*push_run)(void *context, struct measure_run),
    void *push_run_context, struct u32_u32_pair (*push)(void *context, struct slice), void *push_context) {
    EACH (run, r->runs) {
        struct u32_u32_pair text_at = push(push_context, run->text);
        uint32_t text_count = text_at.second;
        struct slice_option tag = text_language(run);
        if (tag.some) {
            text_count += push(push_context, LANGUAGE_MARK).second;
            text_count += push(push_context, tag.value).second;
        }
        push_run(push_run_context,
                 (struct measure_run){text_style(run->style, push, push_context), text_at.first, text_count});
    }
    const struct paragraph *p = &r->paragraph;
    struct measure_paragraph paragraph = {
        .strut = text_style(p->strut, push, push_context),
        .markup = p->markup,
        .direction = p->direction,
        .alignment = p->text_align,
        .clamp = p->line_clamp,
        .overflow = p->text_overflow,
        .wrap = p->overflow_wrap,
        .whitespace = p->white_space,
        .wrap_style = p->text_wrap_style,
        .indent = p->text_indent,
        .hyphens = p->hyphens,
        .trim = p->text_box_trim,
        .edge = p->text_box_edge,
        .field = field,
    };
    float width = INFINITY;
    switch (r->width.kind) {
    case AXIS_OFFER_DEFINITE:
        width = r->width.definite == 0 ? 0 : r->width.definite;
        break;
    case AXIS_OFFER_MIN_CONTENT:
        // Existing callbacks see zero. UIKit uses the sign to distinguish
        // min-content from a definite zero without changing the callback.
        width = p->white_space == WHITE_SPACE_NOWRAP || p->white_space == WHITE_SPACE_PRE ? INFINITY : -0.f;
        break;
    case AXIS_OFFER_MAX_CONTENT:
        width = INFINITY;
        break;
    }
    return (struct measure_paragraph_f32_pair){paragraph, width};
}

// text.rs:101-103
struct scene_metrics platform_styled_measure_measure(const struct platform_styled_measure *self,
                                                     const struct text_measure_request *r) {
    return platform_styled_measure_request(self, r, 0);
}

// text.rs:104-106
struct scene_metrics platform_styled_measure_measure_single_line_field(
    const struct platform_styled_measure *self, const struct text_measure_request *r) {
    return platform_styled_measure_request(self, r, 1);
}

// text.rs:107-109
struct scene_metrics platform_styled_measure_measure_field(const struct platform_styled_measure *self,
                                                           const struct text_measure_request *r) {
    return platform_styled_measure_request(self, r, 2);
}

// text.rs:110-112
struct scene_metrics platform_styled_measure_measure_bare_field(const struct platform_styled_measure *self,
                                                                const struct text_measure_request *r) {
    return platform_styled_measure_request(self, r, 3);
}

// text.rs:115-124
static size_t text_default_arena_size(const struct text_measure_request *r) {
    // Both font properties use "normal" for each run and the paragraph strut.
    size_t total = 2 * (size_t)TEXT("normal").length * (r->runs.count + 1);
    EACH (run, r->runs) {
        struct slice_option tag = text_language(run);
        total += run->text.length + (tag.some ? LANGUAGE_MARK.length + tag.value.length : 0);
    }
    return total;
}

// The two closures of `styled_measurement` (text.rs:134-143) as functions that take their context.
static void text_push_run(void *context, struct measure_run run) {
    struct measure_run_list *runs = context;
    PUSH(runs, run);
}

static struct u32_u32_pair text_push_arena(void *context, struct slice text) {
    struct u8_list *arena = context;
    struct u8_list bytes = {(uint8_t *)text.at, text.length, text.length};
    struct u32_u32_pair at = {arena->count, text.length};
    EXTEND(arena, bytes);
    return at;
}

// text.rs:128-146
// Build the run and paragraph records for a synchronous Apple text callback. The returned byte
// arena backs the ranges in both records.
static struct measure_run_list_measure_paragraph_u8_list_f32_tuple text_styled_measurement(
    const struct text_measure_request *r, uint32_t field) {
    struct measure_run_list runs = {};
    struct u8_list arena = {};
    list_grow((void **)&runs.at, &runs.room, 0, r->runs.count, sizeof *runs.at);
    list_grow((void **)&arena.at, &arena.room, 0, text_default_arena_size(r), sizeof *arena.at);
    struct measure_paragraph_f32_pair filled =
        text_fill_styled(r, field, text_push_run, &runs, text_push_arena, &arena);
    return (struct measure_run_list_measure_paragraph_u8_list_f32_tuple){runs, filled.first, arena,
                                                                         filled.second};
}

static struct scene_metrics text_call_platform(const struct platform_styled_measure *self,
                                                struct measure_run_list runs,
                                                const struct measure_paragraph *paragraph,
                                                struct u8_list arena, float width) {
    struct scene_metrics result = {NAN, NAN, NAN};
    self->value(runs.at, runs.count, paragraph, arena.at, arena.count, width, &result);
    return result;
}

#if EXACT_APPLE_CANVAS
// apple/canvas/min_content.rs
static bool text_strict_break(void *, size_t) {
    return true;
}

static struct token_option text_lookahead(const struct token_stream_callback *stream, size_t index) {
    struct size_token_pair_option next = token_stream_callback_get(stream, index);
    return (struct token_option){next.some, next.value.second};
}

static struct size_list text_breaks(struct slice text, bool anywhere) {
    if (anywhere) {
        struct work_work work = {};
        struct grapheme_bounds bounds = grapheme_boundary_steps_compact(text, 0, (struct bool_option){}, &work);
        return grapheme_bounds_iter(&bounds);
    }
    struct size_list ends = {};
    struct break_state state = {};
    struct token_stream_callback stream = token_stream_callback_new(text, text_strict_break, nullptr);
    for (;;) {
        token_stream_callback_fill(&stream, nullptr);
        if (!stream.len)
            break;
        struct size_token_pair current = token_stream_callback_pop(&stream);
        if (break_state_allows(state, current.second, text_lookahead(&stream, 0), text_lookahead(&stream, 1)))
            PUSH(&ends, current.first);
        break_state_push(&state, current.second);
    }
    PUSH(&ends, text.length);
    return ends;
}

static bool text_break_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// The callbacks read font properties by offset in the original arena, even for the inserted hyphen.
static float text_hyphen_advance(const struct platform_styled_measure *self, struct measure_run run,
                                 const struct measure_paragraph *unwrapped, struct u8_list arena) {
    const uint8_t *dash = memchr(arena.at, '-', arena.count);
    run.text_offset = dash ? (uint32_t)(dash - arena.at) : arena.count;
    run.text_count = 1;
    if (!dash) {
        if (arena.count == UINT32_MAX)
            return NAN;
        uint8_t *bytes = allocate(arena.count + 1);
        memcpy(bytes, arena.at, arena.count);
        bytes[arena.count] = '-';
        arena = (struct u8_list){bytes, arena.count + 1, arena.count + 1};
    }
    return text_call_platform(self, (struct measure_run_list){&run, 1, 1}, unwrapped, arena, INFINITY).width;
}

static float text_min_content(const struct platform_styled_measure *self, const struct text_measure_request *r,
                              struct measure_run_list runs, struct measure_paragraph unwrapped,
                              struct u8_list arena) {
    enum white_space ws = r->paragraph.white_space;
    if (ws == WHITE_SPACE_NOWRAP || ws == WHITE_SPACE_PRE)
        return INFINITY;
    struct slice text = {};
    if (runs.count == 1) {
        text = r->runs.at[0].text;
    } else {
        struct builder joined = {};
        EACH (run, r->runs)
            put(&joined, run->text);
        text = built(&joined);
    }
    if (!text.length)
        return 0;

    unwrapped.whitespace = WHITE_SPACE_PRE;
    unwrapped.clamp = 0;
    struct slice soft = TEXT("\u00ad");
    float hyphen = slice_contains(text, soft) ? text_hyphen_advance(self, runs.at[0], &unwrapped, arena) : 0;
    bool invalid = !isfinite(hyphen) || hyphen < 0;
    bool anywhere = r->paragraph.overflow_wrap == OVERFLOW_WRAP_ANYWHERE;
    struct size_list ends = text_breaks(text, anywhere);
    struct measure_run_list parts = {};
    float widest = 0;
    uint32_t start = 0, first = 0, offset = 0;
    EACH (boundary, ends) {
        uint32_t end = (uint32_t)*boundary;
        if (end <= start)
            continue;
        uint32_t lo = start;
        start = end;
        float extra = 0;
        struct slice segment = slice_range(text, lo, end);
        if (anywhere) {
            uint32_t i = 0;
            while (i < segment.length && text_break_space(segment.at[i]))
                i++;
            if (i == segment.length)
                continue;
        } else {
            // Check the original boundary so a forced newline or trailing spaces suppress the dash.
            if (end < text.length && slice_ends(segment, soft))
                extra = hyphen;
            while (segment.length && text_break_space(segment.at[segment.length - 1]))
                segment.length--;
            while (slice_strip_suffix(segment, soft, &segment)
                   || slice_strip_suffix(segment, TEXT("\u200b"), &segment)) {
            }
        }
        uint32_t hi = lo + segment.length;
        if (!anywhere && ws != WHITE_SPACE_PRE_WRAP) {
            while (lo < hi && text_break_space(text.at[lo]))
                lo++;
        }

        // Boundaries move forward through the joined text. Style and language bytes in the
        // callback arena lie between runs and do not contribute to these offsets.
        parts.count = 0;
        while (first < runs.count && offset + r->runs.at[first].text.length <= lo)
            offset += r->runs.at[first++].text.length;
        for (uint32_t i = first, pos = offset; i < runs.count && pos < hi && lo < hi; i++) {
            uint32_t next = pos + r->runs.at[i].text.length;
            if (next > pos) {
                struct measure_run part = runs.at[i];
                uint32_t from = lo > pos ? lo : pos;
                part.text_offset += from - pos;
                part.text_count = (hi < next ? hi : next) - from;
                PUSH(&parts, part);
            }
            pos = next;
        }
        float advance = parts.count ? text_call_platform(self, parts, &unwrapped, arena, INFINITY).width : 0;
        invalid |= !isfinite(advance) || advance < 0;
        float width = advance + extra;
        if (isfinite(width) && width > widest)
            widest = width;
    }
    return invalid ? NAN : widest;
}
#endif

// text.rs:187-223
struct scene_metrics platform_styled_measure_request(const struct platform_styled_measure *self,
                                                     const struct text_measure_request *r, uint32_t field) {
    struct measure_run_list_measure_paragraph_u8_list_f32_tuple measured = text_styled_measurement(r, field);
    float width = measured.fourth;
#if EXACT_APPLE_CANVAS
    if (r->width.kind == AXIS_OFFER_MIN_CONTENT)
        width = text_min_content(self, r, measured.first, measured.second, measured.third);
    if (isnan(width))
        return (struct scene_metrics){NAN, NAN, NAN};
#endif
    return text_call_platform(self, measured.first, &measured.second, measured.third, width);
}

// text.rs:232-232
void *exact_session_create_styled(const uint8_t *bytes, size_t len, uint64_t id, float width, float height,
                                  float font,
                                  void (*measure)(const struct measure_run *, size_t,
                                                  const struct measure_paragraph *, const uint8_t *, size_t,
                                                  float, struct scene_metrics *),
                                  void *links) {
    return apple_create_styled((struct u8_ref_size_pair){bytes, len}, id, width, height, font, measure,
                               links);
}
