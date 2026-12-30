// contract/cli/src/retained.rs
#include "driver.h"

// Whether a design parses (`exact_forma::parse`).
static bool design_source_parses(const struct design_source *d) {
    struct design parsed = {};
    struct forma_diagnostic_list diagnostics = {};
    return syntax_parse(d->text, &parsed, &diagnostics);
}

// Equality of two `Option<Arc<Strings>>`, where null is `None`.
static bool strings_option_equal(const struct strings_strings *a, const struct strings_strings *b) {
    if (!a || !b)
        return a == b;
    return strings_strings_equal(a, b);
}

// retained.rs:90-116
struct types_expanded_pair_option retention_state_reuse(struct retention_state *self,
                                                        const struct ast_file *file,
                                                        struct strings_strings *strings, bool mapped) {
    struct retained_kept_option taken = TAKE(&self->offered);
    if (!taken.some)
        return (struct types_expanded_pair_option){};
    struct retained_kept offered = taken.value;
    // A design that doesn't parse is a doubt, whatever the loader made of
    // it: checked again (condition (c)).
    bool parses = !file->design.some || design_source_parses(&file->design.value);
    for (uint32_t i = 0; parses && i < file->package_designs.count; i++)
        parses = design_source_parses(&file->package_designs.at[i]);
    bool same = parses && offered.mapped == mapped && strings_option_equal(offered.strings, strings);
    if (same) {
        struct ast_file cleared_file = retained_cleared(file);
        same = ast_file_equal(&offered.file, &cleared_file);
    }
    if (!same) {
        // Declined, it stays offered: a write check keeps it.
        self->offered = (struct retained_kept_option){true, offered};
        return (struct types_expanded_pair_option){};
    }
    self->reused = true;
    self->offered_scan = offered.scan;
    return (struct types_expanded_pair_option){true, {offered.types, offered.expanded}};
}

// retained.rs:118-135
void retention_state_keep(struct retention_state *self, const struct ast_file *file,
                          struct strings_strings *strings, bool mapped, struct types_checked checked) {
    if (!self->keep)
        return;
    struct retained_kept kept = {
        .file = retained_cleared(file),
        .strings = strings,
        .mapped = mapped,
        .types = checked.types,
        .expanded = checked.expanded,
        .scan = TAKE(&self->capture.design_scan),
    };
    self->kept = (struct retained_kept_option){true, kept};
}

// retained.rs:137-148
bool retention_state_verify(struct retention_state *self, struct types_ref_expanded_ref_pair fresh,
                            struct types_ref_expanded_ref_pair reused) {
    // Rust compares the `{:?}` texts of the types. `struct types` has no C debug writer, so the
    // structural equality stands in for it. The two differ only for NaNs with different payloads,
    // which print alike but compare unequal here (`interval_equal` compares bits).
    bool same = types_equal(fresh.first, reused.first) && expanded_equal(fresh.second, reused.second);
    if (!same) {
        self->stale = true;
        self->offered_scan = (struct design_scan_option){};
    }
    return same;
}

// retained.rs:150-152
void retention_state_refused_fresh(struct retention_state *self) {
    self->stale = true;
}

// retained.rs:154-158
void retention_state_keep_paths(struct retention_state *self, struct slice_list paths) {
    if (self->keep)
        self->paths = slice_list_clone(paths);
}

// retained.rs:164-173
struct ast_file retained_cleared(const struct ast_file *file) {
    struct ast_file cleared = ast_file_clone(file);
    cleared.design = (struct design_source_option){};
    cleared.package_designs = (struct design_source_list){};
    // A second compile sets this, in a record that the first may not have.
    name_spans_vnext_mut(&cleared.names)->keep_keyed_calls = false;
    return cleared;
}

// retained.rs:266-268
bool retained_verifying(void) {
    return environment(TEXT("EXACT_FORMA_RETENTION_VERIFY")).some;
}
