// contract/cli/src/admission_sites.rs
#include "driver.h"

static struct compile_error_list admission_sites_group_drop_refusals(const struct plan *plan,
                                                                     struct slice target,
                                                                     const struct source_map *map);

// A lowering error with its id, message and span, as a compile error.
static struct compile_error admission_lower(struct slice id, struct slice message, struct syntax_span span) {
    return compile_error_from_lower_error((struct lower_error){.id = id, .message = message, .span = span});
}

// The first `reorderdrop` handler of a node.
static bool reorderdrop_handler(const struct plan *plan, const struct nodes_row *node, uint32_t *id) {
    for (uint32_t i = 0; i < node->handlers.len; i++) {
        if (plan_handler(plan, node->handlers.start + i)->event == EVENT_KIND_REORDERDROP) {
            *id = node->handlers.start + i;
            return true;
        }
    }
    return false;
}

// Source and saved plans report reminders and route results at different positions.
// Keep the checks on either side in the same order in both callers.
// admission_sites.rs:566-576
void admission_sites_check_layout_and_press(const struct plan *plan, struct slice target,
                                            const struct source_map *map, struct compile_error_list *errors) {
    EXTEND(errors, admission_sites_writing_mode_refusals(plan, target, map));
    EXTEND(errors, admission_sites_column_refusals(plan, target, map));
    struct compile_error_option pressed = admission_sites_pressed_child_refusal(plan, target, map);
    if (pressed.some)
        PUSH(errors, pressed.value);
    struct compile_error_option second = admission_sites_second_press_refusal(plan, target, map);
    if (second.some)
        PUSH(errors, second.value);
}

// admission_sites.rs:578-588
void admission_sites_check_node_features(const struct plan *plan, struct slice target,
                                         const struct source_map *map, struct compile_error_list *errors) {
    EXTEND(errors, admission_sites_value_refusals(plan, target, map));
    EXTEND(errors, admission_sites_group_drop_refusals(plan, target, map));
    EXTEND(errors, admission_sites_status_place_refusals(plan, target, map));
    EXTEND(errors, admission_sites_drag_refusals(plan, target, map));
}

// admission_sites.rs:641-652
struct compile_error_option admission_sites_route_result_refusal(const struct plan *plan, struct slice target,
                                                                 const struct sites *sites) {
    if (!plan->route_results.count)
        return (struct compile_error_option){};
    const struct route_results_row *row = &plan->route_results.at[0];
    if (slice_in(target, "ios", "macos", "android", "linux", "windows", "web"))
        return (struct compile_error_option){};
    struct syntax_span span = {};
    if (sites && row->action < sites->actions.count)
        span = sites->actions.at[row->action].span;
    return (struct compile_error_option){
        true,
        admission_lower(
            TEXT("route-result-target"),
            format("`{}` cannot deliver `result=` on push or back. Open a visit-local `dialog` and pass "
                   "the action directly.",
                   target),
            span),
    };
}

// admission_sites.rs:655-676
// Only the lists of iOS and macOS lift their selected rows together.
static struct compile_error_list admission_sites_group_drop_refusals(const struct plan *plan,
                                                                     struct slice target,
                                                                     const struct source_map *map) {
    struct compile_error_list out = {};
    if (slice_in(target, "ios", "macos"))
        return out;
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        uint32_t id = 0;
        if (!reorderdrop_handler(plan, node, &id) || !lists_drops_several(plan, node))
            continue;
        const struct handlers_row *handler = plan_handler(plan, id);
        struct slice name = plan_str(plan, plan_action(plan, handler->action)->name);
        struct admission_site site = {.kind = ADMISSION_SITE_HANDLER, .handler = {index, id}};
        struct slice_syntax_span_pair_option source =
            map ? source_map_admission_source(map, plan, site) : (struct slice_syntax_span_pair_option){};
        struct syntax_span span = source.some ? source.value.second : (struct syntax_span){};
        PUSH(&out,
             admission_lower(
                 TEXT("lower-handler-type"),
                 format("`{}` moves one row at a time, so `reorderdrop={}` cannot take `string[]`. Take "
                        "the key of the row, `action {}(key: string, before: string?)`, or target iOS or "
                        "macOS.",
                        target, name, name),
                 span));
    }
    return out;
}

// admission_sites.rs:678-684
struct compile_error_option admission_sites_system_spacing_error(struct slice target,
                                                                 struct syntax_span span) {
    if (slice_in(target, "ios", "macos"))
        return (struct compile_error_option){};
    return (struct compile_error_option){
        true,
        admission_lower(
            TEXT("lower-attr-value"),
            format("`-exact-system` is the distance that SwiftUI puts between views, and `{}` has none. "
                   "Write a number or a token of the app's design: `gap=\"space.sm\" "
                   "padding=\"space.md\"`.",
                   target),
            span),
    };
}

// admission_sites.rs:687-699
// A look of a grouped list that the platform has and Exact does not draw there.
struct compile_error_option admission_sites_list_look_error(struct slice target, struct slice word,
                                                            struct syntax_span span) {
    struct slice look, remedy;
    if (slice_is(word, "compact") && slice_is(target, "ios")) {
        look = TEXT("the `compact` spacing of a `listStyle`");
        remedy = TEXT(
            "Remove `compact`. For less space now, set `margin-top` and `margin-bottom` on the sections.");
    } else if (slice_is(word, "strong") && slice_in(target, "ios", "macos")) {
        look = TEXT("the prominent heading of a section, a `strong` in its `header`,");
        remedy = TEXT("Write a `text` there. For a larger one now, set `font-size=\"-exact-title3\"` on the "
                      "`header`.");
    } else {
        return (struct compile_error_option){};
    }
    return (struct compile_error_option){
        true,
        admission_lower(TEXT("lower-grouped-list"),
                        format("`{}` does not draw {} yet. {}", target, look, remedy), span),
    };
}

// admission_sites.rs:701-707
struct compile_error_option admission_sites_section_reorder_error(struct slice target,
                                                                  struct syntax_span span) {
    if (slice_in(target, "ios", "web"))
        return (struct compile_error_option){};
    return (struct compile_error_option){
        true,
        admission_lower(
            TEXT("lower-reorder-collection"),
            format("`{}` cannot reorder a grouped section. Remove `reorderdrop` and `reorderFor` or target "
                   "iOS or web.",
                   target),
            span),
    };
}

// admission_sites.rs:709-725
struct compile_error_list admission_sites_image_refusals(const struct plan *plan, struct slice target,
                                                         const struct source_map *map) {
    struct compile_error_list out = {};
    if (slice_in(target, "ios", "macos"))
        return out;
    struct size_list nodes = admission_sites_cache_only_images(plan);
    for (uint32_t i = 0; i < nodes.count; i++) {
        size_t node = nodes.at[i];
        struct slice_syntax_span_pair_option at =
            map ? source_map_named_binding_source(map, node, TEXT("loading"))
                : (struct slice_syntax_span_pair_option){};
        struct compile_error error = admission_lower(
            TEXT("lower-attr-value"),
            format(
                "`{}` cannot read an image with `loading=\"only-if-cached\"`. Target iOS or macOS, or omit "
                "`loading` to allow a download.",
                target),
            at.some ? at.value.second : (struct syntax_span){});
        error.file = at.some ? (struct slice_option){true, at.value.first} : (struct slice_option){};
        PUSH(&out, error);
    }
    return out;
}

// admission_sites.rs:728-736
struct compile_error source_map_return_default_error(struct slice target, struct syntax_span span) {
    return admission_lower(
        TEXT("lower-attr-value"),
        format("`{}` does not support `-exact-return-presses=\"default\"`. Remove it or use an "
               "explicit confirmation control.",
               target),
        span);
}
