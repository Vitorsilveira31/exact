// diag/src/apply.rs (plan_file) and diag/src/revision.rs (revision): applying structured edits,
// all checked before any is written.
#include "cli-fix.h"

struct slice cli_fix_revision(struct slice bytes) {
    struct u8_x32 digest = sha256(bytes);
    return format("sha256:{}", hex_text(digest.at, sizeof digest.at));
}

static bool same_replacement(const struct diag_replacement *a, const struct diag_replacement *b) {
    return a->start == b->start && a->end == b->end && slice_equal(a->text, b->text);
}

LIST(replacement_pointer_list, const struct diag_replacement *);

static int replacement_order(const void *a, const void *b) {
    const struct diag_replacement *x = *(const struct diag_replacement *const *)a;
    const struct diag_replacement *y = *(const struct diag_replacement *const *)b;
    if (x->start != y->start) return x->start < y->start ? -1 : 1;
    if (x->end != y->end) return x->end < y->end ? -1 : 1;
    return 0;
}

static bool splits_character(struct slice bytes, bool utf8, size_t at) {
    return utf8 && (at > bytes.length || !slice_is_boundary(bytes, (uint32_t)at));
}

// Checks the replacements against the file's bytes and computes its new content, or every error.
static bool apply_to(struct slice file, struct slice bytes, const struct diag_replacement *replacements,
                     uint32_t count, struct slice *out, struct cli_fix_edit_error_list *errors) {
    (void)file;
    bool utf8 = text_is_utf8(bytes);
    struct replacement_pointer_list sorted = {};
    for (uint32_t i = 0; i < count; i++) {
        const struct diag_replacement *r = &replacements[i];
        if (r->start > r->end || r->end > bytes.length || splits_character(bytes, utf8, r->start) ||
            splits_character(bytes, utf8, r->end)) {
            PUSH(errors, ((struct cli_fix_edit_error){.kind = CLI_FIX_EDIT_ERROR_OUT_OF_RANGE,
                                                      .start = r->start,
                                                      .end = r->end,
                                                      .len = bytes.length}));
            continue;
        }
        bool seen = false;
        EACH (previous, sorted)
            seen |= same_replacement(*previous, r);
        if (!seen) PUSH(&sorted, r);
    }
    SORT(&sorted, replacement_order);
    for (uint32_t i = 1; i < sorted.count; i++) {
        const struct diag_replacement *a = sorted.at[i - 1], *b = sorted.at[i];
        bool same_point = a->start == a->end && b->start == b->end && a->start == b->start;
        if (a->end > b->start || same_point)
            PUSH(errors, ((struct cli_fix_edit_error){.kind = CLI_FIX_EDIT_ERROR_OVERLAP,
                                                      .first_start = a->start,
                                                      .first_end = a->end,
                                                      .second_start = b->start,
                                                      .second_end = b->end}));
    }
    if (errors->count) return false;
    struct builder builder = {};
    size_t at = 0;
    EACH (replacement, sorted) {
        const struct diag_replacement *r = *replacement;
        put(&builder, slice_range(bytes, (uint32_t)at, (uint32_t)r->start));
        put(&builder, r->text);
        at = r->end;
    }
    put(&builder, slice_from(bytes, (uint32_t)at));
    *out = built(&builder);
    return true;
}

bool cli_fix_plan_file(struct slice file, struct slice bytes, const struct diag_file_edit **edits,
                       uint32_t count, struct cli_fix_planned *planned, struct cli_fix_edit_error_list *errors) {
    struct slice actual = cli_fix_revision(bytes);
    for (uint32_t i = 0; i < count; i++)
        if (!slice_equal(edits[i]->revision, actual)) {
            PUSH(errors, ((struct cli_fix_edit_error){.kind = CLI_FIX_EDIT_ERROR_STALE, .actual = actual}));
            return false;
        }
    struct diag_replacement_list all = {};
    for (uint32_t i = 0; i < count; i++)
        EXTEND(&all, edits[i]->replacements);
    struct slice after = {};
    if (!apply_to(file, bytes, all.at, all.count, &after, errors)) return false;
    *planned = (struct cli_fix_planned){
        .file = file, .before = actual, .after = cli_fix_revision(after), .bytes = after};
    return true;
}
