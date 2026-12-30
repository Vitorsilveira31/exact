// contract/cli/src/excerpt.rs
#include "driver.h"

// What `HashSet` compares for one diagnostic in `excerpt_cap_diagnostics`.
struct excerpt_key {
    struct slice id;
    struct slice_option file;
    uint32_t source_id, line, col;
    struct slice message;
};

static int excerpt_key_order(const void *a, const void *b) {
    const struct excerpt_key *x = a, *y = b;
    int c = slice_order(&x->id, &y->id);
    if (c == 0 && x->file.some != y->file.some)
        c = x->file.some ? 1 : -1;
    if (c == 0 && x->file.some)
        c = slice_order(&x->file.value, &y->file.value);
    if (c == 0)
        c = u32_order(&x->source_id, &y->source_id);
    if (c == 0)
        c = u32_order(&x->line, &y->line);
    if (c == 0)
        c = u32_order(&x->col, &y->col);
    if (c == 0)
        c = slice_order(&x->message, &y->message);
    return c;
}

SET(excerpt_key_set, struct excerpt_key, excerpt_key_order);

// The number at the end of `before`, after its last `(` or space, if that is a number.
static bool excerpt_count(struct slice before, size_t *out) {
    struct slice text = slice_trim_end(before);
    uint32_t start = text.length;
    while (start > 0 && text.at[start - 1] != '(' && text.at[start - 1] != ' ')
        start--;
    return slice_size(slice_from(text, start), out);
}

// excerpt.rs:78-114
struct compile_error_list excerpt_cap_diagnostics(struct compile_error_list all) {
    bool whole = false;
    EACH (e, all) {
        if (migrate_is_retired(e->id)) {
            whole = true;
            break;
        }
    }
    struct excerpt_key_set seen = {};
    struct compile_error_list out = {}, left = {};
    uint32_t listed = 0;
    EACH (e, all) {
        struct excerpt_key key = {e->id, e->file, e->span.source_id, e->span.line, e->span.col, e->message};
        if (!excerpt_key_set_add(&seen, key))
            continue;
        bool exempt =
            slice_equal(e->id, TEXT("analyze-read-after-assign")) || slice_equal(e->id, TEXT("type-hole"));
        if (!slice_equal(e->id, EXCERPT_MORE) && (whole || exempt || listed < MAX_DIAGNOSTICS)) {
            PUSH(&out, *e);
            listed++;
        } else {
            PUSH(&left, *e);
        }
    }
    struct compile_error *first = FIRST(left);
    if (first) {
        struct slice_size_pair_list counted = {};
        EACH (e, left) {
            EXTEND(&counted, excerpt_counted(e));
        }
        struct compile_error more = *first;
        more.id = EXCERPT_MORE;
        more.message = warning_rank_not_listed(TEXT("error"), counted);
        more.related = (struct related_location_list){};
        PUSH(&out, more);
    }
    return out;
}

// excerpt.rs:117-126
struct slice_size_pair_list excerpt_counted(const struct compile_error *e) {
    struct slice_size_pair_list out = {};
    if (!slice_equal(e->id, EXCERPT_MORE)) {
        struct slice_size_pair pair = {e->id, 1};
        PUSH(&out, pair);
        return out;
    }
    struct slice_list parts = slice_split(e->message, TEXT("`"));
    for (uint32_t k = 0; k + 1 < parts.count; k += 2) {
        size_t count;
        if (excerpt_count(parts.at[k], &count)) {
            struct slice_size_pair pair = {parts.at[k + 1], count};
            PUSH(&out, pair);
        }
    }
    return out;
}
