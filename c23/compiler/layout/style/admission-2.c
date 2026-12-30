// layout/api/src/style/admission.rs
#include "../layout.h"

// `u64::rotate_left` for a count from 1 to 63.
static uint64_t rotate_left_word(uint64_t word, unsigned count) {
    return (word << count) | (word >> (64 - count));
}

// admission.rs:366-376
struct bitmap_edit bitmap_edit_setting(size_t index, bool refused) {
    struct bitmap_edit edit = {};
    if (refused)
        edit.flag = (struct flag_edit){FLAG_EDIT_SET, .set = index};
    return edit;
}

// admission.rs:378-380
bool bitmap_edit_is_empty(const struct bitmap_edit *self) {
    return self->flag.kind == FLAG_EDIT_KEEP && !self->shift.some;
}

// admission.rs:392-400
struct word_shift word_shift_new(size_t start, size_t end, bool up, bool moved) {
    size_t shift = up ? start % 64 : end % 64;
    return (struct word_shift){start, end, up, (uint64_t)moved << shift, 0};
}

// admission.rs:402-441
bool word_shift_advance(struct word_shift *self, struct refusal_bits *bits, size_t *left) {
    size_t first = self->start / 64;
    size_t last = self->end / 64;
    uint64_t low = UINT64_MAX << (self->start % 64);
    uint64_t high = UINT64_MAX >> (63 - self->end % 64);
    size_t total = last - first + 1;
    size_t room = total - self->written;
    size_t count = room < *left ? room : *left;
    size_t end = self->written + count;
    uint64_t carry = self->carry;
    size_t index = self->up ? first + self->written : last - self->written;
    unsigned rotate = self->up ? 1 : 63;
    uint64_t carry_bit = self->up ? 1 : (uint64_t)1 << 63;
    for (size_t step = self->written; step < end; step++) {
        uint64_t *word = &bits->words.at[index];
        uint64_t mask = UINT64_MAX;
        if (index == first)
            mask &= low;
        if (index == last)
            mask &= high;
        // The rotated mask admits only bits coming from inside this word's
        // shift interval. The boundary bit arrives from the carried word.
        uint64_t shifted = rotate_left_word(*word, rotate);
        uint64_t incoming = rotate_left_word(mask, rotate) & ~carry_bit;
        *word = (*word & ~mask) | (((shifted & incoming) | carry) & mask);
        carry = shifted & carry_bit;
        index = self->up ? index + 1 : index - 1;
    }
    *left -= count;
    self->written = end;
    self->carry = carry;
    return end == total;
}

// admission.rs:445-447
size_t refusing_children_count(const struct refusing_children *self) {
    return self->bits ? self->bits->count : 0;
}

// admission.rs:458-469
struct size_option refusing_children_next(const struct refusing_children *self, size_t from) {
    if (!self->bits)
        return (struct size_option){};
    size_t start = from / 64;
    if (start > self->bits->words.count)
        return (struct size_option){};
    uint64_t mask = UINT64_MAX << (from % 64);
    for (size_t at = start; at < self->bits->words.count; at++) {
        uint64_t word = self->bits->words.at[at] & mask;
        if (word)
            return (struct size_option){true, at * 64 + (size_t)__builtin_ctzll(word)};
        mask = UINT64_MAX;
    }
    return (struct size_option){};
}

// admission.rs:471-476
bool refusing_children_has(const struct refusing_children *self, size_t index) {
    if (!self->bits || index / 64 >= self->bits->words.count)
        return false;
    return (self->bits->words.at[index / 64] & ((uint64_t)1 << (index % 64))) != 0;
}

// admission.rs:478-481
void refusing_children_set(struct refusing_children *self, size_t index, bool refused) {
    size_t left = SIZE_MAX;
    refusing_children_write_flag(self, index, refused, &left);
}

// admission.rs:483-503
struct bitmap_edit refusing_children_inserting(const struct refusing_children *self, size_t index,
                                               bool refused) {
    struct bitmap_edit edit = refused ? bitmap_edit_setting(index, true) : (struct bitmap_edit){};
    if (self->bits) {
        size_t len = (size_t)self->bits->words.count * 64;
        if (index < len) {
            bool spills = (self->bits->words.at[self->bits->words.count - 1] >> 63) != 0;
            size_t extend_to = self->bits->words.count + spills;
            if (extend_to > edit.extend_to)
                edit.extend_to = extend_to;
            edit.shift =
                (struct word_shift_option){true, word_shift_new(index, len - 1 + spills, true, false)};
        }
    }
    return edit;
}

// admission.rs:505-517
struct bitmap_edit refusing_children_removing(const struct refusing_children *self, size_t index,
                                              size_t remaining) {
    if (!self->bits)
        return (struct bitmap_edit){};
    size_t len = (size_t)self->bits->words.count * 64;
    struct word_shift_option shift = {};
    if (index < len && (self->bits->count > 1 || !refusing_children_has(self, index)))
        shift = (struct word_shift_option){true, word_shift_new(index, len - 1, false, false)};
    return (struct bitmap_edit){
        .flag = {FLAG_EDIT_REMOVE, .remove = {index, remaining / 64 + (remaining % 64 != 0)}},
        .extend_to = 0,
        .shift = shift,
    };
}

// admission.rs:519-542
struct bitmap_edit refusing_children_rotating(const struct refusing_children *self, size_t from, size_t to) {
    if (!self->bits)
        return (struct bitmap_edit){};
    size_t start = from < to ? from : to;
    size_t len = self->bits->words.count;
    if (start / 64 >= len || from == to)
        return (struct bitmap_edit){};
    bool refused = refusing_children_has(self, from);
    size_t extend_to;
    if (refused) {
        extend_to = len > to / 64 + 1 ? len : to / 64 + 1;
    } else {
        bool spills = to < from && from / 64 >= len && (self->bits->words.at[len - 1] >> 63) != 0;
        extend_to = len + spills;
    }
    size_t end = from > to ? from : to;
    if (extend_to * 64 - 1 < end)
        end = extend_to * 64 - 1;
    return (struct bitmap_edit){
        .extend_to = extend_to,
        .shift = {true, word_shift_new(start, end, to < from, refused)},
    };
}

// admission.rs:545-578
bool refusing_children_write_flag(struct refusing_children *self, size_t index, bool set, size_t *left) {
    if (refusing_children_has(self, index) == set)
        return true;
    if (set && !refusing_children_extend(self, index / 64, left))
        return false;
    if (!*left)
        return false;
    *left -= 1;
    uint64_t mask = (uint64_t)1 << (index % 64);
    if (set) {
        if (!self->bits)
            self->bits = NEW(struct refusal_bits);
        struct refusal_bits *bits = self->bits;
        if (index / 64 == bits->words.count)
            PUSH(&bits->words, mask);
        else
            bits->words.at[index / 64] |= mask;
        bits->count += 1;
    } else {
        struct refusal_bits *bits = self->bits;
        bits->words.at[index / 64] &= ~mask;
        bits->count -= 1;
        if (!bits->count)
            self->bits = nullptr;
    }
    return true;
}

// admission.rs:581-595
bool refusing_children_extend(struct refusing_children *self, size_t to, size_t *left) {
    if (to == 0)
        return true;
    if (!self->bits)
        self->bits = NEW(struct refusal_bits);
    struct refusal_bits *bits = self->bits;
    size_t have = bits->words.count;
    size_t missing = to > have ? to - have : 0;
    size_t added = missing < *left ? missing : *left;
    for (size_t i = 0; i < added; i++)
        PUSH(&bits->words, 0);
    *left -= added;
    return added == missing;
}

// admission.rs:597-630
bool refusing_children_advance(struct refusing_children *self, struct bitmap_edit *edit, size_t *left) {
    if (edit->flag.kind == FLAG_EDIT_REMOVE) {
        size_t index = edit->flag.remove.first;
        size_t len = edit->flag.remove.second;
        if (!refusing_children_write_flag(self, index, false, left))
            return false;
        edit->flag = (struct flag_edit){FLAG_EDIT_TRUNCATE, .truncate = len};
    }
    if (!refusing_children_extend(self, edit->extend_to, left))
        return false;
    if (edit->shift.some) {
        if (!word_shift_advance(&edit->shift.value, self->bits, left))
            return false;
        edit->shift = (struct word_shift_option){};
    }
    switch (edit->flag.kind) {
    case FLAG_EDIT_SET:
        return refusing_children_write_flag(self, edit->flag.set, true, left);
    case FLAG_EDIT_TRUNCATE:
        if (self->bits && edit->flag.truncate < self->bits->words.count)
            self->bits->words.count = edit->flag.truncate;
        break;
    default:
        break;
    }
    return true;
}

// Classifies one part of text in one pass that keeps two summary bytes, so the compiler reads it a vector of
// bytes a step whichever of the five collapsible bytes it holds. For a byte at most 0x20, `148 - 11 * byte`
// (wrapping) leaves the bits of `HELD` clear exactly when the byte is collapsible, and sets `NEWLINE` only for
// a newline; a byte above 0x20 renders.
// admission.rs:644-659
enum text_class admission_classify_part(struct u8_list part) {
    const uint8_t HELD = 0xc8;
    const uint8_t NEWLINE = 0x02;
    uint8_t marks = 0, most = 0;
    for (uint32_t i = 0; i < part.count; i++) {
        uint8_t byte = part.at[i];
        marks |= (uint8_t)(148 - (uint8_t)(byte * 11));
        if (byte > most)
            most = byte;
    }
    if (most > ' ' || (marks & HELD) != 0)
        return TEXT_CLASS_VISIBLE;
    if ((marks & NEWLINE) != 0)
        return TEXT_CLASS_NEWLINE;
    return TEXT_CLASS_SPACE;
}
