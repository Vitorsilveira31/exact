// contract/cli/src/edits.rs
#include "driver.h"

static struct size_size_slice_triple edits_minimal_diff_range(struct slice old, struct slice new);

MAP(edits_file_fix_caches, struct slice, struct file_fix_cache, slice_order);
MAP(edits_use_fixes_by_file, struct slice, struct diagnostic_fix_list, slice_order);

// The canonical path, or the path itself when `canonicalize` fails.
static struct slice edits_canonical_or(struct slice path) {
    struct slice canonical = {};
    struct file_error error = {};
    return path_canonical(path, &canonical, &error) ? canonical : path;
}

// The directory the `use` fixes of `path` are read from: its parent, or `.`, canonical when possible.
static struct slice edits_app_root(struct slice path) {
    struct slice_option parent = path_parent(path);
    struct slice root = parent.some && parent.value.length ? parent.value : TEXT(".");
    return edits_canonical_or(root);
}

static struct slice_option edits_text_option(const struct slice *text) {
    return text ? (struct slice_option){true, *text} : (struct slice_option){};
}

static struct slice edits_text_or_empty(struct slice_option text) {
    return text.some ? text.value : (struct slice){};
}

static struct active_policy *edits_policy(struct compile_cx *cx) {
    return cx->policy.some ? &cx->policy.value : nullptr;
}

// Puts `value` under `key` and gives back the value it replaced, if there was one.
static struct slice_option edits_overlay_put(struct slice_slice_map *map, struct slice key,
                                             struct slice value) {
    struct slice *old = slice_slice_map_get(*map, key);
    struct slice_option previous = old ? (struct slice_option){true, *old} : (struct slice_option){};
    slice_slice_map_put(map, key, value);
    return previous;
}

static void edits_overlay_restore(struct slice_slice_map *map, struct slice key,
                                  struct slice_option previous) {
    if (previous.some)
        slice_slice_map_put(map, key, previous.value);
    else
        slice_slice_map_remove(map, key, nullptr);
}

static int edits_by_warning_rank(void *context, const void *a, const void *b) {
    (void)context;
    uint8_t x = driver_warning_rank(a);
    uint8_t y = driver_warning_rank(b);
    return x < y ? -1 : x > y;
}

static int edits_by_span(const void *a, const void *b) {
    const struct text_replacement *x = a;
    const struct text_replacement *y = b;
    if (x->start != y->start)
        return x->start < y->start ? -1 : 1;
    if (x->end != y->end)
        return x->end < y->end ? -1 : 1;
    return 0;
}

// edits.rs:643-670
struct diagnostic_fix_option edits_use_fix_to_diagnostic_fix(struct slice file_display,
                                                             struct slice orig_text,
                                                             struct use_line_list lines,
                                                             struct file_fix_cache *cache) {
    if (!lines.count)
        return (struct diagnostic_fix_option){};
    struct slice updated = uses_apply(orig_text, lines);
    if (slice_equal(updated, orig_text))
        return (struct diagnostic_fix_option){};
    struct size_size_slice_triple diff = edits_minimal_diff_range(orig_text, updated);
    struct slice title = lines.count == 1 ? format("Add `{}`", lines.at[0].text)
                                          : format("Update {} `use` lines", lines.count);
    struct slice revision = file_fix_cache_revision(cache, orig_text);
    struct diagnostic_fix fix =
        edits_single_edit_fix(title, FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display, revision,
                              (struct size_size_pair){diff.first, diff.second}, diff.third);
    return (struct diagnostic_fix_option){true, fix};
}

// edits.rs:672-694
static struct size_size_slice_triple edits_minimal_diff_range(struct slice old, struct slice new) {
    size_t prefix = 0;
    size_t max_pre = old.length < new.length ? old.length : new.length;
    while (prefix < max_pre && old.at[prefix] == new.at[prefix])
        prefix++;
    while (prefix > 0 && (!slice_is_boundary(old, prefix) || !slice_is_boundary(new, prefix)))
        prefix--;
    size_t old_end = old.length;
    size_t new_end = new.length;
    while (old_end > prefix && new_end > prefix && old.at[old_end - 1] == new.at[new_end - 1]) {
        old_end--;
        new_end--;
    }
    while (old_end < old.length && !slice_is_boundary(old, old_end)) {
        old_end++;
        new_end++;
    }
    return (struct size_size_slice_triple){prefix, old_end, slice_range(new, prefix, new_end)};
}

// edits.rs:742-908
struct check_report edits_check_path_source_in(struct compile_cx *cx, struct slice path, struct slice src) {
    struct slice display = path;
    struct slice_slice_map files = {};
    slice_slice_map_put(&files, display, src);

    struct slice canonical = edits_canonical_or(path);
    struct slice_option prev_canon = edits_overlay_put(&cx->contract_overlays, canonical, src);
    struct slice_option prev_raw = {};
    if (!slice_equal(canonical, path))
        prev_raw = edits_overlay_put(&cx->contract_overlays, path, src);

    struct compile_error_list warnings = {};
    struct unit_compile_error_list_result_checked_diagnostics_pair pair =
        lowered_check_path_with_holes(cx, path, src, &warnings);
    struct unit_compile_error_list_result compiled = pair.first;
    struct checked_diagnostics checked = pair.second;
    SORT_WITH(&warnings, edits_by_warning_rank, nullptr);

    // Harvest multi-file missing-`use` fixes when any `contract-use-missing` fired.
    struct edits_file_fix_caches fix_caches = {};
    struct edits_use_fixes_by_file use_fixes_by_file = {};
    if (!compiled.ok) {
        bool use_missing = false;
        EACH (e, compiled.error)
            use_missing |= slice_equal(e->id, TEXT("contract-use-missing"));
        if (use_missing) {
            struct use_fix_list ufixes = {};
            struct compile_error_list collect_error = {};
            if (uses_use_fixes(cx, path, src, edits_app_root(path), &ufixes, &collect_error)) {
                EACH (uf, ufixes) {
                    struct slice fdisp = edits_display_for_target(display, canonical, uf->path);
                    struct slice ftext = src;
                    if (!slice_equal(uf->path, canonical) && !slice_equal(uf->path, path))
                        ftext = edits_text_or_empty(workspace_policy_diagnostic_source(
                            edits_policy(cx), uf->path,
                            edits_text_option(slice_slice_map_get(checked.texts, uf->path))));
                    bool fresh = false;
                    struct slice *slot = slice_slice_map_entry(&files, fdisp, &fresh);
                    if (fresh)
                        *slot = ftext;
                    ftext = *slot;
                    struct file_fix_cache *cache = edits_file_fix_caches_entry(&fix_caches, fdisp, nullptr);
                    struct diagnostic_fix_option df =
                        edits_use_fix_to_diagnostic_fix(fdisp, ftext, uf->lines, cache);
                    if (df.some) {
                        struct diagnostic_fix_list *list =
                            edits_use_fixes_by_file_entry(&use_fixes_by_file, fdisp, nullptr);
                        PUSH(list, df.value);
                    }
                }
            }
        }
    }

    struct compile_error_list all = {};
    if (!compiled.ok)
        EXTEND(&all, compiled.error);
    EXTEND(&all, warnings);

    struct check_diagnostic_list diagnostics = {};
    struct slice_slice_map display_cache = {};
    EACH (err, all) {
        struct slice p = err->file.some ? err->file.value : path;
        struct slice fdisp = display;
        if (!slice_equal(p, path) && !slice_equal(p, canonical)) {
            bool fresh = false;
            struct slice *shown = slice_slice_map_entry(&display_cache, p, &fresh);
            if (fresh)
                *shown = edits_display_for_target(display, canonical, p);
            fdisp = *shown;
        }
        // A related location in another file is shown with that file's text.
        EACH (r, err->related) {
            if (!r->file.some)
                continue;
            struct slice other = r->file.value;
            struct slice *held =
                slice_equal(other, canonical) ? nullptr : slice_slice_map_get(checked.texts, other);
            if (held && !slice_slice_map_has(files, other)) {
                struct slice_option text =
                    workspace_policy_diagnostic_source(edits_policy(cx), other, edits_text_option(held));
                if (text.some)
                    slice_slice_map_put(&files, other, text.value);
            }
        }
        bool fresh = false;
        struct slice *slot = slice_slice_map_entry(&files, fdisp, &fresh);
        if (fresh)
            *slot = slice_equal(p, canonical)
                        ? src
                        : edits_text_or_empty(workspace_policy_diagnostic_source(
                              edits_policy(cx), p, edits_text_option(slice_slice_map_get(checked.texts, p))));
        struct slice ftext = *slot;

        struct hole_info_option hole = {};
        if (slice_equal(err->id, TEXT("type-hole"))) {
            struct u32_u32_u32_u32_tuple key = {err->span.source_id, err->span.line, err->span.col,
                                                err->span.end_col};
            struct hole_info *found = u32_u32_u32_u32_tuple_hole_info_map_get(checked.holes, key);
            if (found) {
                hole = (struct hole_info_option){true, hole_info_clone(found)};
            } else {
                uint32_t matches = 0;
                EACH (e, checked.holes) {
                    if (e->key.second == err->span.line && e->key.third == err->span.col
                        && e->key.fourth == err->span.end_col) {
                        found = &e->value;
                        matches++;
                    }
                }
                if (matches == 1)
                    hole = (struct hole_info_option){true, hole_info_clone(found)};
            }
        }

        struct diagnostic_fix_list fixes = {};
        if (slice_equal(err->id, TEXT("contract-use-missing")))
            edits_use_fixes_by_file_remove(&use_fixes_by_file, fdisp, &fixes);
        if (!fixes.count && ftext.length) {
            struct file_fix_cache *cache = edits_file_fix_caches_entry(&fix_caches, fdisp, nullptr);
            struct size_size_pair_option range = edits_indexed_range(ftext, &cache->breaks, err->span);
            fixes = edits_fixes_for_error_with_hole(err, hole.some ? &hole.value : nullptr, fdisp, ftext,
                                                    range, cache);
            if (!fixes.count) {
                struct diagnostic_fix_option sibling =
                    rewrite_sibling_use_fix(edits_policy(cx), err, p, fdisp, ftext, cache);
                if (sibling.some)
                    PUSH(&fixes, sibling.value);
            }
        }
        struct check_diagnostic diagnostic = {*err, hole, fixes};
        PUSH(&diagnostics, diagnostic);
    }

    edits_overlay_restore(&cx->contract_overlays, canonical, prev_canon);
    if (!slice_equal(canonical, path))
        edits_overlay_restore(&cx->contract_overlays, path, prev_raw);

    return (struct check_report){display, compiled.ok, diagnostics, files};
}

// edits.rs:945-969
size_t edits_apply_replacements(struct slice *current, struct text_replacement_list edits) {
    // Two diagnostics can ask for the same edit, with others between them.
    struct text_replacement_list unique = {};
    for (uint32_t i = 0; i < edits.count; i++) {
        struct text_replacement *r = &edits.at[i];
        bool asked = false;
        for (uint32_t j = 0; j < unique.count && !asked; j++)
            asked = unique.at[j].start == r->start && unique.at[j].end == r->end
                    && slice_equal(unique.at[j].text, r->text);
        if (!asked)
            PUSH(&unique, *r);
    }
    SORT(&unique, edits_by_span);

    struct builder next = {};
    size_t cursor = 0;
    size_t count = 0;
    for (uint32_t i = 0; i < unique.count; i++) {
        struct text_replacement *r = &unique.at[i];
        if (r->start > r->end || !slice_is_boundary(*current, r->end))
            continue;
        if (r->start < cursor || !slice_is_boundary(*current, r->start))
            continue;
        put(&next, slice_range(*current, cursor, r->start));
        put(&next, r->text);
        cursor = r->end;
        count++;
    }
    if (count > 0) {
        put(&next, slice_from(*current, cursor));
        *current = built(&next);
    }
    return count;
}

// edits.rs:999-1012
struct slice edits_display_for_target(struct slice entry_display, struct slice entry_canon,
                                      struct slice candidate) {
    struct slice cand_canon = edits_canonical_or(candidate);
    return slice_equal(cand_canon, entry_canon) ? entry_display : candidate;
}
