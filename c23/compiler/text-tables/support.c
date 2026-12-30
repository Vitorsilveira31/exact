// Copies, equality and order of the types of text-tables.h.
#include "text-tables.h"

struct grapheme_break_class_option grapheme_break_class_option_clone(struct grapheme_break_class_option x) {
    return x;
}
bool grapheme_break_class_option_equal(struct grapheme_break_class_option a, struct grapheme_break_class_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int grapheme_break_class_option_compare(struct grapheme_break_class_option a, struct grapheme_break_class_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grapheme_state grapheme_state_clone(struct grapheme_state x) {
    return x;
}
bool grapheme_state_equal(struct grapheme_state a, struct grapheme_state b) {
    return grapheme_break_class_option_equal(a.previous, b.previous) && a.ri_odd == b.ri_odd && a.linker == b.linker && a.pictographic == b.pictographic && a.pictographic_zwj == b.pictographic_zwj;
}
int grapheme_state_compare(struct grapheme_state a, struct grapheme_state b) {
    int order = grapheme_break_class_option_compare(a.previous, b.previous);
    if (!order) order = (a.ri_odd > b.ri_odd) - (a.ri_odd < b.ri_odd);
    if (!order) order = (a.linker > b.linker) - (a.linker < b.linker);
    if (!order) order = (a.pictographic > b.pictographic) - (a.pictographic < b.pictographic);
    return order ? order : (a.pictographic_zwj > b.pictographic_zwj) - (a.pictographic_zwj < b.pictographic_zwj);
}
struct packed packed_clone(const struct packed *x) {
    struct packed copy = *x;
    copy.data = u8_list_clone(copy.data);
    return copy;
}
bool packed_equal(const struct packed *a, const struct packed *b) {
    return a->bits == b->bits && u8_list_equal(a->data, b->data);
}
int packed_compare(const struct packed *a, const struct packed *b) {
    int order = (a->bits > b->bits) - (a->bits < b->bits);
    return order ? order : u8_list_compare(a->data, b->data);
}
struct trie trie_clone(const struct trie *x) {
    struct trie copy = *x;
    copy.top = packed_clone(&copy.top);
    copy.middle = packed_clone(&copy.middle);
    copy.leaves = packed_clone(&copy.leaves);
    copy.changes = u32_list_clone(copy.changes);
    return copy;
}
bool trie_equal(const struct trie *a, const struct trie *b) {
    return a->leaf_shift == b->leaf_shift && a->page_shift == b->page_shift && packed_equal(&a->top, &b->top) && packed_equal(&a->middle, &b->middle) && packed_equal(&a->leaves, &b->leaves) && u32_list_equal(a->changes, b->changes);
}
int trie_compare(const struct trie *a, const struct trie *b) {
    int order = (a->leaf_shift > b->leaf_shift) - (a->leaf_shift < b->leaf_shift);
    if (!order) order = (a->page_shift > b->page_shift) - (a->page_shift < b->page_shift);
    if (!order) order = packed_compare(&a->top, &b->top);
    if (!order) order = packed_compare(&a->middle, &b->middle);
    if (!order) order = packed_compare(&a->leaves, &b->leaves);
    return order ? order : u32_list_compare(a->changes, b->changes);
}
struct bidi_class_list bidi_class_list_clone(struct bidi_class_list x) {
    struct bidi_class_list copy = COPY(x);
    return copy;
}
bool bidi_class_list_equal(struct bidi_class_list a, struct bidi_class_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int bidi_class_list_compare(struct bidi_class_list a, struct bidi_class_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_break_class_option line_break_class_option_clone(struct line_break_class_option x) {
    return x;
}
bool line_break_class_option_equal(struct line_break_class_option a, struct line_break_class_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int line_break_class_option_compare(struct line_break_class_option a, struct line_break_class_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bidi_class_x23 bidi_class_x23_clone(const struct bidi_class_x23 *x) {
    return *x;
}
bool bidi_class_x23_equal(const struct bidi_class_x23 *a, const struct bidi_class_x23 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bidi_class_x23_compare(const struct bidi_class_x23 *a, const struct bidi_class_x23 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct grapheme_break_class_x18 grapheme_break_class_x18_clone(const struct grapheme_break_class_x18 *x) {
    return *x;
}
bool grapheme_break_class_x18_equal(const struct grapheme_break_class_x18 *a, const struct grapheme_break_class_x18 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int grapheme_break_class_x18_compare(const struct grapheme_break_class_x18 *a, const struct grapheme_break_class_x18 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct indic_conjunct_break_x4 indic_conjunct_break_x4_clone(const struct indic_conjunct_break_x4 *x) {
    return *x;
}
bool indic_conjunct_break_x4_equal(const struct indic_conjunct_break_x4 *a, const struct indic_conjunct_break_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int indic_conjunct_break_x4_compare(const struct indic_conjunct_break_x4 *a, const struct indic_conjunct_break_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct line_break_class_x49 line_break_class_x49_clone(const struct line_break_class_x49 *x) {
    return *x;
}
bool line_break_class_x49_equal(const struct line_break_class_x49 *a, const struct line_break_class_x49 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int line_break_class_x49_compare(const struct line_break_class_x49 *a, const struct line_break_class_x49 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct east_asian_width_x6 east_asian_width_x6_clone(const struct east_asian_width_x6 *x) {
    return *x;
}
bool east_asian_width_x6_equal(const struct east_asian_width_x6 *a, const struct east_asian_width_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int east_asian_width_x6_compare(const struct east_asian_width_x6 *a, const struct east_asian_width_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct gen_script_script_x179 gen_script_script_x179_clone(const struct gen_script_script_x179 *x) {
    return *x;
}
bool gen_script_script_x179_equal(const struct gen_script_script_x179 *a, const struct gen_script_script_x179 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int gen_script_script_x179_compare(const struct gen_script_script_x179 *a, const struct gen_script_script_x179 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct gen_script_script_x542 gen_script_script_x542_clone(const struct gen_script_script_x542 *x) {
    return *x;
}
bool gen_script_script_x542_equal(const struct gen_script_script_x542 *a, const struct gen_script_script_x542 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int gen_script_script_x542_compare(const struct gen_script_script_x542 *a, const struct gen_script_script_x542 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scalar_bidi_bracket_type_pair scalar_bidi_bracket_type_pair_clone(struct scalar_bidi_bracket_type_pair x) {
    return x;
}
bool scalar_bidi_bracket_type_pair_equal(struct scalar_bidi_bracket_type_pair a, struct scalar_bidi_bracket_type_pair b) {
    return a.first == b.first && a.second == b.second;
}
int scalar_bidi_bracket_type_pair_compare(struct scalar_bidi_bracket_type_pair a, struct scalar_bidi_bracket_type_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct scalar_bidi_bracket_type_pair_option scalar_bidi_bracket_type_pair_option_clone(struct scalar_bidi_bracket_type_pair_option x) {
    return x;
}
bool scalar_bidi_bracket_type_pair_option_equal(struct scalar_bidi_bracket_type_pair_option a, struct scalar_bidi_bracket_type_pair_option b) {
    return a.some == b.some && (!a.some || scalar_bidi_bracket_type_pair_equal(a.value, b.value));
}
int scalar_bidi_bracket_type_pair_option_compare(struct scalar_bidi_bracket_type_pair_option a, struct scalar_bidi_bracket_type_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scalar_bidi_bracket_type_pair_compare(a.value, b.value);
}
struct gen_script_script_list gen_script_script_list_clone(struct gen_script_script_list x) {
    struct gen_script_script_list copy = COPY(x);
    return copy;
}
bool gen_script_script_list_equal(struct gen_script_script_list a, struct gen_script_script_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int gen_script_script_list_compare(struct gen_script_script_list a, struct gen_script_script_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bidi_class_option_list bidi_class_option_list_clone(struct bidi_class_option_list x) {
    struct bidi_class_option_list copy = COPY(x);
    return copy;
}
bool bidi_class_option_list_equal(struct bidi_class_option_list a, struct bidi_class_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bidi_class_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int bidi_class_option_list_compare(struct bidi_class_option_list a, struct bidi_class_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bidi_class_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bidi_class_option bidi_class_option_clone(struct bidi_class_option x) {
    return x;
}
bool bidi_class_option_equal(struct bidi_class_option a, struct bidi_class_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int bidi_class_option_compare(struct bidi_class_option a, struct bidi_class_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct bidi_class_bidi_class_pair bidi_class_bidi_class_pair_clone(struct bidi_class_bidi_class_pair x) {
    return x;
}
bool bidi_class_bidi_class_pair_equal(struct bidi_class_bidi_class_pair a, struct bidi_class_bidi_class_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bidi_class_bidi_class_pair_compare(struct bidi_class_bidi_class_pair a, struct bidi_class_bidi_class_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bidi_class_x128 bidi_class_x128_clone(const struct bidi_class_x128 *x) {
    return *x;
}
bool bidi_class_x128_equal(const struct bidi_class_x128 *a, const struct bidi_class_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int bidi_class_x128_compare(const struct bidi_class_x128 *a, const struct bidi_class_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u8_bidi_bracket_type_pair u8_bidi_bracket_type_pair_clone(struct u8_bidi_bracket_type_pair x) {
    return x;
}
bool u8_bidi_bracket_type_pair_equal(struct u8_bidi_bracket_type_pair a, struct u8_bidi_bracket_type_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u8_bidi_bracket_type_pair_compare(struct u8_bidi_bracket_type_pair a, struct u8_bidi_bracket_type_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u8_bidi_bracket_type_pair_option u8_bidi_bracket_type_pair_option_clone(struct u8_bidi_bracket_type_pair_option x) {
    return x;
}
bool u8_bidi_bracket_type_pair_option_equal(struct u8_bidi_bracket_type_pair_option a, struct u8_bidi_bracket_type_pair_option b) {
    return a.some == b.some && (!a.some || u8_bidi_bracket_type_pair_equal(a.value, b.value));
}
int u8_bidi_bracket_type_pair_option_compare(struct u8_bidi_bracket_type_pair_option a, struct u8_bidi_bracket_type_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_bidi_bracket_type_pair_compare(a.value, b.value);
}
struct line_break_class_x128 line_break_class_x128_clone(const struct line_break_class_x128 *x) {
    return *x;
}
bool line_break_class_x128_equal(const struct line_break_class_x128 *a, const struct line_break_class_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int line_break_class_x128_compare(const struct line_break_class_x128 *a, const struct line_break_class_x128 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct gen_script_script_option gen_script_script_option_clone(struct gen_script_script_option x) {
    return x;
}
bool gen_script_script_option_equal(struct gen_script_script_option a, struct gen_script_script_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int gen_script_script_option_compare(struct gen_script_script_option a, struct gen_script_script_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grapheme_break_class_list grapheme_break_class_list_clone(struct grapheme_break_class_list x) {
    struct grapheme_break_class_list copy = COPY(x);
    return copy;
}
bool grapheme_break_class_list_equal(struct grapheme_break_class_list a, struct grapheme_break_class_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int grapheme_break_class_list_compare(struct grapheme_break_class_list a, struct grapheme_break_class_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct indic_conjunct_break_list indic_conjunct_break_list_clone(struct indic_conjunct_break_list x) {
    struct indic_conjunct_break_list copy = COPY(x);
    return copy;
}
bool indic_conjunct_break_list_equal(struct indic_conjunct_break_list a, struct indic_conjunct_break_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int indic_conjunct_break_list_compare(struct indic_conjunct_break_list a, struct indic_conjunct_break_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_break_class_list line_break_class_list_clone(struct line_break_class_list x) {
    struct line_break_class_list copy = COPY(x);
    return copy;
}
bool line_break_class_list_equal(struct line_break_class_list a, struct line_break_class_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int line_break_class_list_compare(struct line_break_class_list a, struct line_break_class_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct east_asian_width_list east_asian_width_list_clone(struct east_asian_width_list x) {
    struct east_asian_width_list copy = COPY(x);
    return copy;
}
bool east_asian_width_list_equal(struct east_asian_width_list a, struct east_asian_width_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int east_asian_width_list_compare(struct east_asian_width_list a, struct east_asian_width_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
