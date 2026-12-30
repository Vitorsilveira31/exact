// vector/src/lower/motion.rs
#include "vector.h"

static bool paint_property(struct transition_property p) {
    return p.kind == TRANSITION_PROPERTY_PROPERTY &&
           (p.property == PROPERTY_PROPERTY_FILL || p.property == PROPERTY_PROPERTY_STROKE);
}

static bool part_value(struct transition_property p) {
    return p.kind == TRANSITION_PROPERTY_PROPERTY && property_property_is_svg(p.property) && !paint_property(p);
}

static struct slice css_name(struct transition_property p) {
    switch (p.kind) {
    case TRANSITION_PROPERTY_ALL:
        return TEXT("all");
    case TRANSITION_PROPERTY_PROPERTY:
        return property_property_css_name(p.property);
    case TRANSITION_PROPERTY_BORDER_COLOR:
        return TEXT("border-color");
    case TRANSITION_PROPERTY_FILTER:
        return TEXT("filter");
    case TRANSITION_PROPERTY_TRANSFORM:
        return TEXT("transform");
    }
    UNREACHABLE("transition property");
}

// A computed list on the root can belong to its box. Check every literal it can choose.
static bool may_name(const struct plan *plan, struct plan_code code) {
    EACH (step, bytecode_instructions_of(plan_code_at(plan, code))) {
        if (!step->ok)
            continue;
        struct generated_operand_list operands = opcode_operands(step->value.op);
        for (uint32_t i = 0; i < operands.count && i < 3; i++) {
            if (operands.at[i].kind != GENERATED_OPERAND_STR)
                continue;
            struct slice word = plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[i]});
            struct transitions list;
            struct parse_error error = {};
            if (transitions_parse(word, &list, &error)) {
                EACH (t, list.value)
                    if (part_value(t->property) || paint_property(t->property))
                        return true;
            }
        }
    }
    return false;
}

struct native_timing_option vector_timing(const struct transitions *list, enum property_property property) {
    const struct transition *t = transitions_matching(list, property);
    return t && transition_starts(t) ? transition_native(t) : (struct native_timing_option){};
}

void vector_refuse_transition(struct vector_lowering *l, uint32_t site, struct slice what, struct slice fix) {
    vector_refuse_binding(l, site, BINDING_KIND_STYLE, IDS_STYLE_ID_TRANSITION, what, fix);
}

static bool allowed(struct transition_property p, bool root, bool plays, bool uikit) {
    if (root)
        return !plays || !part_value(p);
    if (!plays || p.kind != TRANSITION_PROPERTY_PROPERTY)
        return false;
    if (!uikit)
        return p.property == PROPERTY_PROPERTY_STROKE_DASHOFFSET;
    return property_property_is_svg(p.property) || p.property == PROPERTY_PROPERTY_HEIGHT;
}

struct transitions vector_transitions(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                                      bool definition) {
    struct plan_code_option code = motion_declared(l->plan, site);
    if (!code.some)
        return TRANSITIONS_NONE;
    bool root = ty == IDS_NODE_TYPE_SVG;
    bool uikit = l->apple;
    bool plays = (uikit || !root) && !definition;
    struct slice tag = root ? TEXT("svg") : vector_tag(ty);
    struct slice remove = uikit ? TEXT("Remove it. The shapes of a definition do not move")
                                : TEXT("Remove it, or target iOS");
    struct lower_value value = lower_value(l->plan, code.value);
    struct transitions list;
    struct parse_error error = {};
    if (value.kind != LOWER_VALUE_STR || !transitions_parse(value.str, &list, &error)) {
        if (!root || (uikit && may_name(l->plan, code.value)))
            vector_refuse_transition(l, site, format("a computed transition on <{}>", tag),
                                     plays ? TEXT("Write one literal list") : remove);
        return TRANSITIONS_NONE;
    }

    struct slice_list names = {}, easings = {};
    EACH (t, list.value) {
        if (!allowed(t->property, root, plays, uikit)) {
            PUSH(&names, css_name(t->property));
        } else if (plays && (!root || paint_property(t->property))) {
            struct native_timing_option timing = transition_native(t);
            if (!timing.some || (!uikit && timing.value.curve == 5))
                PUSH(&easings, css_name(t->property));
        }
    }
    if (!names.count && !easings.count)
        return plays ? list : TRANSITIONS_NONE;

    struct slice what = TEXT("a transition"), fix = remove;
    if (!names.count) {
        what = TEXT("the easing in the transition");
        names = easings;
        fix = uikit ? TEXT("Use a keyword such as ease-out, cubic-bezier() or -exact-spring()")
                    : TEXT("Use a keyword such as ease-out, or cubic-bezier()");
    } else if (plays && root) {
        fix = TEXT("Write it on the shape that changes");
    } else if (plays && uikit) {
        fix = TEXT("Name each property that changes. Bind `fill` or `stroke` itself, not `color`");
    }
    vector_refuse_transition(l, site, format("{} of {} on <{}>", what, slice_join(names, TEXT(", ")), tag), fix);
    return TRANSITIONS_NONE;
}

// A paint inherits its timing only up to the element that sets the paint.
struct vector_paint_motion vector_paint_motion(const struct vector_bindings *b, const struct transitions *list,
                                               struct vector_paint_motion inherited) {
    const enum ids_style_id styles[] = {IDS_STYLE_ID_FILL, IDS_STYLE_ID_STROKE};
    const enum property_property props[] = {PROPERTY_PROPERTY_FILL, PROPERTY_PROPERTY_STROKE};
    struct vector_paint_motion motion = {};
    for (uint32_t i = 0; i < 2; i++) {
        motion.at[i] = vector_timing(list, props[i]);
        if (motion.at[i].some)
            continue;
        bool sets = false;
        EACH (style, b->styles)
            sets |= style->id == styles[i];
        if (!sets)
            motion.at[i] = inherited.at[i];
    }
    return motion;
}

struct outline_timing {
    bool seen, different, width;
    struct native_timing_option first;
};

static void bind_geometry(struct outline_timing *outline, const struct transitions *list,
                          struct property_property_option property) {
    struct native_timing_option timing = {};
    if (property.some)
        timing = vector_timing(list, property.value);
    else
        outline->width = true;
    if (outline->seen) {
        outline->different |= !native_timing_option_equal(outline->first, timing);
    } else {
        outline->first = timing;
        outline->seen = true;
    }
}

// UIKit moves the outline as one path, including any bound values that have no transition.
struct native_timing_option vector_outline_motion(struct vector_lowering *l, uint32_t site, enum ids_node_type ty,
                                                 const struct vector_bindings *b, bool radius,
                                                 const struct transitions *list) {
    struct outline_timing outline = {};
    if (radius)
        bind_geometry(&outline, list, (struct property_property_option){true, PROPERTY_PROPERTY_R});
    EACH (p, b->props) {
        if (p->value.kind != LOWER_VALUE_BOUND)
            continue;
        struct ids_prop_id_option id = ids_prop_id_from_wire(p->id);
        if (id.some && lower_path_attribute(ty, id.value))
            bind_geometry(&outline, list, (struct property_property_option){id.value == IDS_PROP_ID_D, PROPERTY_PROPERTY_D});
    }
    EACH (s, b->styles) {
        if (s->value.kind != LOWER_VALUE_BOUND)
            continue;
        struct ids_style_id_option id = ids_style_id_from_bit(s->id);
        if (id.some && lower_live_length(ty, id.value)) {
            struct slice name = vector_attribute_name(vector_style_debug(id.value));
            bind_geometry(&outline, list, property_property_from_author_name(name));
        }
    }
    if (outline.different) {
        struct slice tag = vector_tag(ty);
        if (outline.width) {
            vector_refuse_transition(l, site, format("a bound width on <{}> beside geometry that moves", tag),
                                     TEXT("A transition cannot move `width`. Write it as a literal, or remove the transition"));
        } else {
            vector_refuse_transition(l, site, format("bound geometry on <{}> that moves at different times", tag),
                                     TEXT("Give each bound geometry property of the shape the same duration, easing and delay"));
        }
    }
    return outline.first;
}

void vector_moves(struct vector_lowering *l, uint16_t node, enum record_moving what,
                  struct native_timing_option timing) {
    if (timing.some)
        PUSH(&l->scratch.motions, {node, what, timing.value});
}

void vector_moves_paint(struct vector_lowering *l, uint16_t node, const struct record_shape *shape,
                        struct vector_paint_motion motion) {
    struct record_row_list rows = l->scratch.record.rows;
    if (shape->fill.kind == RECORD_PAINT_ROW && rows.at[shape->fill.row].what.kind == RECORD_DYNAMIC_FILL)
        vector_moves(l, node, RECORD_MOVING_FILL, motion.at[0]);
    if (shape->stroke.kind == RECORD_PAINT_ROW && rows.at[shape->stroke.row].what.kind == RECORD_DYNAMIC_STROKE)
        vector_moves(l, node, RECORD_MOVING_STROKE, motion.at[1]);
}
