// text/engine/src/lines/prepare.rs
#include "../../layout-block/layout-block.h"

// The steps of a paragraph (`Prepared::prepare_steps`), defined in prepare-2.c.
bool prepared_prepared_prepare_steps(struct items_items *items, struct style_text_style_list *owned_styles,
                                     struct lines_settings settings, struct shaper *shaper,
                                     struct checkpoint_ref_break_state_pair_option seed, bool editable,
                                     struct work_work work, struct prepared_prepared *out,
                                     struct layout_refusal *error);

// prepare.rs:18-20
struct items_items preparation_batch_shaper_collect_items(struct fragment_arena releases) {
    return items_items_with_releases(releases);
}

// The admission of each style and the steps of the paragraph, in the order of the Rust future.
static bool preparation_batch_shaper_prepare(struct items_items *items, struct style_text_style_list *styles,
                                             struct lines_settings settings, struct batch_shaper *shaper,
                                             struct available_option intrinsic,
                                             struct fragment_arena releases,
                                             struct prepared_prepared_batch_shaper_pair *out,
                                             struct layout_refusal *error) {
    struct work_work work = work_work_scheduled(releases);
    for (size_t i = 0; i < styles->count; i++)
        if (!lines_settings_admit_style(&settings, &styles->at[i], i == 0, error))
            return false;
    struct shaper services = batch_shaper_as_shaper(shaper);
    struct prepared_prepared prepared;
    if (!prepared_prepared_prepare_steps(items, styles, settings, &services,
                                         (struct checkpoint_ref_break_state_pair_option){}, false, work,
                                         &prepared, error))
        return false;
    // A deterministic fallback lets this pass finish, but its runs must not enter the paragraph cache.
    EACH (entry, shaper->ready) {
        if (!entry->value.some || entry->value.value.ok)
            continue;
        if (entry->value.value.error == SHAPE_FAILURE_UNAVAILABLE) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                             .unlinked_solver = TEXT("shaping")};
            return false;
        }
        prepared.core->shape_failure = (struct shape_failure_option){true, entry->value.value.error};
    }
    if (intrinsic.some)
        prepared_prepared_set_filter(&prepared, intrinsic.value.kind == AVAILABLE_MIN_CONTENT
                                                    ? BREAK_FILTER_MIN_CONTENT
                                                    : BREAK_FILTER_MAX_CONTENT);
    *out = (struct prepared_prepared_batch_shaper_pair){prepared, *shaper};
    return true;
}

// prepare.rs:22-54
bool preparation_batch_shaper_new(struct items_items items, struct style_text_style_list *styles,
                                  struct lines_settings settings, struct batch_shaper shaper,
                                  struct layout_unit_option basis, const struct calc_table *calc,
                                  struct available_option intrinsic, struct fragment_arena releases,
                                  struct preparation_batch_shaper *out, struct layout_refusal *error) {
    items_items_attach_releases(&items, fragment_arena_clone(&releases));
    if (!lines_settings_resolve_indent(&settings, *styles, basis, calc, error)) {
        items_items_drop(&items);
        return false;
    }
    struct prepared_prepared_batch_shaper_pair pair;
    struct layout_refusal refusal;
    struct prepared_prepared_batch_shaper_pair_layout_refusal_result task = {};
    bool prepared = preparation_batch_shaper_prepare(&items, styles, settings, &shaper, intrinsic, releases,
                                                     &pair, &refusal);
    items_items_drop(&items);
    if (prepared) {
        task.ok = true;
        task.value = pair;
    } else {
        task.error = refusal;
    }
    out->task = task;
    return true;
}

// prepare.rs:56-63
struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option preparation_batch_shaper_step(
    struct preparation_batch_shaper *self, struct job_budget *budget) {
    if (!job_budget_charge(budget, 1))
        return (struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option){};
    return (struct prepared_prepared_batch_shaper_pair_layout_refusal_result_option){true, self->task};
}

// prepare.rs:66-84
struct itemize_run prepare_tab_space_run(const struct itemize_run *run, const struct style_text_style *root,
                                         struct shaper *shaper,
                                         struct font_instance_option_option *tab_face) {
    struct itemize_run space = *run;
    space.bytes = (struct size_range){0, 1};
    space.style = 0;
    if (!tab_face->some) {
        struct size_range_font_instance_pair_list faces =
            shaper->fallback(shaper->self, TEXT(" "), &root->font, root->lang);
        tab_face->some = true;
        tab_face->value = faces.count ? (struct font_instance_option){true, faces.at[0].second}
                                      : (struct font_instance_option){};
    }
    if (tab_face->value.some)
        space.font = tab_face->value.value;
    return space;
}

// prepare.rs:89-97
bool prepared_prepared_switch_to_min_intrinsic_step(struct prepared_prepared *self, size_t *_cursor,
                                                    size_t *_kept, struct job_budget *_budget) {
    (void)_cursor;
    (void)_kept;
    (void)_budget;
    prepared_prepared_set_filter(self, BREAK_FILTER_MIN_CONTENT);
    return true;
}

// prepare.rs:108-125
bool prepared_prepared_prepare_mode(struct items_items *items, struct style_text_style_list styles,
                                    struct lines_settings settings, struct shaper *shaper,
                                    struct checkpoint_ref_break_state_pair_option seed, bool editable,
                                    struct prepared_prepared *out, struct layout_refusal *error) {
    return prepared_prepared_prepare_steps(items, BOX(style_text_style_list_clone(styles)), settings, shaper,
                                           seed, editable, (struct work_work){}, out, error);
}
