// contract/lower/src/entry.rs
#include "lower.h"

static bool entry_finish_lower_result(struct lower_cx *cx,
                                      struct plan_sites_option_pair_lower_error_list_result result,
                                      struct lower_error_list asset_errors, struct lower_error_list unnamed,
                                      struct plan_sites_option_pair *out, struct lower_error_list *error);

// The closure `admit` of entry.rs:425-441: the components in `apart` expand for `checked`.
static struct components_admit_prepared_option entry_admit(
    const struct types_checked *checked, const struct expanded *expanded,
    struct framing_census_option *census, struct slice_set *apart, struct capture_sites capture,
    enum component_tier tier, const struct lower_options *options) {
    return components_admit_prepare_with_expanded_tier(
        checked->file, &checked->types, expanded, capture.kind != CAPTURE_SITES_VERIFICATION,
        component_tier_compiles_frames(tier), census->some ? &census->value : nullptr, apart, options);
}

// entry.rs:393-659
bool entry_lower_expanded(const struct types_checked *checked_ref, struct slice_option_json_ref_pair arg1,
                          struct capture_sites_profile_component_tier_triple arg2,
                          struct lower_error_list *warned, struct origin_origin *origin,
                          struct lower_options options, struct lower_capture *capture_out,
                          struct slice_set apart, struct entry_lowered *out, struct lower_error_list *error) {
    struct slice_option asset_root = arg1.first;
    const struct json *manifest = arg1.second;
    struct capture_sites capture = arg2.first;
    enum profile profile = arg2.second;
    enum component_tier tier = arg2.third;

    bool compile_components = component_tier_compiles_defs(tier);
    struct file_tokens var_tokens = file_tokens_new(checked_ref->file);
    struct types_checked_option_syntax_span_slice_pair_list_pair carried =
        var_tokens_carry(checked_ref, &var_tokens);
    const struct types_checked *checked = carried.first.some ? &carried.first.value : checked_ref;
    bool needs_chrome = chrome_needs_pass(checked->file);
    bool needs_a11y = a11y_merge_needs_pass(checked->expanded.root.view);
    bool transformed = needs_chrome || needs_a11y;
    struct expanded transformed_ex = {};
    if (transformed) {
        transformed_ex = expanded_clone(&checked->expanded);
        if (needs_chrome)
            TRY(chrome_lower_chrome(&transformed_ex.root.view, checked->file, error));
        if (needs_a11y)
            TRY(a11y_merge_lower_a11y_merge(&transformed_ex.root.view, error));
    }
    const struct expanded *full_ex = transformed ? &transformed_ex : &checked->expanded;

    bool env_census = components_census_env_enabled();
    struct framing_census_option census = {};
    if (env_census || options.capture_framing_census)
        census = (struct framing_census_option){true, framing_census_new(checked->file)};
    struct slice_set expands = slice_set_clone(apart);
    bool admits = compile_components && origin == nullptr;
    bool describes = labelled_by_describes(options.shortcut_platform);
    bool hidden = admits && lower_native_scene(profile, capture)
                  && labelled_by_is_hidden(checked->file, full_ex, describes);
    struct types_checked_option whole = {};
    if (hidden) {
        struct types_checked inlined = {};
        struct lower_error_list ignored = {};
        if (entry_check_inline(checked, capture, &inlined, &ignored))
            whole = (struct types_checked_option){true, inlined};
    }
    bool labelled = whole.some;
    struct components_admit_prepared_option selective = {};
    if (!labelled) {
        if (admits)
            selective = entry_admit(checked, full_ex, &census, &expands, capture, tier, &options);
        else if (census.some)
            framing_census_reject_all_unset(&census.value, compile_components ? TEXT("collection-origin")
                                                                              : TEXT("tier-inline"));
    }

    // When no definition survives admission, both the declarations and
    // their types must come from the same fully expanded check.
    bool used_fallback = !selective.some && full_ex->unexpanded.count > 0;
    struct types_checked fallback = {};
    if (used_fallback) {
        if (whole.some)
            fallback = whole.value;
        else
            TRY(entry_check_inline(checked, capture, &fallback, error));
        struct ast_node_list *view = &fallback.expanded.root.view;
        if (file_tokens_carried_rows(&var_tokens).count)
            var_tokens_carry_view(view, &var_tokens);
        if (needs_chrome)
            TRY(chrome_lower_chrome(view, checked->file, error));
        if (needs_a11y)
            TRY(a11y_merge_lower_a11y_merge(view, error));
        if (census.some)
            framing_census_mark_entry_fallback(&census.value);
        checked = &fallback;
        full_ex = &fallback.expanded;
    }

    // This page has every component expanded, so its admission is that of any other page.
    if (expands.count > apart.count || labelled || (used_fallback && apart.count > 0))
        selective = entry_admit(checked, full_ex, &census, &expands, capture, tier, &options);
    if (selective.some) {
        if (file_tokens_carried_rows(&var_tokens).count)
            var_tokens_carry_view(&selective.value.expanded.root.view, &var_tokens);
        if (needs_chrome)
            TRY(chrome_lower_chrome(&selective.value.expanded.root.view, checked->file, error));
        if (needs_a11y)
            TRY(a11y_merge_lower_a11y_merge_with_templates(
                &selective.value.expanded.root.view,
                (struct slice_expr_option_map_option){true, selective.value.a11y_templates}, error));
    }

    // The full check can expose a literal guard even when the initial
    // expansion kept its component shared. Collection origins keep both arms.
    bool ordinary = origin == nullptr;
    bool excluded = full_ex->folded_arms || (full_ex->decided_arms && full_ex->unexpanded.count == 0);
    bool retry = ordinary && excluded;
    struct lower_options retry_options = retry ? lower_options_clone(&options) : (struct lower_options){};
    bool refers = labelled_by_has_reference(full_ex->root.view, describes);
    bool again = false;
    if (selective.some) {
        again = refers;
        for (uint32_t i = 1; !again && i < selective.value.called.count; i++)
            again = buttons_undecided(selective.value.called.at[i].view).count > 0;
    }
    struct lower_options again_options = again ? lower_options_clone(&options) : (struct lower_options){};

    struct lower_cx cx = lower_cx_from_options(options);
    struct slice language = {};
    cx.page_language = (struct slice_option){};
    if (manifest) {
        const struct json *lang = json_get(manifest, TEXT("lang"));
        if (lang && json_is_text(lang, &language) && language.length)
            cx.page_language = (struct slice_option){true, language};
    }
    struct icons_target_list targets = icons_targets(asset_root, manifest);
    if (cx.reads.some)
        cx.reads.value.targets = icons_target_list_clone(targets);
    struct lower_error_list asset_errors = {};
    struct lower_error_list asset_warnings = {};
    if (asset_root.some && !lower_cx_stops_at_retention(&cx)) {
        bool native = false;
        EACH (target, targets)
            native = native || !slice_is(target->name, "web");
        struct lower_error_list_lower_error_list_pair checked_assets = bundled_check(
            full_ex->root.view, asset_root.value, native, cx.reads.some ? &cx.reads.value : nullptr);
        asset_errors = checked_assets.first;
        asset_warnings = checked_assets.second;
    }
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map text_styles = {};
    struct plan_sites_option_pair_lower_error_list_result result = {};
    result.ok =
        lower_with_sites(checked->file, &checked->types, full_ex, file_tokens_carried_rows(&var_tokens),
                         (struct slice_option_icons_target_list_pair){asset_root, targets}, capture, profile,
                         warned ? &text_styles : nullptr, origin, selective.some ? &selective.value : nullptr,
                         &cx, &result.value, &result.error);

    bool expand = again && (cx.apart.count > 0 || cx.in_canvas.count > again_options.in_canvas.count);
    if (expand) {
        EACH (name, cx.in_canvas)
            slice_set_add(&again_options.in_canvas, *name);
        EACH (name, apart)
            slice_set_add(&cx.apart, *name);
        return entry_lower_expanded(checked_ref, arg1, arg2, warned, nullptr, again_options, capture_out,
                                    cx.apart, out, error);
    }

    if (census.some) {
        if (result.ok) {
            framing_census_finalize(&census.value, &result.value.first, full_ex,
                                    selective.some ? &selective.value : nullptr, used_fallback);
            if (env_census)
                components_census_emit_env_report(&census.value);
        }
        if (cx.capture_framing_census)
            cx.framing_census = census;
    }

    struct lower_error_list_lower_error_syntax_span_list_pair_list_pair refusals =
        warnings_refusals_view(checked->file, full_ex, cx.shortcut_platform);
    struct lower_error_list unnamed = refusals.first;
    struct lower_error_list described = {};
    struct syntax_span_syntax_span_list_map calls = {};
    EACH (item, refusals.second) {
        bool kept = !slice_equal(item->first.id, DIALOG)
                    || (result.ok && !syntax_span_set_has(cx.titled_alerts, item->first.span));
        if (!kept)
            continue;
        PUSH(&described, item->first);
        syntax_span_syntax_span_list_map_put(&calls, item->first.span, item->second);
    }
    cx.unnamed_calls = calls;
    if (capture_out)
        *capture_out = lower_cx_take_capture(&cx);

    struct lower_error_list extra_warnings = asset_warnings;
    if (described_refuses(cx.shortcut_platform))
        EXTEND(&unnamed, described);
    else
        EXTEND(&extra_warnings, described);

    if (warned) {
        EXTEND(&extra_warnings, roles_unsupplied(full_ex->root.view, cx.shortcut_platform));
        struct lower_error_option fallback_warning = var_tokens_fallback_warning(carried.second);
        if (fallback_warning.some)
            PUSH(&extra_warnings, fallback_warning.value);
        bool warn_transformed = transformed && !used_fallback;
        struct types_checked warn_checked = {};
        if (warn_transformed)
            warn_checked = (struct types_checked){
                .file = checked->file, .types = types_clone(&checked->types), .expanded = transformed_ex};
        const struct types_checked *warn_ref = warn_transformed ? &warn_checked : checked;
        EXTEND(warned, warnings_with_text_styles(&cx, warn_ref, text_styles, extra_warnings));
        warnings_append(&result, warn_ref, warned);
    }

    struct plan_sites_option_pair built = {};
    TRY(entry_finish_lower_result(&cx, result, asset_errors, unnamed, &built, error));
    struct plan plan = built.first;
    struct sites_option sites = built.second;
    if (sites.some)
        sites_connect_saved_focus(&sites.value, &plan);

    // Check every declaration before dropping private entries. Collection
    // envelopes also refer to actions by id outside the ordinary plan.
    if (ordinary) {
        const struct expanded *ex = selective.some ? &selective.value.expanded : &checked->expanded;
        action_bodies_prune(&plan, sites.some ? &sites.value : nullptr, ex->action_instances);
    }
    if (sites.some)
        action_bodies_event_readers(&plan, &sites.value);

    struct pruned *pruned = nullptr;
    if (retry) {
        struct types_checked_option kept = entry_pruned(checked, capture);
        if (kept.some) {
            enum component_tier pruned_tier = used_fallback && !selective.some ? COMPONENT_TIER_INLINE : tier;
            pruned = BOX((struct pruned){kept.value, pruned_tier, retry_options});
        }
    }
    out->output = (struct plan_sites_option_pair){plan, sites};
    out->pruned = pruned;
    return true;
}

// entry.rs:662-676
// Preserve the checked type of each remaining slot or keep the full plan.
struct types_checked_option entry_pruned(const struct types_checked *checked, struct capture_sites capture) {
    const struct expanded *full = &checked->expanded;
    bool callers = capture.kind != CAPTURE_SITES_VERIFICATION;
    struct expanded_syntax_error_list_pair expansion = inline_expand_pruned(checked->file, callers, full);
    if (expansion.second.count)
        return (struct types_checked_option){};
    struct types_option projected = {};
    if (!components_frames_project_types(full, &checked->types, &expansion.first, true, &projected))
        return (struct types_checked_option){};
    struct types_checked pruned = {
        .file = checked->file,
        .types = projected.some ? projected.value : types_clone(&checked->types),
        .expanded = expansion.first,
    };
    return (struct types_checked_option){true, pruned};
}

// entry.rs:679-700
bool entry_check_inline(const struct types_checked *checked, struct capture_sites capture,
                        struct types_checked *out, struct lower_error_list *error) {
    const struct types_shapes *shapes = &checked->types.shapes;
    struct type_error_list errors = {};
    if (types_check_all_expanded(checked->file, capture_sites_is_mapped(capture),
                                 shapes->style_attr ? shapes->style_attr : tags_style, shapes->strings, out,
                                 &errors))
        return true;
    struct lower_error_list lowered = {};
    EACH (e, errors)
        PUSH(&lowered, {e->id, e->message, e->span});
    *error = lowered;
    return false;
}

// entry.rs:702-717
static bool entry_finish_lower_result(struct lower_cx *cx,
                                      struct plan_sites_option_pair_lower_error_list_result result,
                                      struct lower_error_list asset_errors, struct lower_error_list unnamed,
                                      struct plan_sites_option_pair *out, struct lower_error_list *error) {
    if (result.ok && asset_errors.count == 0 && unnamed.count == 0) {
        *out = result.value;
        return true;
    }
    struct lower_error_list fatal = {};
    if (!result.ok)
        EXTEND(&fatal, result.error);
    EXTEND(&fatal, unnamed);
    *error = theme_shown_errors(cx, error_merge_refusals(asset_errors, fatal));
    return false;
}
