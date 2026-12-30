// text/engine/src/bidi/sequence.rs
#include "../text.h"

static enum bidi_class sequence_as_strong(enum bidi_class c);

// sequence.rs:5-7
bool sequence_neutral(enum bidi_class c) {
    return c == BIDI_CLASS_B || c == BIDI_CLASS_S || c == BIDI_CLASS_WS || c == BIDI_CLASS_ON
           || c == BIDI_CLASS_FSI || c == BIDI_CLASS_LRI || c == BIDI_CLASS_RLI || c == BIDI_CLASS_PDI;
}

// sequence.rs:8-14
static enum bidi_class sequence_as_strong(enum bidi_class c) {
    return c == BIDI_CLASS_EN || c == BIDI_CLASS_AN ? BIDI_CLASS_R : c;
}

// The original index of position `i` of the sequence `seq`, or `i` itself when there is none.
static size_t sequence_at(struct size_list_option seq, size_t i) {
    return seq.some ? seq.value.at[i] : i;
}

// sequence.rs:15-178
void sequence_resolve_in_place(struct bidi_class_list *t, struct size_list_option seq,
                               struct bidi_class_list original, struct scalar_list chars, uint8_t level,
                               struct bidi_class_bidi_class_pair __arg5, struct work_work *work) {
    enum bidi_class eos = __arg5.first;
    enum bidi_class initial = __arg5.second;
    // W1–W3 use the original strong class until the European digits resolve.
    enum bidi_class prev = initial;
    enum bidi_class strong = initial;
    EACH (c, *t) {
        if (*c == BIDI_CLASS_NSM)
            *c = bidi_isolate(prev) || prev == BIDI_CLASS_PDI ? BIDI_CLASS_ON : prev;
        prev = *c;
        if (*c == BIDI_CLASS_EN && strong == BIDI_CLASS_AL)
            *c = BIDI_CLASS_AN;
        else if (*c == BIDI_CLASS_L || *c == BIDI_CLASS_R || *c == BIDI_CLASS_AL)
            strong = *c;
        if (*c == BIDI_CLASS_AL)
            *c = BIDI_CLASS_R;
    }
    for (size_t i = 1; i + 1 < t->count; i++) {
        if (t->at[i - 1] == BIDI_CLASS_EN && (t->at[i] == BIDI_CLASS_ES || t->at[i] == BIDI_CLASS_CS)
            && t->at[i + 1] == BIDI_CLASS_EN)
            t->at[i] = BIDI_CLASS_EN;
        else if (t->at[i - 1] == BIDI_CLASS_AN && t->at[i] == BIDI_CLASS_CS && t->at[i + 1] == BIDI_CLASS_AN)
            t->at[i] = BIDI_CLASS_AN;
    }
    size_t i = 0;
    while (i < t->count) {
        if (t->at[i] != BIDI_CLASS_ET) {
            i++;
            continue;
        }
        size_t start = i;
        while (i < t->count && t->at[i] == BIDI_CLASS_ET)
            i++;
        if ((start > 0 && t->at[start - 1] == BIDI_CLASS_EN) || (i < t->count && t->at[i] == BIDI_CLASS_EN))
            for (size_t k = start; k < i; k++)
                t->at[k] = BIDI_CLASS_EN;
    }
    enum bidi_class init_strong = initial == BIDI_CLASS_AL ? BIDI_CLASS_R : initial;
    strong = init_strong;
    EACH (c, *t) {
        if (*c == BIDI_CLASS_ET || *c == BIDI_CLASS_CS || *c == BIDI_CLASS_ES)
            *c = BIDI_CLASS_ON;
        else if (*c == BIDI_CLASS_EN && strong == BIDI_CLASS_L)
            *c = BIDI_CLASS_L;
        else if (*c == BIDI_CLASS_L || *c == BIDI_CLASS_R)
            strong = *c;
    }
    enum bidi_class embed = bidi_direction(level);
    // N0 visits matched pairs by opening position, including nested pairs.
    struct size_scalar_pair stack[63] = {};
    size_t stack_len = 0;
    struct work_parts_size_size_pair pairs = work_parts_size_size_pair_default();
    for (size_t k = 0; k < t->count; k++) {
        if (t->at[k] != BIDI_CLASS_ON)
            continue;
        uint32_t ch = chars.at[sequence_at(seq, k)];
        struct scalar_bidi_bracket_type_pair_option bracket = bidi_char_bidi_bracket(ch);
        if (!bracket.some)
            continue;
        if (bracket.value.second == BIDI_BRACKET_TYPE_OPEN) {
            if (stack_len == 63) {
                work_parts_size_size_pair_discard(pairs, work);
                pairs = work_parts_size_size_pair_default();
                break;
            }
            // Record the opening order now. A zero end marks an unmatched opener.
            stack[stack_len] = (struct size_scalar_pair){work_parts_size_size_pair_len(&pairs),
                                                         bidi_canonical(bracket.value.first)};
            work_parts_size_size_pair_push(&pairs, (struct size_size_pair){k, 0});
            stack_len++;
        } else {
            uint32_t target = bidi_canonical(ch);
            size_t found = stack_len;
            while (found > 0 && stack[found - 1].second != target)
                found--;
            if (found > 0) {
                size_t j = found - 1;
                work_parts_size_size_pair_get_mut(&pairs, stack[j].first)->second = k;
                stack_len = j;
            }
        }
    }
    size_t cursor = 0;
    enum bidi_class preceding = sequence_as_strong(init_strong);
    struct size_size_pair_list visited = work_parts_size_size_pair_iter(&pairs);
    EACH (pair, visited) {
        size_t open = pair->first;
        size_t close = pair->second;
        if (close == 0)
            continue;
        for (size_t k = cursor; k < open; k++) {
            enum bidi_class c = sequence_as_strong(t->at[k]);
            if (c == BIDI_CLASS_R || c == BIDI_CLASS_L)
                preceding = c;
        }
        cursor = open;
        struct bidi_class_option enclosed = {};
        for (size_t k = open + 1; k < close; k++) {
            enum bidi_class c = sequence_as_strong(t->at[k]);
            if (c == embed) {
                enclosed = (struct bidi_class_option){true, c};
                break;
            }
            if (c == BIDI_CLASS_R || c == BIDI_CLASS_L)
                enclosed = (struct bidi_class_option){true, c};
        }
        if (enclosed.some) {
            enum bidi_class c =
                enclosed.value == embed || preceding != enclosed.value ? embed : enclosed.value;
            const size_t ends[2] = {open, close};
            for (size_t n = 0; n < 2; n++) {
                size_t pos = ends[n];
                t->at[pos] = c;
                size_t j = pos + 1;
                while (j < t->count && original.at[sequence_at(seq, j)] == BIDI_CLASS_NSM) {
                    t->at[j] = c;
                    j++;
                }
            }
        }
    }
    work_parts_size_size_pair_discard(pairs, work);
    i = 0;
    while (i < t->count) {
        if (!sequence_neutral(t->at[i])) {
            i++;
            continue;
        }
        size_t start = i;
        while (i < t->count && sequence_neutral(t->at[i]))
            i++;
        enum bidi_class before = start > 0 ? sequence_as_strong(t->at[start - 1]) : init_strong;
        enum bidi_class after = sequence_as_strong(i < t->count ? t->at[i] : eos);
        enum bidi_class fill = before == after ? before : embed;
        for (size_t k = start; k < i; k++)
            t->at[k] = fill;
    }
}
