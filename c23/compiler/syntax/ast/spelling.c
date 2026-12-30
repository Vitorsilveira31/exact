// contract/syntax/src/ast/spelling.rs
#include "../syntax.h"

static struct u8_list spelling_bytes(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, text.length};
}

// The candidates that fit `name`, one spelling edit away when `one_edit`, else equal to it ignoring
// ASCII case. False when two different candidates fit.
static bool spelling_unique(struct slice name, struct slice_list candidates, bool one_edit,
                            struct slice_option *found) {
    *found = (struct slice_option){};
    EACH (candidate, candidates) {
        if (slice_equal(*candidate, name))
            continue;
        bool fits = one_edit ? spelling_one_spelling_edit(spelling_bytes(name), spelling_bytes(*candidate))
                             : slice_equal_ignore_case(*candidate, name);
        if (!fits)
            continue;
        if (found->some && !slice_equal(found->value, *candidate))
            return false;
        *found = (struct slice_option){true, *candidate};
    }
    return true;
}

// spelling.rs:6-29
struct slice_option spelling_suggestion(struct slice name, struct slice_list candidates) {
    struct slice_option found = {};
    if (!spelling_unique(name, candidates, false, &found))
        return (struct slice_option){};
    if (found.some)
        return found;
    if (!spelling_unique(name, candidates, true, &found))
        return (struct slice_option){};
    return found;
}

static bool spelling_is_ascii(struct u8_list bytes) {
    EACH (byte, bytes)
        if (*byte >= 0x80)
            return false;
    return true;
}

// Whether `a[from_a..]` and `b[from_b..]` are equal.
static bool spelling_tail_equal(struct u8_list a, uint32_t from_a, struct u8_list b, uint32_t from_b) {
    return u8_list_equal(SUBLIST(a, from_a, a.count), SUBLIST(b, from_b, b.count));
}

// spelling.rs:32-54
bool spelling_one_spelling_edit(struct u8_list a, struct u8_list b) {
    uint32_t gap = a.count > b.count ? a.count - b.count : b.count - a.count;
    if (!spelling_is_ascii(a) || !spelling_is_ascii(b) || a.count > 64 || b.count > 64 || gap > 1
        || u8_list_equal(a, b))
        return false;
    uint32_t i = 0;
    while (i < a.count && i < b.count && a.at[i] == b.at[i])
        i++;
    if (a.count < b.count)
        return spelling_tail_equal(a, i, b, i + 1);
    if (a.count > b.count)
        return spelling_tail_equal(a, i + 1, b, i);
    return spelling_tail_equal(a, i + 1, b, i + 1)
           || (i + 1 < a.count && a.at[i] == b.at[i + 1] && a.at[i + 1] == b.at[i]
               && spelling_tail_equal(a, i + 2, b, i + 2));
}

static size_t spelling_min(size_t a, size_t b) {
    return a < b ? a : b;
}

// spelling.rs:58-73
size_t spelling_edit_distance(struct slice a, struct slice b) {
    struct u32_list b_chars = {};
    for (uint32_t at = 0; at < b.length;)
        PUSH(&b_chars, next_code_point(b, &at));
    struct size_list row = {};
    for (size_t j = 0; j <= b_chars.count; j++)
        PUSH(&row, j);
    size_t i = 0;
    for (uint32_t at = 0; at < a.length; i++) {
        uint32_t ca = next_code_point(a, &at);
        size_t diagonal = row.at[0];
        row.at[0] = i + 1;
        for (uint32_t j = 0; j < b_chars.count; j++) {
            size_t next = spelling_min(spelling_min(diagonal + (ca != b_chars.at[j]), row.at[j] + 1),
                                       row.at[j + 1] + 1);
            diagonal = row.at[j + 1];
            row.at[j + 1] = next;
        }
    }
    return row.at[b_chars.count];
}
