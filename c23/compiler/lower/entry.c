// contract/lower/src/entry.rs
#include "lower.h"

static bool entry_check_no_typed_holes(const struct ast_file *file, struct lower_error_list *error);
static bool entry_lower_admitted_port(
    const struct types_checked *checked, struct slice_option_json_ref_pair assets,
    struct capture_sites capture, enum profile profile, enum component_tier tier,
    struct lower_error_list *warned,
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context,
    struct lower_options options, struct lower_capture *capture_out,
    struct lowered_plan_sites_option_pair *out, struct lower_error_list *error);
static bool entry_lower_for_port(const struct types_checked *checked,
                                 struct slice_option_json_ref_pair assets, struct capture_sites capture,
                                 enum profile profile, struct lower_error_list *warned,
                                 struct origin_origin *origin, bool compile_components,
                                 struct plan_sites_option_pair *out, struct lower_error_list *error);
static bool entry_lower_for_port_tier(const struct types_checked *checked,
                                      struct slice_option_json_ref_pair arg1, struct capture_sites capture,
                                      enum profile profile, struct lower_error_list *warned,
                                      struct origin_origin *origin, enum component_tier tier,
                                      struct lower_options options, struct lower_capture *capture_out,
                                      struct plan_sites_option_pair *out, struct lower_error_list *error);

// entry.rs:27-29
bool component_tier_compiles_defs(enum component_tier self) {
    return self != COMPONENT_TIER_INLINE;
}

// entry.rs:32-34
bool component_tier_compiles_frames(enum component_tier self) {
    return self == COMPONENT_TIER_FRAMES;
}

// entry.rs:83-96
static bool entry_check_no_typed_holes(const struct ast_file *file, struct lower_error_list *error) {
    struct syntax_span_list holes = ast_file_typed_holes(file);
    if (!holes.count)
        return true;
    EACH (span, holes)
        PUSH(error,
             ((struct lower_error){
                 TEXT("lower-typed-hole"),
                 TEXT("typed hole `?` cannot be lowered into a plan: replace `?` with a concrete expression "
                      "before release build"),
                 *span}));
    return false;
}

// entry.rs:102-121
bool entry_lower_all(const struct types_checked *checked, const struct analysis *_analysis,
                     struct slice_option asset_root, struct capture_sites capture, enum profile profile,
                     struct lower_error_list *warned, struct plan_sites_option_pair *out,
                     struct lower_error_list *error) {
    (void)_analysis;
    TRY(entry_check_no_typed_holes(checked->file, error));
    struct lower_error refusal = {};
    if (!collection_check_collection_port(checked->file, &refusal)) {
        PUSH(error, refusal);
        return false;
    }
    struct slice_option_json_ref_pair assets = {asset_root, nullptr};
    return entry_lower_for_port(checked, assets, capture, profile, warned, nullptr, true, out, error);
}

// entry.rs:208-247
bool entry_lower_admitted_with_options(
    const struct types_checked *checked, struct slice_option_json_ref_pair assets,
    struct capture_sites capture, enum profile profile, bool port, enum component_tier tier,
    struct lower_error_list *warned,
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context,
    struct lower_options options, struct lower_capture *capture_out,
    struct lowered_plan_sites_option_pair *out, struct lower_error_list *error) {
    TRY(entry_check_no_typed_holes(checked->file, error));
    if (port && ast_file_collections(checked->file).count)
        return entry_lower_admitted_port(checked, assets, capture, profile, tier, warned, finalize_account,
                                         context, options, capture_out, out, error);
    struct lower_error refusal = {};
    if (!collection_check_collection_port(checked->file, &refusal)) {
        PUSH(error, refusal);
        return false;
    }
    struct plan_sites_option_pair lowered;
    TRY(entry_lower_for_port_tier(checked, assets, capture, profile, warned, nullptr, tier, options,
                                  capture_out, &lowered, error));
    out->first = (struct lowered_plan){.kind = LOWERED_PLAN_ORDINARY, .ordinary = lowered.first};
    out->second = lowered.second;
    return true;
}

// entry.rs:250-283
static bool entry_lower_admitted_port(
    const struct types_checked *checked, struct slice_option_json_ref_pair assets,
    struct capture_sites capture, enum profile profile, enum component_tier tier,
    struct lower_error_list *warned,
    bool (*finalize_account)(void *context, struct plan *, struct lower_error *error), void *context,
    struct lower_options options, struct lower_capture *capture_out,
    struct lowered_plan_sites_option_pair *out, struct lower_error_list *error) {
    struct origin_origin_option origin = {};
    struct lower_error refusal = {};
    if (!origin_origin_new(checked->file, &origin, &refusal)) {
        PUSH(error, refusal);
        return false;
    }
    if (origin.some) {
        origin.value.finalize_account = finalize_account;
        origin.value.finalize_account_context = context;
    }
    struct plan_sites_option_pair lowered;
    TRY(entry_lower_for_port_tier(checked, assets, capture, profile, warned,
                                  origin.some ? &origin.value : nullptr, tier, options, capture_out, &lowered,
                                  error));
    if (origin.some) {
        struct collection_plan_u8_list_pair encoded;
        if (!origin_origin_encode(&origin.value, lowered.first, &encoded, &refusal)) {
            PUSH(error, refusal);
            return false;
        }
        out->first = (struct lowered_plan){.kind = LOWERED_PLAN_COLLECTION,
                                           .collection = {encoded.first, encoded.second}};
    } else {
        out->first = (struct lowered_plan){.kind = LOWERED_PLAN_ORDINARY, .ordinary = lowered.first};
    }
    out->second = lowered.second;
    return true;
}

// entry.rs:285-310
static bool entry_lower_for_port(const struct types_checked *checked,
                                 struct slice_option_json_ref_pair assets, struct capture_sites capture,
                                 enum profile profile, struct lower_error_list *warned,
                                 struct origin_origin *origin, bool compile_components,
                                 struct plan_sites_option_pair *out, struct lower_error_list *error) {
    enum component_tier tier = compile_components ? COMPONENT_TIER_FRAMES : COMPONENT_TIER_INLINE;
    return entry_lower_for_port_tier(checked, assets, capture, profile, warned, origin, tier,
                                     (struct lower_options){}, nullptr, out, error);
}

// entry.rs:313-378
static bool entry_lower_for_port_tier(const struct types_checked *checked,
                                      struct slice_option_json_ref_pair arg1, struct capture_sites capture,
                                      enum profile profile, struct lower_error_list *warned,
                                      struct origin_origin *origin, enum component_tier tier,
                                      struct lower_options options, struct lower_capture *capture_out,
                                      struct plan_sites_option_pair *out, struct lower_error_list *error) {
    bool compile_components = component_tier_compiles_defs(tier);
    TRY(entry_check_no_typed_holes(checked->file, error));
    if (capture_sites_is_mapped(capture) && !checked->expanded.instances.count) {
        PUSH(error, ((struct lower_error){
                        TEXT("lower-source-sites"),
                        TEXT("mapped lowering needs source provenance from `check_all(file, true)`"),
                        checked->expanded.root.span}));
        return false;
    }
    struct types_checked inlined;
    if (!compile_components && checked->expanded.unexpanded.count) {
        TRY(entry_check_inline(checked, capture, &inlined, error));
        checked = &inlined;
    }
    struct slice_option_json_ref_pair assets = arg1;
    struct capture_sites_profile_component_tier_triple args = {capture, profile, tier};
    struct slice_set none = {};
    struct entry_lowered full;
    TRY(entry_lower_expanded(checked, assets, args, warned, origin, options, capture_out, none, &full,
                             error));
    if (!full.pruned) {
        *out = full.output;
        return true;
    }

    // Only the full expansion can supply all diagnostics and their sites.
    struct pruned *next = full.pruned;
    struct plan_sites_option_pair result;
    for (;;) {
        struct capture_sites_profile_component_tier_triple next_args = {capture, profile, next->tier};
        struct lower_capture own = {};
        struct lower_error_list discarded = {};
        struct entry_lowered lowered;
        if (!entry_lower_expanded(&next->checked, assets, next_args, nullptr, nullptr, next->options, &own,
                                  none, &lowered, &discarded)) {
            *out = full.output;
            return true;
        }
        // With fewer calls left, no body may be worth sharing. Lowering then checked the file
        // inline, with both arms, which can be pruned in turn.
        if (lowered.pruned) {
            next = lowered.pruned;
            continue;
        }
        if (capture_out)
            capture_out->delays = own.delays;
        result = lowered.output;
        break;
    }
    if (result.second.some) {
        struct plan_sites_pair *unpruned = nullptr;
        if (full.output.second.some)
            unpruned = BOX(((struct plan_sites_pair){full.output.first, full.output.second.value}));
        result.second.value.unpruned = unpruned;
    }
    *out = result;
    return true;
}
