// kernel/schema/src/bars.rs
#include "../core-engine/core-engine.h"

enum : uint32_t { TABLIST = 4 };
enum : uint32_t { NAV = 8192 };
enum : uint32_t { FACT_PLAIN_TEXT = 65536 };
enum : uint32_t { UNSHOWN = 133248 };

// Whether an option holds `text`.
static bool option_is(struct slice_option option, struct slice text) {
    return option.some && slice_equal(option.value, text);
}

static bool node_type_is(struct generated_node_type_option node_type, enum generated_node_type kind) {
    return node_type.some && node_type.value == kind;
}

// Adds `value` unless the option already holds one.
static void get_or_insert(struct u32_option *option, uint32_t value) {
    if (!option->some)
        *option = (struct u32_option){true, value};
}

// bars.rs:90-134
uint32_t fact_from_attrs(struct bar_attrs a) {
    bool heading = node_type_is(a.node_type, GENERATED_NODE_TYPE_TEXT) && option_is(a.role, TEXT("heading"));
    uint32_t level = 0;
    if (heading && a.heading_level.some && a.heading_level.value >= 1 && a.heading_level.value <= 6)
        level = (uint32_t)a.heading_level.value;
    bool back = a.back.some && a.id.some && slice_equal(a.id.value, a.back.value);
    bool button = node_type_is(a.node_type, GENERATED_NODE_TYPE_PRESSABLE)
                  || (node_type_is(a.node_type, GENERATED_NODE_TYPE_CONTROL)
                      && option_is(a.control_type, TEXT("button")));
    uint32_t facts = level << FACT_LEVEL;
    if (a.node_type.some && generated_node_type_is_metadata(a.node_type.value))
        facts |= FACT_METADATA;
    if (heading)
        facts |= FACT_HEADING;
    if (node_type_is(a.node_type, GENERATED_NODE_TYPE_TEXT) && !a.role.some && !a.has_href)
        facts |= FACT_PLAIN_TEXT;
    if (node_type_is(a.node_type, GENERATED_NODE_TYPE_TEXT_INPUT)
        && option_is(a.control_type, TEXT("search")))
        facts |= SEARCH;
    if (option_is(a.role, TEXT("tablist")))
        facts |= TABLIST;
    if (option_is(a.role, TEXT("status")))
        facts |= STATUS;
    if (option_is(a.semantic_tag, TEXT("nav")))
        facts |= NAV;
    if (a.has_href || option_is(a.role, TEXT("link")))
        facts |= FACT_LINK;
    if (a.has_popover || option_is(a.semantic_tag, TEXT("dialog")))
        facts |= FACT_LAYER;
    if (a.press)
        facts |= PRESS;
    if (a.opens)
        facts |= OPENS;
    if (back)
        facts |= FACT_BACK;
    if (option_is(a.semantic_tag, TEXT("header")))
        facts |= FACT_HEADER;
    if (a.display_none)
        facts |= FACT_HIDDEN;
    if (a.authored_appearance_none)
        facts |= FACT_AUTHORED;
    if (option_is(a.navigation_bar, TEXT("none")))
        facts |= NO_BAR;
    if (node_type_is(a.node_type, GENERATED_NODE_TYPE_VIEW))
        facts |= FACT_BOX;
    if (button && option_is(a.role, TEXT("button")) && a.disabled)
        facts |= FACT_DISABLED;
    return facts;
}

// bars.rs:208-220
enum bars_bar bars_bar_of(bool asked_none, bool header, bool pushed, bool back_button) {
    if (asked_none)
        return BARS_BAR_HIDDEN;
    if (header)
        return BARS_BAR_HEADER;
    if (pushed && back_button)
        return BARS_BAR_BACK;
    return BARS_BAR_HIDDEN;
}

// bars.rs:226-231
bool bars_holds_heading(const struct route_tree *tree, uint32_t node) {
    struct u32_list children = route_tree_children(tree, node);
    EACH (child, children) {
        uint32_t facts = route_tree_facts(tree, *child);
        if ((facts & UNSHOWN) == 0 && ((facts & FACT_HEADING) != 0 || bars_holds_heading(tree, *child)))
            return true;
    }
    return false;
}

// bars.rs:246-251
void bars_walk_u32_place(struct bars_walk_u32 *self, uint32_t item) {
    if (self->headings.count == 0)
        PUSH(&self->leading, item);
    else
        PUSH(&self->trailing, item);
}

// bars.rs:253-296
void bars_walk_u32_walk(struct bars_walk_u32 *self, const struct route_tree *tree, uint32_t node,
                        bool back_is_platforms) {
    struct u32_list children = route_tree_children(tree, node);
    EACH (child, children) {
        uint32_t facts = route_tree_facts(tree, *child);
        if (facts & UNSHOWN)
            continue;
        if (facts & FACT_HEADING) {
            PUSH(&self->headings, *child);
        } else if (facts & SEARCH) {
            if (self->search.some)
                get_or_insert(&self->unplaced, *child);
            get_or_insert(&self->search, *child);
        } else if (facts & TABLIST) {
            if (self->segments.some)
                get_or_insert(&self->unplaced, *child);
            get_or_insert(&self->segments, *child);
        } else if ((facts & (PRESS | OPENS)) != 0
                   || ((facts & (FACT_DISABLED | FACT_LINK)) != 0 && !bars_holds_heading(tree, *child))) {
            if (!self->tap.some && (facts & PRESS) != 0 && bars_holds_heading(tree, *child)) {
                self->tap = (struct u32_option){true, *child};
                bars_walk_u32_walk(self, tree, *child, back_is_platforms);
                continue;
            }
            PUSH(&self->items, *child);
            if (back_is_platforms && (facts & FACT_BACK) != 0)
                continue;
            bars_walk_u32_place(self, *child);
        } else if ((facts & STATUS) != 0 && !bars_holds_heading(tree, *child)) {
            bars_walk_u32_place(self, *child);
        } else {
            if (self->headings.count > 0 && (facts & FACT_PLAIN_TEXT) != 0)
                get_or_insert(&self->subtitle, *child);
            if ((facts & FACT_BOX) == 0)
                get_or_insert(&self->unplaced, *child);
            bars_walk_u32_walk(self, tree, *child, back_is_platforms);
        }
    }
}

// bars.rs:338-407
bool bars_project(const struct route_tree *tree, uint32_t route, bool back_is_platforms, bool live,
                  struct u32_option expected, struct header_shape_u32 *out,
                  struct u32_bars_missing_pair *error) {
    if (live && (route_tree_facts(tree, route) & NO_BAR) != 0) {
        *error = (struct u32_bars_missing_pair){route, BARS_MISSING_DISABLED};
        return false;
    }
    struct u32_list children = route_tree_children(tree, route);
    struct u32_option first = {};
    uint32_t facts = 0;
    EACH (child, children) {
        facts = route_tree_facts(tree, *child);
        if ((facts & FACT_METADATA) == 0) {
            first = (struct u32_option){true, *child};
            break;
        }
    }
    if (!first.some) {
        *error = (struct u32_bars_missing_pair){route, BARS_MISSING_PRECEDED};
        return false;
    }
    uint32_t header = first.value;
    if ((facts & FACT_HEADER) == 0 || (expected.some && expected.value != header)) {
        *error = (struct u32_bars_missing_pair){header, BARS_MISSING_PRECEDED};
        return false;
    }
    if (live && (facts & (FACT_HIDDEN | FACT_AUTHORED | FACT_LAYER)) != 0) {
        *error = (struct u32_bars_missing_pair){header, BARS_MISSING_SUPPRESSED};
        return false;
    }
    struct bars_walk_u32 walk = {};
    bars_walk_u32_walk(&walk, tree, header, back_is_platforms);

    struct u32_option heading = {};
    uint32_t level = 0;
    if (walk.headings.count == 1) {
        uint32_t heading_level = route_tree_facts(tree, walk.headings.at[0]) >> FACT_LEVEL;
        heading = (struct u32_option){true, walk.headings.at[0]};
        level = heading_level >= 1 && heading_level <= 6 ? heading_level : 2;
    } else if (walk.headings.count == 0 && !walk.unplaced.some
               && (walk.items.count > 0 || walk.leading.count > 0 || walk.search.some
                   || walk.segments.some)) {
        // Without a title the platform's Back stays leading, and the other items trail.
        struct u32_list back = {}, rest = {};
        EACH (item, walk.leading) {
            if (route_tree_facts(tree, *item) & FACT_BACK)
                PUSH(&back, *item);
            else
                PUSH(&rest, *item);
        }
        walk.leading = back;
        EXTEND(&rest, walk.trailing);
        walk.trailing = rest;
    } else if (walk.headings.count >= 2) {
        *error = (struct u32_bars_missing_pair){walk.headings.at[1], BARS_MISSING_EXTRA_HEADING};
        return false;
    } else {
        *error = (struct u32_bars_missing_pair){walk.unplaced.some ? walk.unplaced.value : header,
                                                BARS_MISSING_UNPLACED};
        return false;
    }
    *out = (struct header_shape_u32){
        .header = header,
        .heading = heading,
        .subtitle = walk.subtitle,
        .level = level,
        .leading = walk.leading,
        .trailing = walk.trailing,
        .items = walk.items,
        .search = walk.search,
        .segments = walk.segments,
        .tap = walk.tap,
    };
    return true;
}

// bars.rs:412-418
struct header_shape_u32_option bars_header_bar(const struct route_tree *tree, uint32_t route,
                                               bool back_is_platforms) {
    struct header_shape_u32 shape = {};
    struct u32_bars_missing_pair error = {};
    if (!bars_project(tree, route, back_is_platforms, true, (struct u32_option){}, &shape, &error))
        return (struct header_shape_u32_option){};
    return (struct header_shape_u32_option){true, shape};
}
