// contract/cli/src/admission_sites.rs
#include "driver.h"

static bool admission_sites_sets_style(const struct plan *plan, struct generated_style_id_list rows);
static struct compile_error_list admission_sites_style_refusals(const struct plan *plan,
                                                                const struct source_map *map,
                                                                struct generated_style_id_list rows,
                                                                struct slice message, struct slice note);

// The spans that set each declaration span, in span order.
MAP(admission_sites_uses, struct syntax_span, struct syntax_span_set, syntax_span_order);
// The declaration choices by their key: the node in the high word, the style row in the low.
MAP(admission_sites_choices, uint64_t, struct syntax_span_list, u64_order);

struct admission_sites_move {
    enum generated_style_id row;
    struct slice name;
};
// The rows that place a status button: each side, and each logical inset.
static const struct admission_sites_move ADMISSION_SITES_MOVES[] = {
    {GENERATED_STYLE_ID_POSITION_TYPE, TEXT("position")},
    {GENERATED_STYLE_ID_TOP, TEXT("top")},
    {GENERATED_STYLE_ID_RIGHT, TEXT("right")},
    {GENERATED_STYLE_ID_BOTTOM, TEXT("bottom")},
    {GENERATED_STYLE_ID_LEFT, TEXT("left")},
    {GENERATED_STYLE_ID_INSET_BLOCK_START, TEXT("inset-block-start")},
    {GENERATED_STYLE_ID_INSET_BLOCK_END, TEXT("inset-block-end")},
    {GENERATED_STYLE_ID_INSET_INLINE_START, TEXT("inset-inline-start")},
    {GENERATED_STYLE_ID_INSET_INLINE_END, TEXT("inset-inline-end")},
};

struct admission_sites_place {
    struct syntax_span_option span;
    struct slice name;
};
LIST(admission_sites_places, struct admission_sites_place);

static struct compile_error admission_sites_refusal(struct slice id, struct slice message,
                                                    struct syntax_span span) {
    return compile_error_from_lower_error((struct lower_error){id, message, span});
}

static struct syntax_span admission_sites_or_default(struct syntax_span_option span) {
    return span.some ? span.value : (struct syntax_span){};
}

// The authored span of the row a node sets, when the map knows it.
static struct syntax_span_option admission_sites_style_source(const struct source_map *map, uint32_t node,
                                                              uint16_t row) {
    if (!map)
        return (struct syntax_span_option){};
    struct slice_syntax_span_pair_option source =
        source_map_binding_source(map, node, BINDING_KIND_STYLE, row);
    if (!source.some)
        return (struct syntax_span_option){};
    return (struct syntax_span_option){true, source.value.second};
}

// The plan node's site, or null without a map or beyond the nodes it knows.
static const struct node_site *admission_sites_node(const struct source_map *map, uint32_t node) {
    if (!map || node >= map->sites->nodes.count)
        return nullptr;
    return &map->sites->nodes.at[node];
}

// The name of a style row as CSS writes it: `break_before` is `break-before`.
static struct slice admission_sites_css_name(enum generated_style_id row) {
    return slice_replace(generated_style_id_name(row), TEXT("_"), TEXT("-"));
}

static bool admission_sites_kept(struct slice target, bool some, struct slice name) {
    return slice_is(target, "web") || (some && slice_in(name, "background-color", "opacity", "scale"));
}

static bool admission_sites_vertical_text(const struct plan *plan, struct slice target) {
    struct core_plan_links_admission_host_pair links = scrolling_target_links(target, plan);
    return links.first.native && links.first.native->vertical_text;
}

static bool admission_sites_node_sets(const struct plan *plan, const struct nodes_row *node,
                                      enum generated_style_id row) {
    EACH (b, sites_node_bindings(plan, node))
        if (bindings_row_is_style(*b, row))
            return true;
    return false;
}

static bool admission_sites_uses_menu_status(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node))
        if (native_tables_binding_uses_menu_placement(plan, *b, TEXT("status")))
            return true;
    return false;
}

static bool admission_sites_asks_middle(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node))
        if (sites_cuts_middle(plan, *b))
            return true;
    return false;
}

static bool admission_sites_leaf(void *context, uint32_t id) {
    return mounts_leaf_test(context, id);
}

static void admission_sites_cached_word(void *context, struct slice word) {
    bool *found = context;
    *found |= slice_equal_ignore_case(word, TEXT("only-if-cached"));
}

// Whether a `loading` binding of the node may be `only-if-cached`: a value whose text is not closed may be.
static bool admission_sites_may_cache_only(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_LOADING))
            continue;
        bool found = false;
        bool closed = code_closed_string_words(plan, *b, admission_sites_cached_word, &found);
        if (!closed || found)
            return true;
    }
    return false;
}

// admission_sites.rs:218-233
struct size_list admission_sites_cache_only_images(const struct plan *plan) {
    struct size_list out = {};
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        if (node->node_type == GENERATED_NODE_TYPE_IMAGE && admission_sites_may_cache_only(plan, node))
            PUSH(&out, index);
    }
    return out;
}

// admission_sites.rs:236-269
struct compile_error_list admission_sites_middle_ellipsis_refusals(const struct plan *plan,
                                                                   struct slice target,
                                                                   const struct source_map *map) {
    bool draws = slice_in(target, "ios", "macos", "android", "linux");
    struct compile_error_list errors = {};
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        bool asks = admission_sites_asks_middle(plan, node);
        if (!asks || (draws && sites_plain_line(plan, index, admission_sites_leaf, (void *)plan)))
            continue;
        struct slice message = draws ? TEXT("`text-overflow=\"-exact-middle\"` shortens one line of plain "
                                            "text. Put it on a `text` that has a "
                                            "literal `white-space=\"nowrap\"` and no elements inside it. "
                                            "Write `text-overflow=\"ellipsis\"` for "
                                            "any other text and for the title of a `button`.")
                                     : terminal_no_middle_ellipsis(target);
        struct syntax_span span = admission_sites_or_default(
            admission_sites_style_source(map, index, GENERATED_STYLE_ID_TEXT_OVERFLOW));
        PUSH(&errors, admission_sites_refusal(TEXT("lower-attr-value"), message, span));
    }
    return errors;
}

// admission_sites.rs:274-294
struct compile_error_list admission_sites_value_refusals(const struct plan *plan, struct slice target,
                                                         const struct source_map *map) {
    bool corners = slice_in(target, "web", "terminal");
    bool lines = !slice_in(target, "ios", "macos", "terminal");
    struct compile_error_list errors = {};
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        struct bindings_row value = {};
        struct slice message = {};
        bool found = false;
        EACH (b, sites_node_bindings(plan, node)) {
            if (corners && sites_follows_box_around(plan, *b)) {
                value = *b;
                message = terminal_no_concentric_corner(target);
                found = true;
                break;
            }
            if (lines && sites_gaps_lines(plan, *b)) {
                value = *b;
                message = terminal_no_line_gap(target);
                found = true;
                break;
            }
        }
        if (!found)
            continue;
        struct syntax_span span =
            admission_sites_or_default(admission_sites_style_source(map, index, value.id));
        PUSH(&errors, admission_sites_refusal(TEXT("lower-attr-value"), message, span));
    }
    return errors;
}

// admission_sites.rs:297-343
struct compile_error_list admission_sites_status_place_refusals(const struct plan *plan, struct slice target,
                                                                const struct source_map *map) {
    struct compile_error_list errors = {};
    struct slice place;
    if (slice_is(target, "macos"))
        place = TEXT("the menu bar");
    else if (slice_in(target, "linux", "windows"))
        place = TEXT("the tray");
    else
        return errors;
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        if (!admission_sites_uses_menu_status(plan, node))
            continue;
        struct admission_sites_places places = {};
        for (size_t m = 0; m < sizeof ADMISSION_SITES_MOVES / sizeof *ADMISSION_SITES_MOVES; m++) {
            const struct admission_sites_move *move = &ADMISSION_SITES_MOVES[m];
            if (!admission_sites_node_sets(plan, node, move->row))
                continue;
            struct syntax_span_option span = admission_sites_style_source(map, index, move->row);
            struct admission_sites_place *last = LAST(places);
            // One `inset` sets all four sides.
            if (last && span.some && last->span.some && syntax_span_equal(last->span.value, span.value))
                last->name = TEXT("inset");
            else
                PUSH(&places, {span, move->name});
        }
        EACH (entry, places)
            PUSH(&errors,
                 admission_sites_refusal(
                     TEXT("lower-attr-value"),
                     format(
                         "`{}` shows a button with `-exact-menu=\"status\"` in {}, and it takes no room in a "
                         "window. Remove `{}`, or remove `-exact-menu` to place the button in the window.",
                         target, place, entry->name),
                     admission_sites_or_default(entry->span)));
    }
    return errors;
}

// admission_sites.rs:346-361
struct compile_error_list admission_sites_drag_refusals(const struct plan *plan, struct slice target,
                                                        const struct source_map *map) {
    struct compile_error_list errors = {};
    if (!slice_is(target, "android"))
        return errors;
    struct drags_refusal_list refusals = drags_refusals(plan);
    EACH (r, refusals) {
        const struct node_site *site = admission_sites_node(map, r->node);
        struct syntax_span span = site ? site->span : (struct syntax_span){};
        PUSH(&errors,
             admission_sites_refusal(TEXT("lower-attr-value"), format("{}. {}", r->message, r->hint), span));
    }
    return errors;
}

// admission_sites.rs:363-375
struct compile_error admission_sites_alert_checkbox_refusal(struct slice target, struct syntax_span span) {
    struct slice remedy =
        slice_is(target, "ios")
            ? TEXT("Use a plain `dialog` without `role=\"alertdialog\"` and add `switch` to the checkbox.")
            : TEXT("Keep the checkbox in a plain `dialog` by removing `role=\"alertdialog\"`.");
    return admission_sites_refusal(
        TEXT("lower-alertdialog"),
        format("`{}` cannot show a checkbox in a native alert. {}", target, remedy), span);
}

// admission_sites.rs:377-390
struct compile_error_list admission_sites_writing_mode_refusals(const struct plan *plan, struct slice target,
                                                                const struct source_map *map) {
    struct generated_style_id_list rows =
        LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_WRITING_MODE);
    if (slice_is(target, "web") || !admission_sites_sets_style(plan, rows)
        || admission_sites_vertical_text(plan, target))
        return (struct compile_error_list){};
    struct slice message = format(
        "`{}` does not support `writing-mode`. Remove `writing-mode` for horizontal text or target web.",
        target);
    return admission_sites_style_refusals(plan, map, rows, message, TEXT("This `text` uses the style."));
}

// admission_sites.rs:393-415
struct compile_error_list admission_sites_column_refusals(const struct plan *plan, struct slice target,
                                                          const struct source_map *map) {
    if (slice_is(target, "web"))
        return (struct compile_error_list){};
    struct generated_style_id_list columns = LIST_OF(
        struct generated_style_id_list, GENERATED_STYLE_ID_COLUMN_COUNT, GENERATED_STYLE_ID_COLUMN_WIDTH,
        GENERATED_STYLE_ID_COLUMN_FILL, GENERATED_STYLE_ID_COLUMN_RULE_WIDTH,
        GENERATED_STYLE_ID_COLUMN_RULE_STYLE, GENERATED_STYLE_ID_COLUMN_RULE_COLOR);
    struct slice message = format("`{}` does not support multi-column layout. Use `display=\"grid\"` with "
                                  "`grid-template-columns` or a row of boxes, or target web.",
                                  target);
    struct slice note = TEXT("This view uses the style.");
    struct compile_error_list errors = admission_sites_style_refusals(plan, map, columns, message, note);
    enum generated_style_id rows[] = {
        GENERATED_STYLE_ID_BREAK_BEFORE, GENERATED_STYLE_ID_BREAK_AFTER, GENERATED_STYLE_ID_BREAK_INSIDE,
        GENERATED_STYLE_ID_ORPHANS,      GENERATED_STYLE_ID_WIDOWS,
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        struct slice name = admission_sites_css_name(rows[i]);
        struct slice row_message =
            format("`{}` does not support `{}`, because it has no multi-column layout. Remove "
                   "`{}` or target web.",
                   target, name, name);
        EXTEND(&errors, admission_sites_style_refusals(
                            plan, map, LIST_OF(struct generated_style_id_list, rows[i]), row_message, note));
    }
    return errors;
}

// Whether a child that `:active` names sets a row this target does not restyle.
static bool admission_sites_refused_child(const struct plan *plan, struct slice target, bool some,
                                          uint32_t id) {
    struct generated_style_id_option row = generated_style_id_from_bit(plan_binding(plan, id).id);
    return row.some && !admission_sites_kept(target, some, admission_sites_css_name(row.value));
}

// admission_sites.rs:419-450
struct compile_error_option admission_sites_pressed_child_refusal(const struct plan *plan,
                                                                  struct slice target,
                                                                  const struct source_map *map) {
    bool some = slice_in(target, "ios", "android", "macos");
    bool refused = false;
    for (uint32_t i = 0; i < plan->looks.count && !refused; i++) {
        const struct looks_row *look = &plan->looks.at[i];
        if (looks_row_held(look) != 3)
            continue;
        for (uint32_t k = 0; k < look->bindings.len && !refused; k++)
            refused = admission_sites_refused_child(plan, target, some, look->bindings.start + k);
    }
    if (!refused)
        return (struct compile_error_option){};
    struct slice message =
        some ? format("`{}` accepts only `background-color`, `opacity` and `scale` for a child "
                      "that `:active` names. Remove the other rows or target web.",
                      target)
             : format("`{}` does not yet restyle a child that `:active` names. The web, iOS and "
                      "Android do. Here, put the rows in the `:active` block of the element "
                      "itself, or choose the child's style from state.",
                      target);
    struct syntax_span span = {};
    if (map) {
        EACH (row, map->sites->pressed_children) {
            if (!admission_sites_kept(target, some, row->second)) {
                span = row->first;
                break;
            }
        }
    }
    return (struct compile_error_option){true,
                                         admission_sites_refusal(TEXT("lower-state-target"), message, span)};
}

static bool admission_sites_is_press_row(struct bindings_row b) {
    struct generated_style_id_option row = bindings_row_style_id(b);
    return row.some
           && (row.value == GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR
               || row.value == GENERATED_STYLE_ID_PRESS_OPACITY
               || row.value == GENERATED_STYLE_ID_PRESS_OPACITY_TO
               || row.value == GENERATED_STYLE_ID_PRESS_SCALE);
}

// Whether the node's own rows already set a press.
static bool admission_sites_node_presses(const struct plan *plan, uint32_t node) {
    struct nodes_row row = plan_node(plan, node);
    EACH (b, sites_node_bindings(plan, &row))
        if (admission_sites_is_press_row(*b))
            return true;
    return false;
}

// Whether a binding scales by a number below zero, or by a value that is no number.
static bool admission_sites_scales_below_zero(const struct plan *plan, struct bindings_row b) {
    struct plan_value_option literal = computed_literal_value(plan, b);
    struct f64_option number = literal.some ? plan_value_as_number(&literal.value) : (struct f64_option){};
    return bindings_row_is_style(b, GENERATED_STYLE_ID_SCALE) && (!number.some || number.value < 0.0);
}

static bool admission_sites_scales_child_of(const struct plan *plan, const struct looks_row *look) {
    for (uint32_t k = 0; k < look->bindings.len; k++)
        if (admission_sites_scales_below_zero(plan, plan_binding(plan, look->bindings.start + k)))
            return true;
    return false;
}

// admission_sites.rs:453-493
struct compile_error_option admission_sites_second_press_refusal(const struct plan *plan, struct slice target,
                                                                 const struct source_map *map) {
    if (!slice_in(target, "ios", "android"))
        return (struct compile_error_option){};
    struct slice message = {};
    uint32_t node = 0;
    bool found = false;
    for (uint32_t i = 0; i < plan->looks.count && !found; i++) {
        const struct looks_row *look = &plan->looks.at[i];
        if (looks_row_held(look) != 3)
            continue;
        uint32_t named = 0;
        for (uint32_t j = 0; j < plan->looks.count; j++) {
            const struct looks_row *other = &plan->looks.at[j];
            if (looks_row_held(other) == 3 && other->node == look->node)
                named++;
        }
        if (named > 1 || admission_sites_node_presses(plan, look->node)) {
            message = format(
                "`{}` shows one press on an element: remove this one's own `:active` rows, or name it in "
                "the `:active` block of one element only.",
                target);
        } else if (admission_sites_scales_child_of(plan, look)) {
            message = format("`{}` scales a child that `:active` names by one number from 0 up, such as "
                             "`scale=0.9`.",
                             target);
        } else {
            continue;
        }
        node = look->node;
        found = true;
    }
    if (!found)
        return (struct compile_error_option){};
    const struct node_site *site = admission_sites_node(map, node);
    struct syntax_span span = site ? site->span : (struct syntax_span){};
    return (struct compile_error_option){true,
                                         admission_sites_refusal(TEXT("lower-state-target"), message, span)};
}

// admission_sites.rs:495-500
static bool admission_sites_sets_style(const struct plan *plan, struct generated_style_id_list rows) {
    EACH (b, plan->bindings)
        for (uint32_t i = 0; i < rows.count; i++)
            if (bindings_row_is_style(*b, rows.at[i]))
                return true;
    return false;
}

// admission_sites.rs:504-562
// One refusal for each declaration that sets one of `rows`. `note` marks the views that take it
// from a class.
static struct compile_error_list admission_sites_style_refusals(const struct plan *plan,
                                                                const struct source_map *map,
                                                                struct generated_style_id_list rows,
                                                                struct slice message, struct slice note) {
    if (!admission_sites_sets_style(plan, rows))
        return (struct compile_error_list){};
    struct admission_sites_uses uses = {};
    if (map) {
        struct admission_sites_choices choices = {};
        EACH (selection, map->sites->selections)
            admission_sites_choices_put(&choices, selection->key, selection->candidates);
        for (uint32_t index = 0; index < map->sites->nodes.count; index++) {
            const struct node_site *site = &map->sites->nodes.at[index];
            for (uint32_t i = 0; i < rows.count; i++) {
                enum generated_style_id row = rows.at[i];
                const struct sites_origin *origin = source_map_style_origin(map, index, row);
                if (!origin)
                    continue;
                uint64_t key = ((uint64_t)index << 32) | (uint32_t)row;
                struct syntax_span_list *candidates = admission_sites_choices_get(choices, key);
                if (candidates) {
                    EACH (candidate, *candidates)
                        syntax_span_set_add(admission_sites_uses_entry(&uses, *candidate, nullptr),
                                            site->span);
                } else {
                    struct syntax_span span = site->span;
                    const struct sites_written *written = source_map_authored_style(map, origin);
                    if (written)
                        span = written->span;
                    struct syntax_span_set *related = admission_sites_uses_entry(&uses, span, nullptr);
                    if (origin->kind == SITES_ORIGIN_CLASS && !syntax_span_equal(span, site->span))
                        syntax_span_set_add(related, site->span);
                }
            }
        }
    }
    if (!uses.count)
        admission_sites_uses_entry(&uses, (struct syntax_span){}, nullptr);
    struct compile_error_list errors = {};
    EACH (use, uses) {
        struct compile_error error = admission_sites_refusal(TEXT("lower-attr-tag"), message, use->key);
        EACH (related, use->value) {
            struct related_location location = {.span = *related, .note = note};
            PUSH(&error.related, location);
        }
        PUSH(&errors, error);
    }
    return errors;
}
