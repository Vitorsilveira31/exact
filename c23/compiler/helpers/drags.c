// plan/kernel-helpers/src/drags.rs
#include "helpers.h"
#include "../core-plan/core-plan.h"

static struct bindings_row_option drags_last_style(const struct plan *plan, const struct nodes_row *node,
                                                   enum generated_style_id id);
static bool drags_all_words(const struct plan *plan, struct bindings_row b,
                            bool (*test)(void *context, struct slice), void *context);
static bool drags_itself(const struct plan *plan, const struct nodes_row *node);
static bool drags_ranges_over_lengths(const struct plan *plan, const struct nodes_row *node);

// drags.rs:20-22
// A later binding of a style replaces an earlier one.
static struct bindings_row_option drags_last_style(const struct plan *plan, const struct nodes_row *node,
                                                   enum generated_style_id id) {
    struct bindings_row_option last = {};
    struct u32_list ids = bindings_range_iter(node->bindings);
    EACH (binding_id, ids) {
        struct bindings_row b = plan_binding(plan, *binding_id);
        if (b.kind == BINDING_KIND_STYLE && b.id == id)
            last = (struct bindings_row_option){true, b};
    }
    return last;
}

struct drags_words {
    bool (*test)(void *context, struct slice);
    void *context;
    bool any, all;
};
static void drags_word(void *context, struct slice word) {
    struct drags_words *words = context;
    words->any = true;
    words->all &= words->test(words->context, word);
}

// drags.rs:25-32
// Whether `test` holds for each value of a style that can take known texts only.
static bool drags_all_words(const struct plan *plan, struct bindings_row b,
                            bool (*test)(void *context, struct slice), void *context) {
    struct drags_words words = {test, context, false, true};
    return code_closed_string_words(plan, b, drags_word, &words) && words.any && words.all;
}

// drags.rs:35-45
static bool drags_add_timeline_name(void *context, struct slice value) {
    struct slice_set *names = context;
    struct slice_list words = slice_split_ascii_whitespace(value);
    struct slice *name = FIRST(words);
    if (name && slice_starts(*name, TEXT("--")))
        slice_set_add(names, *name);
    return true;
}

struct slice_set drags_names(const struct plan *plan, const struct nodes_row *node,
                             enum generated_style_id id) {
    struct slice_set names = {};
    struct bindings_row_option b = drags_last_style(plan, node, id);
    if (b.some)
        drags_all_words(plan, b.value, drags_add_timeline_name, &names);
    return names;
}

// drags.rs:47-52
struct slice_set drags_all_names(const struct plan *plan, enum generated_style_id id) {
    struct slice_set all = {};
    EACH (node, plan->nodes) {
        struct slice_set names = drags_names(plan, node, id);
        EACH (name, names)
            slice_set_add(&all, *name);
    }
    return all;
}

// drags.rs:55-57
struct slice_set drags_dragged(const struct plan *plan) {
    return drags_all_names(plan, GENERATED_STYLE_ID_DRAG_TIMELINE);
}

struct drags_own {
    const struct plan *plan;
    const struct nodes_row *node;
    bool moves;
};
static bool drags_moves_along(void *context, struct slice value) {
    struct drags_own *own = context;
    struct drag_timeline_option drag = drag_timeline_parse(value);
    own->moves &= drag.some
                  && (!drag.value.name.some
                      || presentation_may_drag_along(own->plan, own->node, drag.value.axis == STYLE_TIMELINE_AXIS_X));
    return true;
}

// drags.rs:60-77
// Whether the element's own gesture moves it along the axis that its drag timeline reads.
static bool drags_itself(const struct plan *plan, const struct nodes_row *node) {
    timeline_link();
    struct drags_own own = {plan, node, true};
    struct bindings_row_option b = drags_last_style(plan, node, GENERATED_STYLE_ID_DRAG_TIMELINE);
    if (b.some)
        drags_all_words(plan, b.value, drags_moves_along, &own);
    if (!own.moves)
        return false;
    EACH (row, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*row, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR)
            || bindings_row_is_prop(*row, GENERATED_PROP_ID_HEIGHT_DRAG_FOR)
            || bindings_row_is_style(*row, GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME))
            return false;
    return true;
}

// drags.rs:79-89
static bool drags_lengths_only(void *, struct slice text) {
    struct animation_range_option range = animation_range_parse(text);
    if (!range.some || !range.value.value.some)
        return false;
    struct range_edge_x2 edges = range.value.value.value;
    for (size_t i = 0; i < sizeof edges.at / sizeof *edges.at; i++)
        if (edges.at[i].name.some || edges.at[i].offset.kind != RANGE_OFFSET_PX)
            return false;
    return true;
}

static bool drags_ranges_over_lengths(const struct plan *plan, const struct nodes_row *node) {
    timeline_link();
    struct bindings_row_option b = drags_last_style(plan, node, GENERATED_STYLE_ID_ANIMATION_RANGE);
    return b.some && drags_all_words(plan, b.value, drags_lengths_only, NULL);
}

// drags.rs:92-141
static bool drags_disjoint(struct slice_set a, struct slice_set b) {
    EACH (item, a)
        if (slice_set_has(b, *item))
            return false;
    return true;
}

static void drags_refuse(struct drags_refusal_list *out, uint32_t node, struct slice key,
                         struct slice message, struct slice hint) {
    PUSH(out, {node, key, message, hint});
}

struct drags_refusal_list drags_refusals(const struct plan *plan) {
    struct drags_refusal_list out = {};
    struct slice_set dragged = drags_dragged(plan);
    if (dragged.count == 0)
        return out;
    struct slice_set scrolled = drags_all_names(plan, GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME);
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        struct slice_set drag = drags_names(plan, node, GENERATED_STYLE_ID_DRAG_TIMELINE);
        if (drag.count && !drags_itself(plan, node))
            drags_refuse(
                &out, i, TEXT("drag-timeline"),
                TEXT("No gesture on this element moves it along the axis of its drag timeline, "
                     "so the timeline would stand still"),
                TEXT("Put `-exact-drag-timeline` on the element that its own `gesture` moves, such as "
                     "`gesture=\"swipe(right)\"` with `-exact-drag-timeline=\"--name x\"`. A swipe moves "
                     "along `x`, and `detents(translate, …)` along `y`. Use it without "
                     "`scroll-timeline`, `transformDragFor` or `heightDragFor` on it."));
        if (!drags_disjoint(drag, scrolled))
            drags_refuse(&out, i, TEXT("drag-timeline-name"),
                         TEXT("A drag timeline and a scroll timeline have the same name"),
                         TEXT("Give the drag and the scroller two names, and use the matching one in each "
                              "`animation-timeline`."));
        struct slice_set follows = drags_names(plan, node, GENERATED_STYLE_ID_ANIMATION_TIMELINE);
        if (!drags_disjoint(follows, drag))
            drags_refuse(
                &out, i, TEXT("drag-timeline-self"),
                TEXT("An element cannot animate on its own drag, because its gesture already sets its "
                     "transform and opacity"),
                TEXT("Move the animation to an element inside the one that is dragged."));
        if (!drags_disjoint(follows, dragged) && !drags_ranges_over_lengths(plan, node))
            drags_refuse(
                &out, i, TEXT("drag-timeline-range"),
                TEXT("An animation on a drag timeline needs an `animation-range` of two lengths"),
                TEXT("Give the animated element two lengths, such as `animation-range=\"0px 64px\"`. "
                     "A drag has no length to take a percentage of."));
    }
    return out;
}
