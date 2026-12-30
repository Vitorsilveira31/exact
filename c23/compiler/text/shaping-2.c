// text/engine/src/shaping.rs
#include "text.h"

static struct size_range cached_run_glyph_range(const struct cached_run *self, struct size_range range);

static bool key_at_most(size_t cluster, size_t key) {
    return cluster <= key;
}

static bool key_below(size_t cluster, size_t key) {
    return cluster < key;
}

static bool key_at_least(size_t cluster, size_t key) {
    return cluster >= key;
}

// The number of glyphs from `from` on that begin with the ones for which `keep` holds. The clusters of the
// glyphs are monotone in the run direction, so the predicate holds for a prefix.
static size_t glyphs_prefix(const struct glyph_list *glyphs, size_t from, size_t key,
                            bool (*keep)(size_t, size_t)) {
    size_t low = from, high = glyphs->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (keep(glyphs->at[mid].cluster, key))
            low = mid + 1;
        else
            high = mid;
    }
    return low - from;
}

// The number of clusters that begin with the ones for which `keep` holds; the clusters are sorted.
static size_t clusters_prefix(const struct u32_list *clusters, size_t key, bool (*keep)(size_t, size_t)) {
    size_t low = 0, high = clusters->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (keep(clusters->at[mid], key))
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

// Poll::Ready(Err(failure))
static struct shaped_run_shape_failure_result_option advance_failed(enum shape_failure failure) {
    return (struct shaped_run_shape_failure_result_option){true, {.ok = false, .error = failure}};
}

// Poll::Ready(Ok(run))
static struct shaped_run_shape_failure_result_option advance_done(struct shaped_run run) {
    return (struct shaped_run_shape_failure_result_option){true, {.ok = true, .value = run}};
}

// shaping.rs:362-462
struct shaped_run_shape_failure_result_option isolated_shape_advance(
    struct isolated_shape *self, struct slice text, const struct shape_paragraph *shared,
    struct shaped_run_option (*request_run)(void *context, const struct shape_request *), void *context) {
    switch (self->stage) {
    case SHAPE_STAGE_START: {
        struct shape_request request = isolated_shape_request(self, text);
        if (!shape_request_is_valid(&request))
            return advance_failed(SHAPE_FAILURE_INVALID_REPLY);
        if (self->edges.join_start || self->edges.join_end)
            isolated_shape_build(self);
        else
            self->stage = SHAPE_STAGE_SCAN;
        break;
    }
    case SHAPE_STAGE_SCAN: {
        struct slice rest = {text.at + self->cursor, self->target.end - self->cursor};
        if (!rest.length) {
            self->stage = SHAPE_STAGE_REQUEST;
            break;
        }
        uint32_t offset = 0;
        uint32_t ch = next_code_point(rest, &offset);
        if (shaping_hidden(ch))
            isolated_shape_build(self);
        else
            self->cursor += offset;
        break;
    }
    case SHAPE_STAGE_BUILD: {
        struct shape_buffer *buffer = &self->buffer.value;
        struct slice rest = {text.at + self->cursor, self->target.end - self->cursor};
        if (rest.length) {
            uint32_t source = self->cursor;
            uint32_t offset = 0;
            uint32_t ch = next_code_point(rest, &offset);
            self->cursor += offset;
            bool hyphen = self->edges.hyphen && ch == 0xad && self->cursor == self->target.end;
            if (hyphen || !shaping_hidden(ch))
                shape_buffer_push(buffer, hyphen ? 0x2010 : ch, (struct u32_option){true, source});
        } else {
            if (self->edges.join_end)
                shape_buffer_push(buffer, 0x200d, (struct u32_option){});
            self->stage = SHAPE_STAGE_REQUEST;
        }
        break;
    }
    case SHAPE_STAGE_REQUEST: {
        struct shape_request request = isolated_shape_request(self, text);
        if (!request.shared)
            request.shared = shared;
        if (!shape_request_is_valid(&request))
            return advance_failed(SHAPE_FAILURE_INVALID_REPLY);
        struct shaped_run_option reply = request_run(context, &request);
        if (!reply.some)
            return (struct shaped_run_shape_failure_result_option){};
        self->reply = reply;
        self->cursor = 0;
        self->stage = SHAPE_STAGE_VALIDATE;
        break;
    }
    case SHAPE_STAGE_VALIDATE: {
        struct shaped_run *reply = &self->reply.value;
        if (self->cursor < reply->glyphs.count) {
            struct glyph glyph = reply->glyphs.at[self->cursor];
            struct u32_option previous = {};
            if (self->cursor > 0)
                previous = (struct u32_option){true, reply->glyphs.at[self->cursor - 1].cluster};
            struct shape_request request = isolated_shape_request(self, text);
            if (!shape_request_accepts_glyph(&request, glyph, previous))
                return advance_failed(SHAPE_FAILURE_INVALID_REPLY);
            self->cursor += 1;
        } else if (!self->substituted && !font_instance_equal(reply->font, self->font)) {
            self->substituted = true;
            self->font = reply->font;
            self->stage = SHAPE_STAGE_REQUEST;
        } else if (!self->buffer.some && size_range_equal(self->target, self->selected)) {
            return advance_done(TAKE(&self->reply).value);
        } else {
            self->cursor = 0;
            self->write = 0;
            self->stage = SHAPE_STAGE_PROJECT;
        }
        break;
    }
    case SHAPE_STAGE_PROJECT: {
        struct shaped_run *reply = &self->reply.value;
        if (self->cursor < reply->glyphs.count) {
            size_t idx = self->cursor;
            uint32_t byte = reply->glyphs.at[idx].cluster;
            self->cursor += 1;
            struct u32_option src = {true, byte};
            if (self->buffer.some) {
                struct u32_option mapped = self->buffer.value.sources.at[byte];
                src = mapped.some ? (struct u32_option){true, mapped.value - 1} : (struct u32_option){};
            }
            size_t source = src.value;
            if (src.some && source >= self->selected.start && source < self->selected.end) {
                if (self->write != idx)
                    reply->glyphs.at[self->write] = reply->glyphs.at[idx];
                reply->glyphs.at[self->write].cluster = src.value;
                self->write += 1;
            }
        } else {
            struct shaped_run run = TAKE(&self->reply).value;
            if (self->write < run.glyphs.count)
                run.glyphs.count = self->write;
            run.unsafe_to_break = (struct bool_list_option){};
            run.unsafe_to_concat = (struct bool_list_option){};
            return advance_done(run);
        }
        break;
    }
    }
    return (struct shaped_run_shape_failure_result_option){};
}

// shaping.rs:473-480
struct shaped_run shaping_empty_run(struct font_instance font) {
    return (struct shaped_run){.font = font};
}

// shaping.rs:493-550
struct safe_bits safe_bits_from_run(struct bool_list_option utb, struct bool_list_option utc,
                                    size_t cluster_count, struct work_work *work) {
    // The work budget only charges time in Rust; there is nothing to charge here.
    (void)work;
    if (!utb.some || !utc.some)
        return (struct safe_bits){.kind = SAFE_BITS_ALL_UNSAFE};
    struct bool_list b = utb.value, c = utc.value;
    size_t n = cluster_count;
    if (b.count < n)
        n = b.count;
    if (c.count < n)
        n = c.count;
    if (n == 0)
        return (struct safe_bits){.kind = SAFE_BITS_ALL_UNSAFE};
    if (n <= 64) {
        uint64_t w = 0;
        for (size_t i = 0; i < n; i++)
            w |= (uint64_t)(!b.at[i] && !c.at[i]) << i;
        if (w == 0)
            return (struct safe_bits){.kind = SAFE_BITS_ALL_UNSAFE};
        if (n == cluster_count && w == (UINT64_MAX >> (64 - n)))
            return (struct safe_bits){.kind = SAFE_BITS_ALL_SAFE};
        return (struct safe_bits){.kind = SAFE_BITS_INLINE, .inline_ = w};
    }
    // A long uniform run needs only the tag. Allocate words once we
    // have seen both kinds of boundary or an incomplete safety map.
    bool first = !b.at[0] && !c.at[0];
    struct u64_list words = {};
    size_t chunks = (n + 63) / 64;
    for (size_t at = 0; at < chunks; at++) {
        size_t start = at * 64;
        size_t len = n - start < 64 ? n - start : 64;
        uint64_t all = UINT64_MAX >> (64 - len);
        // Most words are uniform, which a sum of bytes finds without a shift a flag.
        size_t marked = 0;
        for (size_t i = 0; i < len; i++)
            marked += b.at[start + i] || c.at[start + i];
        uint64_t word = 0;
        if (marked == 0) {
            word = all;
        } else if (marked == len) {
            word = 0;
        } else {
            for (size_t i = 0; i < len; i++)
                word |= (uint64_t)!(b.at[start + i] || c.at[start + i]) << i;
        }
        if (!words.count) {
            if (word == (first ? all : 0))
                continue;
            for (size_t k = 0; k < at; k++)
                PUSH(&words, first ? UINT64_MAX : 0);
        }
        PUSH(&words, word);
    }
    if (!words.count) {
        if (!first)
            return (struct safe_bits){.kind = SAFE_BITS_ALL_UNSAFE};
        if (n == cluster_count)
            return (struct safe_bits){.kind = SAFE_BITS_ALL_SAFE};
        for (size_t k = 0; k < chunks; k++)
            PUSH(&words, UINT64_MAX);
        words.at[(n - 1) / 64] >>= 63 - (n - 1) % 64;
    }
    return (struct safe_bits){.kind = SAFE_BITS_HEAP, .heap = words};
}

// shaping.rs:553-562
bool safe_bits_is_safe(const struct safe_bits *self, size_t idx) {
    if (self->kind == SAFE_BITS_ALL_UNSAFE)
        return false;
    if (self->kind == SAFE_BITS_ALL_SAFE)
        return true;
    if (self->kind == SAFE_BITS_INLINE)
        return idx < 64 && (self->inline_ & (UINT64_C(1) << idx)) != 0;
    size_t word = idx >> 6;
    return word < self->heap.count && (self->heap.at[word] & (UINT64_C(1) << (idx & 63))) != 0;
}

// shaping.rs:591-640
struct cached_run cached_run_build(struct itemize_run run, struct shaped_run shaped, struct work_work *work) {
    // Shaping replies are monotone in run direction. For LTR runs whose
    // glyphs have strictly ascending cluster offsets, omit the duplicate
    // cluster table completely and binary-search `glyphs` directly.
    size_t n = shaped.glyphs.count;
    bool rtl = (run.level.value & 1) != 0;
    bool ascending = !rtl;
    for (size_t i = 1; ascending && i < n; i++)
        ascending = shaped.glyphs.at[i].cluster > shaped.glyphs.at[i - 1].cluster;
    struct u32_list_option clusters = {};
    if (!ascending) {
        struct u32_list v = {};
        for (size_t i = 0; i < n; i++) {
            size_t at = rtl ? n - 1 - i : i;
            uint32_t byte = shaped.glyphs.at[at].cluster;
            if (!v.count || v.at[v.count - 1] != byte)
                PUSH(&v, byte);
        }
        PUSH(&v, (uint32_t)run.bytes.end);
        clusters = (struct u32_list_option){true, v};
    }
    size_t cluster_count = n;
    if (clusters.some)
        cluster_count = clusters.value.count > 0 ? clusters.value.count - 1 : 0;
    struct safe_bits safe =
        safe_bits_from_run(shaped.unsafe_to_break, shaped.unsafe_to_concat, cluster_count, work);
    return (struct cached_run){
        .run = run,
        .glyphs = shaped.glyphs,
        .font = shaped.font,
        .safe = safe,
        .clusters = clusters,
    };
}

// shaping.rs:644-660
size_t cached_run_cluster_start(const struct cached_run *self, size_t byte) {
    size_t key = (uint32_t)byte;
    if (!self->clusters.some) {
        if (byte >= self->run.bytes.end)
            return self->run.bytes.end;
        size_t pos = glyphs_prefix(&self->glyphs, 0, key, key_at_most);
        return pos ? self->glyphs.at[pos - 1].cluster : self->run.bytes.start;
    }
    size_t pos = clusters_prefix(&self->clusters.value, key, key_at_most);
    return pos ? self->clusters.value.at[pos - 1] : self->run.bytes.start;
}

// shaping.rs:661-671
bool cached_run_safe_at(const struct cached_run *self, size_t byte) {
    if (byte == self->run.bytes.start || byte == self->run.bytes.end)
        return true;
    size_t key = (uint32_t)byte;
    size_t idx = 0;
    bool found = false;
    if (!self->clusters.some) {
        idx = glyphs_prefix(&self->glyphs, 0, key, key_below);
        found = idx < self->glyphs.count && self->glyphs.at[idx].cluster == key;
    } else {
        idx = clusters_prefix(&self->clusters.value, key, key_below);
        found = idx < self->clusters.value.count && self->clusters.value.at[idx] == key;
    }
    return found && safe_bits_is_safe(&self->safe, idx);
}

// shaping.rs:672-684
static struct size_range cached_run_glyph_range(const struct cached_run *self, struct size_range range) {
    const struct glyph_list *gs = &self->glyphs;
    if (size_range_equal(range, self->run.bytes))
        return (struct size_range){0, gs->count};
    if ((self->run.level.value & 1) == 0) {
        size_t start = glyphs_prefix(gs, 0, range.start, key_below);
        return (struct size_range){start, start + glyphs_prefix(gs, start, range.end, key_below)};
    }
    size_t start = glyphs_prefix(gs, 0, range.end, key_at_least);
    return (struct size_range){start, start + glyphs_prefix(gs, start, range.start, key_at_least)};
}

// shaping.rs:703-754
struct line_source cached_run_line_source(const struct cached_run *self, const struct style_text_style *style,
                                          struct size_range range, enum shaping_joining joining,
                                          struct shaping_edges edges, struct shaper_capabilities caps) {
    bool whole = joining == SHAPING_JOINING_WHOLE_RUN && (edges.join_start || edges.join_end);
    size_t start = self->run.bytes.start, end = self->run.bytes.end;
    bool shaper_safe = caps.unsafe_to_break && caps.unsafe_to_concat;
    bool left_safe = range.start == start || (shaper_safe && cached_run_safe_at(self, range.start));
    bool right_safe = range.end == end || (shaper_safe && cached_run_safe_at(self, range.end));
    if (!edges.hyphen && (left_safe || (whole && edges.join_start))
        && (right_safe || (whole && edges.join_end)) && (whole || (!edges.join_start && !edges.join_end)))
        return (struct line_source){.kind = LINE_SOURCE_CACHED,
                                    .cached = cached_run_glyph_range(self, range)};
    if (whole) {
        // Keep the ordinary edge isolated even when the opposite edge joins.
        size_t shape_start = edges.join_start ? self->run.bytes.start : range.start;
        size_t shape_end = edges.join_end ? self->run.bytes.end : range.end;
        struct shaping_edges kept = {.hyphen = edges.hyphen};
        struct size_range target = {shape_start, shape_end};
        return (struct line_source){
            .kind = LINE_SOURCE_SHAPE,
            .shape = isolated_shape_new(&self->run, style, target, range, kept),
        };
    }
    return (struct line_source){
        .kind = LINE_SOURCE_SHAPE,
        .shape = isolated_shape_new(&self->run, style, range, range, edges),
    };
}
