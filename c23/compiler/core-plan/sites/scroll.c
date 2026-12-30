// engine/core-plan/src/sites/scroll.rs
#include "../core-plan.h"

static bool scroll_scrolls_right(const struct plan *p, uint32_t id, struct bool_option *all_ltr);
static struct f64_option scroll_frame_height(const struct plan *p, const struct nodes_row *n, bool port);
static bool scroll_horizontal_port(const struct plan *p, uint32_t id, struct bool_option *all_ltr);

LIST(port_heights, struct f64_option);

// An `f64` as Rust's `as i32` gives it: truncated, saturated at both ends, NaN as 0.
static int32_t scroll_i32_of(double n) {
    if (n != n)
        return 0;
    if (n <= -2147483648.0)
        return INT32_MIN;
    if (n >= 2147483647.0)
        return INT32_MAX;
    return (int32_t)n;
}

// The number of a binding's literal value, if it is a number.
static struct f64_option scroll_number(const struct plan *p, struct bindings_row b) {
    struct plan_value_option value = computed_literal_value(p, b);
    if (!value.some)
        return (struct f64_option){};
    return plan_value_as_number(&value.value);
}

// Any theme token by this name redefines the keyword, so the layout cannot assume its meaning.
static bool scroll_unthemed(const struct plan *p, struct slice word) {
    return !theme_any_token(p, word).some;
}

static bool scroll_ltr(const struct plan *p, struct bindings_row b) {
    struct slice_option text = bindings_row_direct_text(b, p);
    return text.some && slice_is(text.value, "ltr") && scroll_unthemed(p, TEXT("ltr"));
}

// scroll.rs:6-10
bool scroll_needs_clips(const struct plan *p, const struct nodes_row *n) {
    struct generated_node_type_option kind = generated_node_type_from_wire(n->node_type);
    if (kind.some && generated_node_type_scrolls_by_default(kind.value))
        return true;
    struct bindings_row_list rows = sites_node_bindings(p, n);
    EACH (b, rows)
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_X)
            || bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_Y))
            return true;
    return false;
}

// scroll.rs:32-38
// Only a computed X axis can defer admission until a node uses it.
bool scroll_bound_overflow(const struct plan *p, struct bindings_row b) {
    if (!bindings_row_is_style(b, GENERATED_STYLE_ID_OVERFLOW_X))
        return false;
    struct code_scan scan = {};
    struct code_value value = {};
    struct expression_error error = {};
    bool literal = code_scan_literal(&scan, plan_code_at(p, b.expr), &value, &error);
    return !literal && error.kind == EXPRESSION_ERROR_OPCODE;
}

// scroll.rs:41-43
// The clipped axes through the product's clip link; a node that needs none clips nothing.
struct bool_x2 scroll_axes(struct clip_unit_option clips, const struct plan *p, const struct nodes_row *n) {
    if (!clips.some)
        return (struct bool_x2){};
    return clips.value.axes(p, n);
}

// scroll.rs:46-65
// Horizontal input can only move right from the start of the scrollport.
static bool scroll_scrolls_right(const struct plan *p, uint32_t id, struct bool_option *all_ltr) {
    for (;;) {
        struct nodes_row node = plan_node(p, id);
        struct bindings_row_list rows = sites_node_bindings(p, &node);
        uint32_t directions = 0;
        struct bindings_row first = {};
        EACH (b, rows) {
            if (!bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION))
                continue;
            if (!directions)
                first = *b;
            if (++directions == 2)
                break;
        }
        if (directions)
            return directions == 1 && scroll_ltr(p, first);
        struct u32_option parent = sites_enclosing(p, id);
        if (!parent.some) {
            // A component may inherit from several different use sites.
            if (!node.arm.some || !p->component_defs.count)
                return true;
            if (!all_ltr->some) {
                bool all = true;
                EACH (b, p->bindings)
                    if (bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION) && !scroll_ltr(p, *b)) {
                        all = false;
                        break;
                    }
                *all_ltr = (struct bool_option){true, all};
            }
            return all_ltr->value;
        }
        id = parent.value;
    }
}

// scroll.rs:69-128
// A native host can report vertical movement if any leaf extends below the row.
// An id can make the row a search result whose controller replaces its height.
static struct f64_option scroll_frame_height(const struct plan *p, const struct nodes_row *n, bool port) {
    struct generated_node_type_option kind = generated_node_type_from_wire(n->node_type);
    if (!kind.some)
        return (struct f64_option){};
    enum generated_node_type node = kind.value;
    if (!port && node != GENERATED_NODE_TYPE_VIEW && node != GENERATED_NODE_TYPE_TEXT)
        return (struct f64_option){};
    struct f64_option height = {};
    bool fixed = !n->parent.some && !n->arm.some;
    struct bindings_row_list rows = sites_node_bindings(p, n);
    EACH (b, rows) {
        if (b->kind == BINDING_KIND_PROP) {
            struct generated_prop_id_option prop = generated_prop_id_from_wire(b->id);
            if (!prop.some)
                return (struct f64_option){};
            enum generated_prop_id id = prop.value;
            bool allowed = id == GENERATED_PROP_ID_TEST_ID || id == GENERATED_PROP_ID_ACCESSIBILITY_LABEL;
            // An implicit role still reaches the host. An alert dialog owns its content.
            if (id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE && !b->written) {
                struct slice_option role = bindings_row_direct_text(*b, p);
                if (!role.some)
                    return (struct f64_option){};
                allowed = (node == GENERATED_NODE_TYPE_LIST && slice_is(role.value, "list"))
                          || (node == GENERATED_NODE_TYPE_TEXT && slice_is(role.value, "paragraph"))
                          || (node == GENERATED_NODE_TYPE_VIEW && slice_is(role.value, "blockquote"));
            } else if (id == GENERATED_PROP_ID_TEXT && node == GENERATED_NODE_TYPE_TEXT) {
                allowed = true;
            } else if (id == GENERATED_PROP_ID_VIRTUALIZED && port) {
                allowed = true;
            }
            if (!allowed)
                return (struct f64_option){};
            continue;
        }
        struct generated_style_id_option style_id = generated_style_id_from_bit(b->id);
        if (!style_id.some)
            return (struct f64_option){};
        enum generated_style_id style = style_id.value;
        if (style == GENERATED_STYLE_ID_HEIGHT && !height.some) {
            struct f64_option number = scroll_number(p, *b);
            if (!number.some)
                return (struct f64_option){};
            double h = number.value;
            if (h <= 0. || h * 64. != (double)scroll_i32_of(h * 64.) || h != (double)(float)h)
                return (struct f64_option){};
            // AppKit snaps both port edges to device pixels but compares the unsnapped content.
            if (port && h != (double)scroll_i32_of(h))
                return (struct f64_option){};
            height = (struct f64_option){true, h};
        } else if (style == GENERATED_STYLE_ID_FLEX_SHRINK && port) {
            struct f64_option number = scroll_number(p, *b);
            if (!number.some || number.value != 0.)
                return (struct f64_option){};
            fixed = true;
        } else if (style == GENERATED_STYLE_ID_WIDTH || style == GENERATED_STYLE_ID_MIN_WIDTH
                   || style == GENERATED_STYLE_ID_MAX_WIDTH || style == GENERATED_STYLE_ID_FLEX_SHRINK
                   || style == GENERATED_STYLE_ID_BACKGROUND_COLOR || style == GENERATED_STYLE_ID_TEXT_COLOR
                   || style == GENERATED_STYLE_ID_OPACITY) {
        } else if (port
                   && (style == GENERATED_STYLE_ID_APPEARANCE || style == GENERATED_STYLE_ID_DIRECTION
                       || style == GENERATED_STYLE_ID_DISPLAY || style == GENERATED_STYLE_ID_FLEX_DIRECTION
                       || style == GENERATED_STYLE_ID_JUSTIFY_CONTENT
                       || style == GENERATED_STYLE_ID_COLUMN_GAP || style == GENERATED_STYLE_ID_OVERFLOW_X
                       || style == GENERATED_STYLE_ID_OVERFLOW_Y)) {
        } else if (style == GENERATED_STYLE_ID_POSITION_TYPE && port && !b->written) {
            struct slice_option position = bindings_row_direct_text(*b, p);
            if (!position.some || !slice_is(position.value, "relative")
                || !scroll_unthemed(p, TEXT("relative")))
                return (struct f64_option){};
        } else {
            return (struct f64_option){};
        }
    }
    if (port && !fixed)
        return (struct f64_option){};
    return height;
}

// scroll.rs:130-166
struct bool_list scroll_horizontal_ports(const struct plan *p, struct size_list children) {
    struct bool_option all_ltr = {};
    struct port_heights heights = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        struct f64_option height = {};
        bool bound = false;
        struct bindings_row_list rows = sites_node_bindings(p, n);
        EACH (b, rows)
            if (scroll_bound_overflow(p, *b)) {
                bound = true;
                break;
            }
        if (bound && scroll_horizontal_port(p, i, &all_ltr))
            height = scroll_frame_height(p, n, true);
        PUSH(&heights, height);
    }
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        if (!n->parent.some)
            continue;
        struct f64_option *port = &heights.at[n->parent.value];
        if (port->some) {
            struct f64_option frame = scroll_frame_height(p, n, false);
            // A child of the row, or one that is taller than the row, ends the port.
            if (children.at[i] != 0 || !frame.some || frame.value > port->value)
                *port = (struct f64_option){};
        }
    }
    // A region or component can add children to either the row or one of its items.
    struct u32_list mounts = sites_mount_parents(p);
    EACH (parent, mounts) {
        heights.at[*parent] = (struct f64_option){};
        struct u32_option row = plan_node(p, *parent).parent;
        if (row.some)
            heights.at[row.value] = (struct f64_option){};
    }
    struct bool_list out = {};
    EACH (h, heights)
        PUSH(&out, h->some);
    return out;
}

static bool scroll_reverses_add(void *context, struct plan_value v) {
    bool *reversed = context;
    struct slice_option word = plan_value_as_str(&v);
    if (word.some) {
        struct value_flex_direction_option direction = value_flex_direction_from_word(word.value);
        *reversed |= direction.some && value_flex_direction_reversed(direction.value);
    }
    return true;
}

// scroll.rs:170-183
// Hosts apply nonnegative offsets from the physical origin. Open values
// are checked when the driver converts the resolved style.
bool scroll_reverses_scroll(const struct plan *p, struct bindings_row binding) {
    // An omitted declaration in a conditional class clears the property.
    // Keep visiting the other arms after that non-string value.
    bool reversed = false;
    code_binding_closed_values(p, binding, scroll_reverses_add, &reversed);
    return reversed;
}

// The only row of `key` in a node, when the node has exactly one.
static struct bindings_row_option scroll_unique_style(const struct plan *p, const struct nodes_row *n,
                                                      enum generated_style_id key) {
    struct bindings_row_list rows = sites_node_bindings(p, n);
    struct bindings_row_option found = {};
    uint32_t count = 0;
    EACH (b, rows) {
        if (!bindings_row_is_style(*b, key))
            continue;
        if (!count)
            found = (struct bindings_row_option){true, *b};
        count++;
    }
    return count == 1 ? found : (struct bindings_row_option){};
}

// Whether the only row of `key` is the keyword `word`, which no theme token redefines. An implied
// Y axis does not count: scroll layout replaces it with auto.
static bool scroll_flex_word(const struct plan *p, const struct nodes_row *n, enum generated_style_id key,
                             struct slice word) {
    struct bindings_row_option row = scroll_unique_style(p, n, key);
    if (!row.some || (key == GENERATED_STYLE_ID_OVERFLOW_Y && !row.value.written))
        return false;
    struct slice_option text = bindings_row_direct_text(row.value, p);
    return text.some && slice_equal(text.value, word) && scroll_unthemed(p, word);
}

struct scroll_scope {
    const struct plan *plan;
    bool scoped;
};

// A binding reads only slots that its own arm owns, and no derive: a late slot or the route hold
// slot has no guaranteed value when the port mounts.
static void scroll_scope_step(void *context, struct bytecode_instruction step) {
    struct scroll_scope *scope = context;
    if (step.op == OPCODE_LOAD_SLOT) {
        uint32_t id = (uint32_t)step.args.at[0];
        const struct slots_row *slot = plan_slot(scope->plan, id);
        struct u32_option hold = plan_route_hold_slot(scope->plan);
        bool held = hold.some && hold.value == id;
        scope->scoped = scope->scoped && !slot->owner.some && !slot->late && !held;
    } else if (step.op == OPCODE_LOAD_DERIVE) {
        scope->scoped = false;
    }
}

// scroll.rs:187-252
// Scroll input takes the horizontal extent of a flex row. A literal hidden Y
// keeps the published clip on both axes for either scrolling X keyword.
static bool scroll_horizontal_port(const struct plan *p, uint32_t id, struct bool_option *all_ltr) {
    struct nodes_row n = plan_node(p, id);
    struct generated_node_type_option kind = generated_node_type_from_wire(n.node_type);
    if (!kind.some)
        return false;
    bool list = kind.value == GENERATED_NODE_TYPE_LIST;
    if (!list && kind.value != GENERATED_NODE_TYPE_SCROLL_VIEW)
        return false;
    struct bindings_row_list rows = sites_node_bindings(p, &n);
    EACH (b, rows) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_JUSTIFY_CONTENT)) {
            struct slice_option word = bindings_row_direct_text(*b, p);
            if (!word.some || !slice_in(word.value, "flex-start", "start", "normal")
                || !scroll_unthemed(p, word.value))
                return false;
        }
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_VIRTUALIZED)) {
            struct plan_value_option value = computed_literal_value(p, *b);
            bool literal_false = value.some && value.value.kind == PLAN_VALUE_BOOL && !value.value.bool_;
            if (!list || !literal_false)
                return false;
        }
    }
    struct bindings_row_option overflow = scroll_unique_style(p, &n, GENERATED_STYLE_ID_OVERFLOW_X);
    if (!overflow.some)
        return false;
    struct u32_option_u32_slice_pair_x2_pair_option choice = code_string_choice(p, overflow.value);
    if (!choice.some)
        return false;
    struct scroll_scope scope = {p, true};
    struct code_scan scan = {};
    code_scan_walk(&scan, plan_code_at(p, overflow.value.expr), scroll_scope_step, &scope);
    if (!scope.scoped || !scroll_scrolls_right(p, id, all_ltr))
        return false;
    for (size_t i = 0; i < 2; i++) {
        struct slice word = choice.value.second.at[i].second;
        if (!slice_in(word, "auto", "scroll") || !scroll_unthemed(p, word))
            return false;
    }
    return scroll_flex_word(p, &n, GENERATED_STYLE_ID_DISPLAY, TEXT("flex"))
           && scroll_flex_word(p, &n, GENERATED_STYLE_ID_FLEX_DIRECTION, TEXT("row"))
           && scroll_flex_word(p, &n, GENERATED_STYLE_ID_OVERFLOW_Y, TEXT("hidden"));
}

// scroll.rs:255-274
// Resolve the two authored axes with the kernel rule and the scroll node's default.
struct bool_x2 scroll_clip_axes(const struct plan *p, const struct nodes_row *n) {
    enum generated_overflow axes[2] = {GENERATED_OVERFLOW_VISIBLE, GENERATED_OVERFLOW_VISIBLE};
    struct generated_node_type_option kind = generated_node_type_from_wire(n->node_type);
    if (kind.some && generated_node_type_scrolls_by_default(kind.value))
        axes[1] = GENERATED_OVERFLOW_AUTO;
    struct bindings_row_list rows = sites_node_bindings(p, n);
    EACH (b, rows) {
        bool y = bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_Y);
        if (y || bindings_row_is_style(*b, GENERATED_STYLE_ID_OVERFLOW_X)) {
            struct slice_option word = bindings_row_direct_text(*b, p);
            if (word.some) {
                struct generated_overflow_option overflow = generated_overflow_from_name(word.value);
                if (overflow.some)
                    axes[y] = overflow.value;
            }
        }
    }
    enum generated_overflow x = axes[0], y = axes[1];
    return (struct bool_x2){{generated_overflow_computed(x, y) != GENERATED_OVERFLOW_VISIBLE,
                             generated_overflow_computed(y, x) != GENERATED_OVERFLOW_VISIBLE}};
}
