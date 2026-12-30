// contract/cli/src/sources/preflight.rs
#include "../driver.h"

static bool preflight_has_manifest_refusal(struct preflight_diagnostic_list diagnostics);
static bool preflight_finish_admission(struct loader loader, struct slice path,
                                       struct refused_refused *refused,
                                       struct ast_file_sources_sources_pair *out,
                                       struct compile_error_list *error);
static bool preflight_refused_data_header(struct slice prefix);

// preflight.rs:19-65
bool preflight_load_admitted(struct compile_cx *cx, struct slice path, const struct entry_source *source,
                             struct slice source_root, struct slice app, struct slice data_module,
                             struct refused_refused *refused, struct slice_option target,
                             struct captured_manifest_option captured,
                             struct ast_file_sources_sources_pair_compile_error_list_result *out,
                             struct preflight_diagnostic_list *error) {
    if (target.some)
        cx->page_target = target;
    struct loader loader = loader_new(cx, source_root, path, path, source->text, source->key);
    loader.manifest_root = app;
    struct slice_option admission_root = module_targets_relative_source_root(app, source_root);
    if (!admission_root.some) {
        struct preflight_diagnostic_list diagnostics = {};
        struct compile_error refusal =
            helpers_name_error(TEXT("contract-use-path"),
                               TEXT("keep the app and its Contract source on the same filesystem path root"),
                               (struct syntax_span){});
        PUSH(&diagnostics, preflight_source_diagnostic(refusal, path));
        *error = diagnostics;
        return false;
    }
    loader.sources.admission_root = admission_root.value;
    struct preflight_diagnostic_list diagnostics = loader_admit_document(
        &loader, app, source->key, (struct slice_option){true, source->text},
        (struct slice_option){true, data_module}, target, manifest_inspect_captured(app, captured),
        (struct package_use_list){}, true, true);
    if (preflight_has_manifest_refusal(diagnostics)) {
        loader_observe_paths(&loader);
        *error = diagnostics;
        return false;
    }
    out->ok = preflight_finish_admission(loader, path, refused, &out->value, &out->error);
    return true;
}

// preflight.rs:67-73
static bool preflight_has_manifest_refusal(struct preflight_diagnostic_list diagnostics) {
    EACH (issue, diagnostics)
        if (issue->pointer.length || slice_starts(issue->code, TEXT("manifest-"))
            || preflight_diagnostic_source_span(issue).some)
            return true;
    return false;
}

// preflight.rs:75-101
static bool preflight_finish_admission(struct loader loader, struct slice path,
                                       struct refused_refused *refused,
                                       struct ast_file_sources_sources_pair *out,
                                       struct compile_error_list *error) {
    struct compile_error_list edge_errors = TAKE(&loader.edge_errors);
    *refused = TAKE(&loader.refused);
    if (edge_errors.count) {
        loader_observe_paths(&loader);
        *error = edge_errors;
        return false;
    }
    // Preserve partial checking of syntax failures without a package refusal.
    struct unit_compile_error_list_result authored = {.ok = !refused->whole};
    struct ast_file file = {};
    struct compile_error_list errors = {};
    bool loaded = loader_finish(&loader, path, authored, &file, &errors);
    loader_observe_paths(&loader);
    struct refused_refused later = TAKE(&loader.refused);
    EXTEND(&refused->errors, later.errors);
    EXTEND(&refused->hidden, later.hidden);
    refused->whole |= later.whole;
    if (!loaded) {
        *error = errors;
        return false;
    }
    out->first = file;
    out->second = loader.sources;
    return true;
}

// preflight.rs:244-272
// Follow possible source values only. A path in a condition need not be an image.
void preflight_check_android_image(const struct expr *src, struct compile_error_list *errors) {
    switch (src->kind) {
    case EXPR_STR: {
        struct slice path = src->str.text;
        struct slice relative = path;
        while (slice_starts(relative, TEXT("./")))
            relative = slice_from(relative, 2);
        struct slice_option extension = path_extension(path);
        if (slice_starts(relative, TEXT("assets/")) && extension.some
            && slice_equal_ignore_case(extension.value, TEXT("svg"))) {
            struct compile_error refusal = helpers_name_error(
                TEXT("android-svg-image"),
                format("Android cannot load `{}` as an image. Use an inline `svg` or a PNG asset.", path),
                src->str.span);
            PUSH(errors, refusal);
        }
        break;
    }
    case EXPR_TERNARY:
        preflight_check_android_image(src->ternary.yes, errors);
        preflight_check_android_image(src->ternary.no, errors);
        break;
    case EXPR_MATCH:
        preflight_check_android_image(src->match.some, errors);
        preflight_check_android_image(src->match.none, errors);
        break;
    case EXPR_LET:
        preflight_check_android_image(src->let.body, errors);
        break;
    default:
        break;
    }
}

// preflight.rs:275-281
// Only the header needs to be known. The payload may depend on the current row.
static bool preflight_refused_data_header(struct slice prefix) {
    uint32_t end = slice_find(prefix, TEXT(","), 0);
    if (end == NONE)
        return false;
    struct url_refusal refusal = {};
    if (url_admit_url_scheme(slice_to(prefix, end + 1), URL_SINK_IMAGE_SRC, (struct slice_list){}, &refusal))
        return false;
    return refusal.kind == URL_REFUSAL_DISALLOWED_DATA_URL;
}

// preflight.rs:285-326
// Follow possible prefixes of the result, skipping conditions and payloads.
// Preflight runs before type checking, so a cycle of calls must terminate.
bool preflight_refused_image_data_url(
    size_t unit, const struct expr *src,
    const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *imports,
    struct size_expr_ref_pair_option (*body)(void *context, struct slice), void *context) {
    LIST(pending, struct size_expr_ref_pair);
    struct pending pending = {};
    struct slice_set called = {};
    PUSH(&pending, {unit, src});
    while (pending.count) {
        struct size_expr_ref_pair cur = *POP(&pending);
        const struct expr *e = cur.second;
        switch (e->kind) {
        case EXPR_STR:
            if (preflight_refused_data_header(e->str.text))
                return true;
            break;
        case EXPR_TEMPLATE:
            if (e->template.parts.count) {
                const struct template_part *first = &e->template.parts.at[0];
                if (first->kind == TEMPLATE_PART_TEXT) {
                    if (preflight_refused_data_header(first->text))
                        return true;
                } else {
                    PUSH(&pending, {cur.first, &first->expr});
                }
            }
            break;
        case EXPR_BINARY:
            if (e->binary.op == BIN_OP_ADD)
                PUSH(&pending, {cur.first, e->binary.left});
            break;
        case EXPR_LET:
            PUSH(&pending, {cur.first, e->let.body});
            break;
        case EXPR_TERNARY:
            PUSH(&pending, {cur.first, e->ternary.yes});
            PUSH(&pending, {cur.first, e->ternary.no});
            break;
        case EXPR_MATCH:
            PUSH(&pending, {cur.first, e->match.some});
            PUSH(&pending, {cur.first, e->match.none});
            break;
        case EXPR_ENUM_MATCH:
            EACH (arm, e->enum_match.arms)
                PUSH(&pending, {cur.first, &arm->body});
            break;
        case EXPR_CALL: {
            struct slice key = preflight_scoped(imports, cur.first, SCOPE_KIND_CALL, e->call.name);
            if (slice_set_add(&called, key)) {
                struct size_expr_ref_pair_option found = body(context, key);
                if (found.some)
                    PUSH(&pending, found.value);
            }
            break;
        }
        default:
            break;
        }
    }
    return false;
}

// preflight.rs:328-335
void preflight_needs_standalone(struct issues *issues, struct slice call, struct slice package,
                                struct slice host, struct slice feature) {
    issues_named(
        issues, TEXT("contract-module-target-unsupported"), TEXT("/packages"), package,
        format("Use {} from {} on {} in a standalone app without {}.", call, package, host, feature));
}
