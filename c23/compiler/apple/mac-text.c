// apple/src/mac_text.rs
#include "apple.h"

#if EXACT_HOST_APPKIT
#include "session-product.h"

enum : size_t { BUCKETS = 128 };
enum : size_t { WAYS = 8 };
enum : size_t { INLINE_BYTES = 22 };

static uint64_t mac_text_hash_key(struct u8_list text, uint32_t offer, uint32_t font_size);
static uint16_t cache_intern_paragraph(struct cache *self, struct paragraph paragraph);

// mac_text.rs:13-24
struct styled_platform *mac_text_for_plan(struct styled_platform *platform,
                                          [[maybe_unused]] const struct plan *plan) {
#if EXACT_TEXT_ROOT
    return platform;
#else
    struct core_plan_links links = session_product_links();
    if (!(core_plan_links_selection(&links) & LINKS_WINDOWS))
        return platform;
    if (!apple_plan_has_list(plan))
        return platform;
    return BOX(mac_text_labels_as_styled_platform(mac_text_cached(platform)));
#endif
}

// mac_text.rs:26-31
struct mac_text_labels *mac_text_cached(struct styled_platform *platform) {
    return BOX((struct mac_text_labels){platform, nullptr});
}

// `u64::rotate_left(5)`.
static uint64_t rotate_left_5(uint64_t h) {
    return (h << 5) | (h >> 59);
}

// mac_text.rs:34-50
static uint64_t mac_text_hash_key(struct u8_list text, uint32_t offer, uint32_t font_size) {
    uint64_t h = UINT64_C(0x517cc1b727220a95) ^ (((uint64_t)offer << 32) | font_size);
    h = (h ^ text.count) * UINT64_C(0x9e3779b97f4a7c15);
    uint32_t i = 0;
    for (; i + 8 <= text.count; i += 8) {
        uint64_t word = 0;
        for (uint32_t k = 0; k < 8; k++)
            word |= (uint64_t)text.at[i + k] << (8 * k);
        h = (rotate_left_5(h) ^ word) * UINT64_C(0x517cc1b727220a95);
    }
    for (; i < text.count; i++)
        h = (rotate_left_5(h) ^ text.at[i]) * UINT64_C(0x517cc1b727220a95);
    h ^= h >> 30;
    h *= UINT64_C(0xbf58476d1ce4e5b9);
    h ^= h >> 27;
    h *= UINT64_C(0x94d049bb133111eb);
    return h ^ (h >> 31);
}

// mac_text.rs:61-72
struct label_text label_text_from_str(struct slice text) {
    if (text.length > INLINE_BYTES)
        return (struct label_text){.kind = LABEL_TEXT_HEAP, .heap = slice_copy(text)};
    struct label_text out = {.kind = LABEL_TEXT_INLINE, .inline_.len = (uint8_t)text.length};
    for (uint32_t i = 0; i < text.length; i++)
        out.inline_.bytes.at[i] = (uint8_t)text.at[i];
    return out;
}

// mac_text.rs:75-80
struct u8_list label_text_as_bytes(const struct label_text *self) {
    if (self->kind == LABEL_TEXT_HEAP)
        return bytes_of_text(self->heap);
    return (struct u8_list){(uint8_t *)self->inline_.bytes.at, self->inline_.len, self->inline_.len};
}

// mac_text.rs:109-116
struct cache cache_new(void) {
    return (struct cache){};
}

// mac_text.rs:118-140
static uint16_t cache_intern_paragraph(struct cache *self, struct paragraph paragraph) {
    bool has_free = false;
    size_t free_index = 0;
    for (size_t i = 0; i < self->paragraphs.count; i++) {
        struct paragraph_slot *existing = &self->paragraphs.at[i];
        if (existing->refs > 0) {
            if (paragraph_equal(&existing->value, &paragraph)) {
                existing->refs++;
                return (uint16_t)i;
            }
        } else if (!has_free) {
            has_free = true;
            free_index = i;
        }
    }
    struct paragraph_slot slot = {paragraph, 1};
    if (has_free) {
        self->paragraphs.at[free_index] = slot;
        return (uint16_t)free_index;
    }
    PUSH(&self->paragraphs, slot);
    return (uint16_t)(self->paragraphs.count - 1);
}

// mac_text.rs:143-172
struct scene_metrics_option cache_get(struct cache *self, size_t index, uint16_t tag, struct u8_list text,
                                      struct axis_offer width, const struct paragraph *paragraph) {
    size_t len = self->lens.at[index];
    struct way *bucket = self->buckets.at[index].at;
    struct slice wanted = text_of_bytes(text);
    for (size_t pos = 0; pos < len; pos++) {
        struct way way = bucket[pos];
        if (way.tag != tag)
            continue;
        struct entry *entry = &self->slots.at[way.slot];
        if (axis_offer_equal(entry->width, width)
            && slice_equal(text_of_bytes(label_text_as_bytes(&entry->text)), wanted)
            && paragraph_equal(&self->paragraphs.at[entry->paragraph].value, paragraph)) {
            struct scene_metrics answer = entry->answer;
            if (pos > 0) {
                for (size_t k = pos; k > 0; k--)
                    bucket[k] = bucket[k - 1];
                bucket[0] = way;
            }
            return (struct scene_metrics_option){true, answer};
        }
    }
    return (struct scene_metrics_option){};
}

// mac_text.rs:174-220
void cache_insert(struct cache *self, size_t index, uint16_t tag, struct slice text, struct axis_offer width,
                  struct paragraph paragraph, struct scene_metrics answer) {
    size_t len = self->lens.at[index];
    uint16_t slot;
    uint16_t p;
    if (len == WAYS) {
        slot = self->buckets.at[index].at[WAYS - 1].slot;
        uint16_t old_p = self->slots.at[slot].paragraph;
        if (paragraph_equal(&self->paragraphs.at[old_p].value, &paragraph)) {
            p = old_p;
        } else {
            self->paragraphs.at[old_p].refs--;
            p = cache_intern_paragraph(self, paragraph);
            while (self->paragraphs.count && self->paragraphs.at[self->paragraphs.count - 1].refs == 0)
                POP(&self->paragraphs);
        }
    } else {
        self->lens.at[index]++;
        slot = (uint16_t)self->slots.count;
        p = cache_intern_paragraph(self, paragraph);
    }
    struct entry entry = {
        .text = label_text_from_str(text),
        .width = width,
        .answer = answer,
        .paragraph = p,
    };
    if (len == WAYS)
        self->slots.at[slot] = entry;
    else
        PUSH(&self->slots, entry);
    struct way *bucket = self->buckets.at[index].at;
    for (size_t k = len < WAYS - 1 ? len : WAYS - 1; k > 0; k--)
        bucket[k] = bucket[k - 1];
    bucket[0] = (struct way){tag, slot};
}

// mac_text.rs:229-231
struct scene_metrics mac_text_labels_measure_single_line_field(const struct mac_text_labels *self,
                                                               const struct text_measure_request *request) {
    return self->platform->measure_single_line_field(self->platform->self, request);
}

// mac_text.rs:233-235
struct scene_metrics mac_text_labels_measure_field(const struct mac_text_labels *self,
                                                   const struct text_measure_request *request) {
    return self->platform->measure_field(self->platform->self, request);
}

// mac_text.rs:237-239
struct scene_metrics mac_text_labels_measure_bare_field(const struct mac_text_labels *self,
                                                        const struct text_measure_request *request) {
    return self->platform->measure_bare_field(self->platform->self, request);
}

// mac_text.rs:241-280
struct scene_metrics mac_text_labels_measure(const struct mac_text_labels *self,
                                             const struct text_measure_request *request) {
    if (request->runs.count != 1)
        return self->platform->measure(self->platform->self, request);
    const struct text_run *run = &request->runs.at[0];
    // The request has no exclusions member in this build: its exclusions are always empty.
    if (run->text.length > MAC_TEXT_MAX_BYTES || request->height.kind != AXIS_OFFER_MAX_CONTENT
        || run->inline_.some || !inline_edges_is_empty(run->edges)
        || !markup_atoms_equal(request->atoms, (struct markup_atoms){})
        || !schema_text_text_style_equal(&run->style, &request->paragraph.strut))
        return self->platform->measure(self->platform->self, request);
    struct slice text = run->text;
    struct axis_offer width = request->width;
    struct paragraph paragraph = request->paragraph;
    // A hash only selects a bounded search. All text bytes, the full resolved
    // paragraph (including font and wrapping) and the width must match.
    uint32_t offer = width.kind == AXIS_OFFER_MIN_CONTENT   ? UINT32_MAX
                     : width.kind == AXIS_OFFER_MAX_CONTENT ? UINT32_MAX - 1
                                                            : float_bits(width.definite);
    struct u8_list bytes = bytes_of_text(text);
    uint64_t hash = mac_text_hash_key(bytes, offer, float_bits(run->style.font_size));
    size_t index = (size_t)(hash & (BUCKETS - 1));
    uint16_t tag = (uint16_t)(hash >> 16);
    if (self->cache) {
        struct scene_metrics_option hit = cache_get(self->cache, index, tag, bytes, width, &paragraph);
        if (hit.some)
            return hit.value;
    }
    struct scene_metrics answer = self->platform->measure(self->platform->self, request);
    if (isfinite(answer.width) && isfinite(answer.height) && isfinite(answer.baseline)) {
        // The cache is filled on a read-only labels value: its cell is changed through a cast.
        struct cache **cache = (struct cache **)&self->cache;
        if (!*cache)
            *cache = BOX(cache_new());
        cache_insert(*cache, index, tag, text, width, paragraph, answer);
    }
    return answer;
}
#endif
