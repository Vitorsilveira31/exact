// text/engine/src/bidi.rs
#include "text.h"

static const enum bidi_class ASCII_BIDI_ROWS[128] = {
    // 0x00..=0x0F
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_S,
    BIDI_CLASS_B,
    BIDI_CLASS_S,
    BIDI_CLASS_WS,
    BIDI_CLASS_B,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    // 0x10..=0x1F
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_BN,
    BIDI_CLASS_B,
    BIDI_CLASS_B,
    BIDI_CLASS_B,
    BIDI_CLASS_S,
    // 0x20..=0x2F
    BIDI_CLASS_WS,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ET,
    BIDI_CLASS_ET,
    BIDI_CLASS_ET,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ES,
    BIDI_CLASS_CS,
    BIDI_CLASS_ES,
    BIDI_CLASS_CS,
    BIDI_CLASS_CS,
    // 0x30..=0x3F
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_EN,
    BIDI_CLASS_CS,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    // 0x40..=0x4F
    BIDI_CLASS_ON,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    // 0x50..=0x5F
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    // 0x60..=0x6F
    BIDI_CLASS_ON,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    // 0x70..=0x7F
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_L,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_ON,
    BIDI_CLASS_BN,
};
const struct bidi_class_list ASCII_BIDI = {(void *)ASCII_BIDI_ROWS, 128, 0};

// The length of a range of cells: `Range::len`.
static size_t bidi_range_len(struct size_range range) {
    return range.end > range.start ? range.end - range.start : 0;
}

// `Option<u8> >= Some(level)`: a removed cell (None) is below every level.
static bool option_at_least(struct u8_option value, uint8_t level) {
    return value.some && value.value >= level;
}

static bool levels_all_zero(struct u8_option_list levels) {
    for (uint32_t i = 0; i < levels.count; i++)
        if (!(levels.at[i].some && levels.at[i].value == 0))
            return false;
    return true;
}

// bidi.rs:10-12
bool bidi_isolate(enum bidi_class c) {
    return c == BIDI_CLASS_LRI || c == BIDI_CLASS_RLI || c == BIDI_CLASS_FSI;
}

// bidi.rs:13-15
bool bidi_removed(enum bidi_class c) {
    return c == BIDI_CLASS_LRE || c == BIDI_CLASS_RLE || c == BIDI_CLASS_LRO || c == BIDI_CLASS_RLO
           || c == BIDI_CLASS_PDF || c == BIDI_CLASS_BN;
}

// bidi.rs:16-22
enum bidi_class bidi_direction(uint8_t level) {
    return (level & 1) == 0 ? BIDI_CLASS_L : BIDI_CLASS_R;
}

// bidi.rs:23-40
struct slice_slice_pair bidi_controls(enum unicode_bidi mode, enum types_direction dir) {
    bool rtl = dir == TYPES_DIRECTION_RTL;
    switch (mode) {
    case UNICODE_BIDI_NORMAL:
        return (struct slice_slice_pair){TEXT(""), TEXT("")};
    case UNICODE_BIDI_PLAINTEXT:
        return (struct slice_slice_pair){TEXT("\u2068"), TEXT("\u2069")};
    case UNICODE_BIDI_EMBED:
        return (struct slice_slice_pair){rtl ? TEXT("\u202b") : TEXT("\u202a"), TEXT("\u202c")};
    case UNICODE_BIDI_ISOLATE:
        return (struct slice_slice_pair){rtl ? TEXT("\u2067") : TEXT("\u2066"), TEXT("\u2069")};
    case UNICODE_BIDI_BIDI_OVERRIDE:
        return (struct slice_slice_pair){rtl ? TEXT("\u202e") : TEXT("\u202d"), TEXT("\u202c")};
    case UNICODE_BIDI_ISOLATE_OVERRIDE:
        return (struct slice_slice_pair){rtl ? TEXT("\u2068\u202e") : TEXT("\u2068\u202d"),
                                         TEXT("\u202c\u2069")};
    }
    UNREACHABLE("bidi controls mode");
}

// bidi.rs:50-58
struct checkpoint checkpoint_new(size_t byte, uint8_t base, enum bidi_class strong, uint8_t level,
                                 enum bidi_class resolved) {
    return (struct checkpoint){byte, base, strong, level, resolved};
}

// bidi.rs:79-84
struct bidi_paragraph bidi_paragraph_empty(uint8_t base) {
    return (struct bidi_paragraph){.base = base};
}

// bidi.rs:99-108
void bidi_paragraph_compact(struct bidi_paragraph *self, bool keep_checkpoints, bool uniform_ltr_base) {
    self->classes = (struct bidi_class_list){};
    if (!keep_checkpoints)
        self->checkpoints = (struct checkpoint_list){};
    if (uniform_ltr_base && self->base == 0 && levels_all_zero(self->levels)) {
        self->levels = (struct u8_option_list){};
        self->original = (struct bidi_class_list){};
    }
}

// bidi.rs:173-197
struct visual_order visual_order_with_buffers(struct size_range range, uint8_t base,
                                              struct size_u8_pair_option hyphen, struct u8_option_list levels,
                                              struct size_list order) {
    size_t len = bidi_range_len(range);
    levels.count = 0;
    order.count = 0;
    return (struct visual_order){
        .range = range,
        .base = base,
        .hyphen = hyphen,
        .reset = true,
        .lowest_odd = 126,
        .cursor = len,
        .beside_next = true,
        .places = SIZE_MAX,
        .result = {levels, order},
    };
}

// bidi.rs:200-204
struct visual_order visual_order_with_paint_positions(struct visual_order self, bool beside_next) {
    self.paint_positions = true;
    self.beside_next = beside_next;
    return self;
}

// bidi.rs:207-210
struct visual_order visual_order_with_trailing_places(struct visual_order self, size_t from) {
    self.places = from;
    return self;
}

// bidi.rs:213-216
struct visual_order visual_order_with_kept_spaces(struct visual_order self, bool keep) {
    self.keep_spaces = keep;
    return self;
}

// bidi.rs:219-361
bool visual_order_step(struct visual_order *self, const struct bidi_paragraph *paragraph) {
    struct u8_option_list *levels = &self->result.levels;
    struct size_list *order = &self->result.order;
    switch (self->phase.kind) {
    case VISUAL_PHASE_RESET:
        if (paragraph->levels.count == 0 && self->base == 0) {
            // Compacted uniform-LTR paragraph: every cell has level 0.
            while (self->cursor > 0) {
                size_t i = self->range.start + self->cursor - 1;
                uint8_t resolved = 0;
                if (self->hyphen.some && self->hyphen.value.first == i)
                    resolved = self->hyphen.value.second;
                self->cursor -= 1;
                PUSH(levels, ((struct u8_option){true, resolved}));
            }
            self->phase = (struct visual_phase){.kind = VISUAL_PHASE_GATHER};
        } else if (self->cursor > 0) {
            size_t i = self->range.start + self->cursor - 1;
            struct u8_option level = paragraph->levels.at[i];
            if (self->hyphen.some && self->hyphen.value.first == i)
                level = (struct u8_option){true, self->hyphen.value.second};
            if (!level.some && self->paint_positions) {
                // A character X9 removed (a word joiner holding an empty
                // box's place, an untaken soft hyphen, an explicit
                // embedding control) keeps a paint position beside the
                // cell after it on the line, at that cell's level. The
                // last on its line is at the paragraph's level when the
                // line's trailing white space is its neighbour, and at
                // the level of the character before it otherwise (UAX
                // #9 §5.2).
                if (i + 1 < self->range.end && self->beside_next) {
                    struct u8_option *last = LAST(*levels);
                    level = last && last->some ? *last : (struct u8_option){true, self->base};
                } else if (self->reset) {
                    level = (struct u8_option){true, self->base};
                } else {
                    // A search back from the cell, one cell a step.
                    size_t at = i;
                    bool found = false;
                    if (self->seek.some && self->seek.value.first < i) {
                        at = self->seek.value.first;
                        found = self->seek.value.second;
                    }
                    while (!found && at > self->range.start) {
                        at -= 1;
                        found = paragraph->levels.at[at].some;
                        self->seek = (struct size_bool_pair_option){true, {at, found}};
                        if (!found && at > self->range.start)
                            return false;
                    }
                    bool known = found && paragraph->levels.at[at].some;
                    level = (struct u8_option){true, known ? paragraph->levels.at[at].value : self->base};
                }
            } else if (level.some) {
                enum bidi_class c = paragraph->original.at[i];
                if (c == BIDI_CLASS_B || c == BIDI_CLASS_S) {
                    self->reset = true;
                    level = (struct u8_option){true, self->base};
                } else if (c == BIDI_CLASS_WS || c == BIDI_CLASS_FSI || c == BIDI_CLASS_RLI
                           || c == BIDI_CLASS_LRI || c == BIDI_CLASS_PDI) {
                    if (self->reset && !(c == BIDI_CLASS_WS && self->keep_spaces))
                        level = (struct u8_option){true, self->base};
                } else if (i < self->places) {
                    self->reset = false;
                }
            }
            self->cursor -= 1;
            PUSH(levels, level);
        } else {
            self->phase = (struct visual_phase){.kind = VISUAL_PHASE_GATHER};
        }
        break;
    case VISUAL_PHASE_GATHER:
        if (self->cursor < bidi_range_len(self->range)) {
            size_t i = self->cursor;
            size_t j = (size_t)levels->count - 1 - i;
            if (i < j) {
                struct u8_option tmp = levels->at[i];
                levels->at[i] = levels->at[j];
                levels->at[j] = tmp;
            }
            if (levels->at[i].some) {
                uint8_t level = levels->at[i].value;
                PUSH(order, self->range.start + i);
                self->level = self->level > level ? self->level : level;
                if (level % 2 == 1 && level < self->lowest_odd)
                    self->lowest_odd = level;
            }
            self->cursor += 1;
        } else {
            if (self->level < self->lowest_odd)
                return true;
            self->phase = (struct visual_phase){.kind = VISUAL_PHASE_FIND_RUN};
            self->cursor = 0;
        }
        break;
    case VISUAL_PHASE_FIND_RUN:
        if (self->cursor == order->count) {
            if (self->level == self->lowest_odd)
                return true;
            self->level -= 1;
            self->cursor = 0;
        } else {
            if (option_at_least(levels->at[order->at[self->cursor] - self->range.start], self->level))
                self->phase =
                    (struct visual_phase){.kind = VISUAL_PHASE_EXTEND_RUN, .extend_run = {self->cursor}};
            self->cursor += 1;
        }
        break;
    case VISUAL_PHASE_EXTEND_RUN: {
        size_t start = self->phase.extend_run.start;
        if (self->cursor < order->count
            && option_at_least(levels->at[order->at[self->cursor] - self->range.start], self->level)) {
            self->cursor += 1;
        } else {
            self->phase = (struct visual_phase){.kind = VISUAL_PHASE_REVERSE_RUN,
                                                .reverse_run = {start, self->cursor - 1, self->cursor}};
        }
        break;
    }
    case VISUAL_PHASE_REVERSE_RUN: {
        size_t left = self->phase.reverse_run.left;
        size_t right = self->phase.reverse_run.right;
        size_t next = self->phase.reverse_run.next;
        if (left < right) {
            size_t tmp = order->at[left];
            order->at[left] = order->at[right];
            order->at[right] = tmp;
            self->phase = (struct visual_phase){.kind = VISUAL_PHASE_REVERSE_RUN,
                                                .reverse_run = {left + 1, right - 1, next}};
        } else {
            self->cursor = next;
            self->phase = (struct visual_phase){.kind = VISUAL_PHASE_FIND_RUN};
        }
        break;
    }
    }
    return false;
}

// bidi.rs:364-370
uint8_t bidi_implicit_inc(uint8_t level, enum bidi_class c) {
    if (level & 1)
        return c == BIDI_CLASS_L || c == BIDI_CLASS_EN || c == BIDI_CLASS_AN ? 1 : 0;
    if (c == BIDI_CLASS_R)
        return 1;
    if (c == BIDI_CLASS_EN || c == BIDI_CLASS_AN)
        return 2;
    return 0;
}

// bidi.rs:412-414
bool bidi_is_non_bn_ascii(uint8_t b) {
    return (uint8_t)(b - 0x20) < 0x5F || (b >= 0x09 && b <= 0x0D) || (b >= 0x1C && b <= 0x1F);
}

// bidi.rs:417-427
struct u8_bidi_bracket_type_pair_option bidi_ascii_bidi_bracket(uint8_t b) {
    switch (b) {
    case '(':
        return (struct u8_bidi_bracket_type_pair_option){true, {')', BIDI_BRACKET_TYPE_OPEN}};
    case ')':
        return (struct u8_bidi_bracket_type_pair_option){true, {'(', BIDI_BRACKET_TYPE_CLOSE}};
    case '[':
        return (struct u8_bidi_bracket_type_pair_option){true, {']', BIDI_BRACKET_TYPE_OPEN}};
    case ']':
        return (struct u8_bidi_bracket_type_pair_option){true, {'[', BIDI_BRACKET_TYPE_CLOSE}};
    case '{':
        return (struct u8_bidi_bracket_type_pair_option){true, {'}', BIDI_BRACKET_TYPE_OPEN}};
    case '}':
        return (struct u8_bidi_bracket_type_pair_option){true, {'{', BIDI_BRACKET_TYPE_CLOSE}};
    default:
        return (struct u8_bidi_bracket_type_pair_option){};
    }
}

// bidi.rs:430-436
struct scalar_bidi_bracket_type_pair_option bidi_char_bidi_bracket(uint32_t ch) {
    if (ch >= 0x80)
        return text_tables_bidi_bracket(ch);
    struct u8_bidi_bracket_type_pair_option pair = bidi_ascii_bidi_bracket(ch);
    if (!pair.some)
        return (struct scalar_bidi_bracket_type_pair_option){};
    return (struct scalar_bidi_bracket_type_pair_option){true, {pair.value.first, pair.value.second}};
}

// bidi.rs:439-445
enum bidi_class bidi_char_bidi_class(uint32_t ch) {
    if (ch >= 0x80)
        return text_tables_bidi_class(ch);
    return ASCII_BIDI.at[ch];
}

// bidi.rs:448-450
bool bidi_is_pure_ltr_class(enum bidi_class c) {
    return c == BIDI_CLASS_L || c == BIDI_CLASS_EN || c == BIDI_CLASS_ES || c == BIDI_CLASS_ET
           || c == BIDI_CLASS_CS || c == BIDI_CLASS_WS || c == BIDI_CLASS_ON || c == BIDI_CLASS_S
           || c == BIDI_CLASS_NSM || c == BIDI_CLASS_B;
}
