// contract/cli/src/edits.rs
#include "driver.h"

static struct slice edits_sha256_revision(struct slice text);
static struct slice_option edits_unambiguous_tag_rename(struct slice tag);
static size_t edits_at_column(struct slice line, size_t start, uint32_t col);

// edits.rs:180-190
// Compute `"sha256:<64-hex>"` matching `exact_diag::revision`.
static struct slice edits_sha256_revision(struct slice text) {
    struct u8_x32 digest = sha256(text);
    return format("sha256:{}", hex_text(digest.at, sizeof digest.at));
}

// edits.rs:193-201
struct size_size_pair_option edits_span_byte_range(struct slice text, struct syntax_span span) {
    if (span.line == 0)
        return (struct size_size_pair_option){};
    size_t start = 0;
    for (uint32_t line = 1; line < span.line; line++) {
        uint32_t newline = slice_find(text, TEXT("\n"), start);
        if (newline == NONE)
            return (struct size_size_pair_option){};
        start = newline + 1;
    }
    struct slice rest = slice_from(text, start);
    uint32_t end = slice_find(rest, TEXT("\n"), 0);
    struct slice line = end == NONE ? rest : slice_to(rest, end);
    return (struct size_size_pair_option){true, edits_on_line(line, start, span)};
}

// edits.rs:234-243
struct size_size_pair_option edits_indexed_range(struct slice text, struct size_list *breaks,
                                                 struct syntax_span span) {
    if (span.line == 0)
        return (struct size_size_pair_option){};
    size_t line = span.line - 1;
    while (breaks->count <= line) {
        size_t start = breaks->count ? breaks->at[breaks->count - 1] + 1 : 0;
        if (start > text.length)
            return (struct size_size_pair_option){};
        struct slice rest = slice_from(text, start);
        uint32_t newline = slice_find(rest, TEXT("\n"), 0);
        PUSH(breaks, start + (newline == NONE ? rest.length : newline));
    }
    size_t start = line ? breaks->at[line - 1] + 1 : 0;
    struct slice text_line = slice_range(text, start, breaks->at[line]);
    return (struct size_size_pair_option){true, edits_on_line(text_line, start, span)};
}

// edits.rs:245-248
struct size_size_pair edits_on_line(struct slice line, size_t start, struct syntax_span span) {
    uint32_t end_col = span.end_col > span.col ? span.end_col : span.col;
    return (struct size_size_pair){edits_at_column(line, start, span.col),
                                   edits_at_column(line, start, end_col)};
}

// The byte offset of column `col` (1-based) in `line`, moved back to a character boundary.
static size_t edits_at_column(struct slice line, size_t start, uint32_t col) {
    size_t at = col ? col - 1 : 0;
    if (at >= line.length)
        return start + line.length;
    while (at && !slice_is_boundary(line, at))
        at--;
    return start + at;
}

// edits.rs:251-260
// Unambiguous non-Contract tag aliases harvested as `MachineApplicable` renames.
static struct slice_option edits_unambiguous_tag_rename(struct slice tag) {
    if (slice_is(tag, "hstack"))
        return (struct slice_option){true, TEXT("row")};
    if (slice_is(tag, "vstack"))
        return (struct slice_option){true, TEXT("column")};
    if (slice_is(tag, "divider"))
        return (struct slice_option){true, TEXT("hr")};
    if (slice_is(tag, "span"))
        return (struct slice_option){true, TEXT("text")};
    if (slice_is(tag, "img"))
        return (struct slice_option){true, TEXT("image")};
    return (struct slice_option){};
}

// edits.rs:262-283
struct diagnostic_fix edits_single_edit_fix(struct slice title, enum fix_applicability applicability,
                                            struct slice file, struct slice revision,
                                            struct size_size_pair span, struct slice replacement) {
    struct text_replacement_list replacements =
        LIST_OF(struct text_replacement_list, {span.first, span.second, replacement});
    struct file_replacement replaced = {file, revision, replacements};
    return (struct diagnostic_fix){title, applicability, LIST_OF(struct file_replacement_list, replaced)};
}

// edits.rs:293-295
struct slice file_fix_cache_revision(struct file_fix_cache *self, struct slice text) {
    if (!self->revision.some)
        self->revision = (struct slice_option){true, edits_sha256_revision(text)};
    return self->revision.value;
}

// edits.rs:296-299
struct size_size_slice_triple_list file_fix_cache_retired(struct file_fix_cache *self, struct slice text) {
    if (!self->retired.some)
        self->retired = (struct size_size_slice_triple_list_option){true, migrate_retired_edits(text)};
    return self->retired.value;
}

// edits.rs:317-640
struct diagnostic_fix_list edits_fixes_for_error_with_hole(const struct compile_error *error,
                                                           const struct hole_info *hole,
                                                           struct slice file_display, struct slice text,
                                                           struct size_size_pair_option range,
                                                           struct file_fix_cache *cache) {
    struct diagnostic_fix_list fixes = {};

    // Only a complete method rewrite is safe. A nearby edit can remove the name alone.
    // `syntax-method-form`: `length(xs)` -> `xs.length`, `method(recv, args)` -> `recv.method(args)`.
    if (slice_is(error->id, "syntax-method-form")) {
        if (range.some) {
            struct size_slice_pair_option rewritten = rewrite_method_form_call(text, range.value.first);
            if (rewritten.some) {
                PUSH(&fixes,
                     edits_single_edit_fix(format("Rewrite as method call `{}`", rewritten.value.second),
                                           FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                           file_fix_cache_revision(cache, text),
                                           (struct size_size_pair){range.value.first, rewritten.value.first},
                                           rewritten.value.second));
                return fixes;
            }
        }
    } else if (migrate_is_retired(error->id)) {
        if (range.some) {
            size_t start = range.value.first, end = range.value.second;
            struct size_size_slice_triple_list retired = file_fix_cache_retired(cache, text);
            size_t threshold = start > 2 ? start - 2 : 0;
            size_t first = 0, last = retired.count;
            while (first < last) {
                size_t mid = first + (last - first) / 2;
                if (retired.at[mid].first < threshold)
                    first = mid + 1;
                else
                    last = mid;
            }
            struct text_replacement_list matching = {};
            for (size_t i = first; i < retired.count && retired.at[i].first <= end + 2; i++)
                PUSH(&matching, {retired.at[i].first, retired.at[i].second, retired.at[i].third});
            if (matching.count) {
                struct file_replacement replaced = {file_display, file_fix_cache_revision(cache, text),
                                                    matching};
                struct diagnostic_fix fix = {format("Rewrite retired spelling ({})", error->id),
                                             FIX_APPLICABILITY_MACHINE_APPLICABLE,
                                             LIST_OF(struct file_replacement_list, replaced)};
                return LIST_OF(struct diagnostic_fix_list, fix);
            }
        }
    }

    // `syntax-brace-call-parens`: `text "hi"` inside `{ ... }` -> `text("hi")`.
    if (slice_is(error->id, "syntax-brace-call-parens") && range.some) {
        struct size_size_slice_triple_option rewritten = rewrite_brace_call_parens(text, range.value.first);
        if (rewritten.some) {
            PUSH(&fixes,
                 edits_single_edit_fix(TEXT("Wrap element arguments in parentheses"),
                                       FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                       file_fix_cache_revision(cache, text),
                                       (struct size_size_pair){rewritten.value.first, rewritten.value.second},
                                       rewritten.value.third));
            return fixes;
        }
    }

    // `syntax-nested-optional`: add the record the message declares and write its name.
    if (slice_is(error->id, "syntax-nested-optional")) {
        struct slice_option declared = {};
        EACH (piece, slice_split(error->message, TEXT("`"))) {
            if (slice_starts(*piece, TEXT("type "))) {
                declared = (struct slice_option){true, *piece};
                break;
            }
        }
        struct slice_option name = {};
        if (declared.some) {
            struct slice_list words = slice_split(declared.value, TEXT(" "));
            if (words.count > 1)
                name = (struct slice_option){true, words.at[1]};
        }
        // A type of several lines has only its last `?` as the span.
        struct size_size_pair_option written = {};
        if (range.some && !slice_starts(slice_from(text, range.value.first), TEXT("?")))
            written = range;
        if (declared.some && name.some && written.some) {
            struct slice title = format("Declare `{}` and write `{}?`", declared.value, name.value);
            PUSH(&fixes, edits_single_edit_fix(title, FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                               file_fix_cache_revision(cache, text), written.value,
                                               format("{}?", name.value)));
            struct slice gap = slice_ends(text, TEXT("\n")) ? TEXT("\n") : TEXT("\n\n");
            PUSH(
                &fixes.at[0].files.at[0].replacements,
                ((struct text_replacement){text.length, text.length, format("{}{}\n", gap, declared.value)}));
            return fixes;
        }
    }

    if (range.some) {
        struct diagnostic_fix_option fix =
            picked_path_fix(error, file_display, text, range.value, file_fix_cache_revision(cache, text));
        if (fix.some)
            return LIST_OF(struct diagnostic_fix_list, fix.value);
    }

    // Renamed element / style / event attributes via canonical `contract_lower::tags::renamed`.
    if (slice_in(error->id, "lower-unknown-attr", "lower-renamed-attr", "type-unknown-prop",
                 "syntax-renamed-attr")
        && range.some) {
        struct size_size_slice_triple ident = rewrite_ident_at(text, range.value.first, range.value.second);
        struct slice_option renamed = tags_renamed(ident.third);
        if (renamed.some && !slice_contains(renamed.value, TEXT(" "))) {
            PUSH(&fixes,
                 edits_single_edit_fix(format("Rename `{}` to `{}`", ident.third, renamed.value),
                                       FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                       file_fix_cache_revision(cache, text),
                                       (struct size_size_pair){ident.first, ident.second}, renamed.value));
            return fixes;
        }
    }

    // Unambiguous tag renames (`hstack` -> `row`, `vstack` -> `column`, `divider` -> `hr`, `span` -> `text`, `img` -> `image`).
    if (slice_is(error->id, "lower-unknown-tag") && range.some) {
        struct size_size_slice_triple ident = rewrite_ident_at(text, range.value.first, range.value.second);
        struct slice_option new_tag = edits_unambiguous_tag_rename(ident.third);
        if (new_tag.some) {
            PUSH(&fixes,
                 edits_single_edit_fix(format("Rename tag `{}` to `{}`", ident.third, new_tag.value),
                                       FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display,
                                       file_fix_cache_revision(cache, text),
                                       (struct size_size_pair){ident.first, ident.second}, new_tag.value));
            return fixes;
        }
    }

    // Exact-equivalent method/Math idiom rewrites (`contains` -> `includes`, `replace` -> `replaceAll`,
    //    `substring` -> `slice`, `Math.floor/ceil/round` -> `floor/ceil/round`).
    if (slice_in(error->id, "type-unknown-method", "type-refused-idiom", "type-unknown-name",
                 "type-unknown-field", "type-member-non-record", "syntax-refused-idiom", "syntax-method-call")
        && range.some) {
        struct size_size_slice_slice_tuple_option idiom =
            rewrite_exact_idiom(text, range.value.first, range.value.second);
        if (idiom.some) {
            PUSH(&fixes, edits_single_edit_fix(idiom.value.fourth, FIX_APPLICABILITY_MACHINE_APPLICABLE,
                                               file_display, file_fix_cache_revision(cache, text),
                                               (struct size_size_pair){idiom.value.first, idiom.value.second},
                                               idiom.value.third));
            return fixes;
        }
    }

    if (slice_is(error->id, "lower-level-without-heading") && range.some
        && slice_equal(slice_range(text, range.value.first, range.value.second), TEXT("aria-level"))) {
        size_t at = range.value.first;
        struct slice role = rewrite_needs_argument_comma(slice_to(text, at)) ? TEXT("role=\"heading\", ")
                                                                             : TEXT("role=\"heading\" ");
        PUSH(&fixes,
             edits_single_edit_fix(TEXT("Mark this element as a heading"), FIX_APPLICABILITY_POSSIBLY_WRONG,
                                   file_display, file_fix_cache_revision(cache, text),
                                   (struct size_size_pair){at, at}, role));
        return fixes;
    }

    // `lower-list-virtualized`: insert `virtualized=true` on `list`.
    if (slice_is(error->id, "lower-list-virtualized") && range.some) {
        struct size_slice_pair_option insert =
            rewrite_insert_virtualized_attr(text, range.value.first, range.value.second);
        if (insert.some) {
            PUSH(&fixes,
                 edits_single_edit_fix(
                     TEXT("Add `virtualized=true` to `list`"), FIX_APPLICABILITY_MACHINE_APPLICABLE,
                     file_display, file_fix_cache_revision(cache, text),
                     (struct size_size_pair){insert.value.first, insert.value.first}, insert.value.second));
            return fixes;
        }
    }

    // Contract Slate v1 / LLP 1249 local retired spellings (`exact fix`).
    if (slice_is(error->id, "type-unknown-prop")) {
        struct diagnostic_fix_option fix = size_prop_fix(error, file_display, text, cache);
        if (fix.some)
            return LIST_OF(struct diagnostic_fix_list, fix.value);
    }

    struct diagnostic_fix_option legacy = slate_legacy_fix(error, file_display, text, range, cache);
    if (legacy.some) {
        PUSH(&fixes, legacy.value);
        return fixes;
    }

    // `PossiblyWrong` suggestions (never auto-applied).
    if (slice_is(error->id, "syntax-no-out-member")) {
        if (range.some) {
            struct size_size_slice_triple ident =
                rewrite_ident_at(text, range.value.first, range.value.second);
            if (slice_is(ident.third, "out"))
                PUSH(&fixes, edits_single_edit_fix(
                                 TEXT("Replace `out` with `derive`"), FIX_APPLICABILITY_POSSIBLY_WRONG,
                                 file_display, file_fix_cache_revision(cache, text),
                                 (struct size_size_pair){ident.first, ident.second}, TEXT("derive")));
        }
    } else if (slice_is(error->id, "type-hole")) {
        if (range.some) {
            size_t start = range.value.first, end = range.value.second;
            struct hole_info_option owned_fallback = {};
            const struct hole_info *info = hole;
            if (!info) {
                owned_fallback = hole_info_from_message(error->message);
                if (owned_fallback.some)
                    info = &owned_fallback.value;
            }
            if (info && info->candidates.count == 1) {
                struct slice cand = info->candidates.at[0];
                size_t stop = end > start + 1 ? end : start + 1;
                if (stop > text.length)
                    stop = text.length;
                PUSH(&fixes, edits_single_edit_fix(format("Fill typed hole `?` with `{}`", cand),
                                                   FIX_APPLICABILITY_POSSIBLY_WRONG, file_display,
                                                   file_fix_cache_revision(cache, text),
                                                   (struct size_size_pair){start, stop}, cand));
            }
        }
    } else if (slice_is(error->id, "type-refinement-unproved")) {
        if (range.some) {
            size_t start = range.value.first, end = range.value.second;
            struct slice_slice_pair_option bounds = rewrite_parse_refinement_bounds(error->message);
            if (bounds.some) {
                struct slice expr_src = slice_trim(slice_range(text, start, end));
                if (expr_src.length) {
                    struct slice rep =
                        format("max({}, min({}, {}))", bounds.value.first, bounds.value.second, expr_src);
                    PUSH(&fixes, edits_single_edit_fix(format("Clamp expression with `{}`", rep),
                                                       FIX_APPLICABILITY_POSSIBLY_WRONG, file_display,
                                                       file_fix_cache_revision(cache, text),
                                                       (struct size_size_pair){start, end}, rep));
                }
            }
        }
    } else if (slice_is(error->id, "analyze-undeclared-capability")) {
        struct slice_option cap = rewrite_extract_backticked_after(error->message, TEXT("declare `"));
        if (!cap.some)
            cap = rewrite_extract_backticked_after(error->message, TEXT("add `"));
        if (cap.some) {
            struct size_option close_at = rewrite_find_app_uses_close_bracket(text);
            if (close_at.some) {
                size_t close = close_at.value;
                struct slice before = slice_trim_end(slice_to(text, close));
                struct slice sep = slice_ends(before, TEXT("[")) ? TEXT("") : TEXT(", ");
                PUSH(&fixes, edits_single_edit_fix(format("Add `{}` to `app ... uses [...]`", cap.value),
                                                   FIX_APPLICABILITY_POSSIBLY_WRONG, file_display,
                                                   file_fix_cache_revision(cache, text),
                                                   (struct size_size_pair){close, close},
                                                   format("{}{}", sep, cap.value)));
            }
        }
    } else if (slice_is(error->id, "type-match-nonexhaustive")) {
        struct slice_list missing = rewrite_extract_missing_match_arms(error->message);
        if (missing.count && range.some) {
            size_t start = range.value.first;
            struct size_bool_pair_option insert = rewrite_find_match_insert_point(text, start);
            if (insert.some) {
                size_t insert_at = insert.value.first;
                bool braced = insert.value.second;
                uint32_t newline = slice_rfind(slice_to(text, start), TEXT("\n"));
                size_t match_line_start = newline == NONE ? 0 : newline + 1;
                struct slice head = slice_range(text, match_line_start, start);
                size_t base_indent = 0;
                while (base_indent < head.length && head.at[base_indent] == ' ')
                    base_indent++;
                struct slice arm_indent = slice_repeat(TEXT(" "), base_indent + 2);
                struct slice body_indent = slice_repeat(TEXT(" "), base_indent + 4);
                bool is_expr_match =
                    braced && slice_contains(slice_range(text, start, insert_at), TEXT("=>"));
                struct builder inserted = {};
                EACH (m, missing) {
                    if (is_expr_match)
                        put(&inserted, format("{}case {} => ?\n", arm_indent, *m));
                    else if (braced)
                        put(&inserted, format("{}case {} {{ ? }}\n", arm_indent, *m));
                    else
                        put(&inserted, format("{}{}:\n{}?\n", arm_indent, *m, body_indent));
                }
                struct slice title;
                if (missing.count == 1) {
                    if (is_expr_match)
                        title = format("Insert missing arm `case {} => ?`", missing.at[0]);
                    else if (braced)
                        title = format("Insert missing arm `case {} {{ ? }}`", missing.at[0]);
                    else
                        title = format("Insert missing arm `{}: ?`", missing.at[0]);
                } else {
                    title = format("Insert {} missing match arms", missing.count);
                }
                PUSH(&fixes,
                     edits_single_edit_fix(title, FIX_APPLICABILITY_POSSIBLY_WRONG, file_display,
                                           file_fix_cache_revision(cache, text),
                                           (struct size_size_pair){insert_at, insert_at}, built(&inserted)));
            }
        }
    }

    return fixes;
}
