// engine/core-plan/src/presentation.rs
#include "core-plan.h"

enum : uint32_t { DEGREES = 2 };
// The one value of the Rust `SELECT` in this program: bound styles and degree rotations are both
// admitted.
enum : uint32_t { ANGLES_SELECT = 32787 };

static struct presentation_presentation_option presentation_layout_policy(const struct plan *plan,
                                                                          struct bindings_row binding);
static bool presentation_generated_delete(const struct plan *plan, struct bindings_row b);
static bool presentation_list_symbol(const struct plan *plan, const struct nodes_row *node);

// The policies of the nodes, by node index, in key order.
MAP(presentation_rows, uint32_t, struct presentation_presentation, u32_order);

struct presentation_angles_state {
    const struct plan *plan;
    struct u32_option ty;
    bool planar;
    bool moves;
    bool valid;
};

static bool presentation_hears(const struct plan *plan, const struct nodes_row *node, enum event_kind event) {
    struct u32_list ids = handlers_range_iter(node->handlers);
    EACH (id, ids)
        if (plan_handler(plan, *id)->event == event)
            return true;
    return false;
}

static bool presentation_literal_is(const struct plan *plan, struct bindings_row b, bool value) {
    struct plan_value_option literal = computed_literal_value(plan, b);
    return literal.some && literal.value.kind == PLAN_VALUE_BOOL && literal.value.bool_ == value;
}

// Whether a grouped row of the node has the literal `true`.
static bool presentation_has_grouped_row(const struct plan *plan, uint32_t id) {
    EACH (bp, sites_node_bindings(plan, &plan->nodes.at[id]))
        if (presentation_grouped_row(*bp) && presentation_literal_is(plan, *bp, true))
            return true;
    return false;
}

static bool presentation_has_slop(struct f32_x4 slop) {
    for (uint32_t k = 0; k < 4; k++)
        if (slop.at[k] != 0.f)
            return true;
    return false;
}

static bool presentation_angles_check(struct presentation_angles_state *s, struct plan_value value) {
    if (s->ty.some && !plan_value_conforms(&value, s->plan, s->ty.value))
        return false;
    struct f32_x3_f32_pair_option rotation = presentation_rotation_value(s->plan, &value);
    if (!rotation.some)
        return false;
    if (s->planar) {
        struct f32_option degrees = presentation_planar_degrees(rotation.value);
        if (!degrees.some)
            return false;
        s->moves |= fmodf(degrees.value, 360.f) != 0.f;
    } else {
        s->moves |= rotation.value.second != 0.f;
    }
    return true;
}

static bool presentation_angles_collect(void *context, struct plan_value value) {
    struct presentation_angles_state *s = context;
    s->valid &= presentation_angles_check(s, value);
    return true;
}

// presentation.rs:460-495
struct angles_option presentation_angles(const struct plan *plan, struct bindings_row b, bool planar) {
    struct presentation_angles_state s = {.plan = plan, .planar = planar, .valid = true};
    struct u32_option derive = bytecode_direct(plan_code_at(plan, b.expr), OPCODE_LOAD_DERIVE);
    if (derive.some)
        s.ty = (struct u32_option){true, plan->derives.at[derive.value].ty};
    struct plan_value_option literal = computed_literal_value(plan, b);
    if (literal.some) {
        if (!presentation_angles_check(&s, literal.value))
            return (struct angles_option){};
    } else if ((ANGLES_SELECT & BOUND_STYLE) != 0) {
        // An invalid literal in a closed choice must never fall back to numeric paint.
        bool closed = code_guarded_values(ANGLES_SELECT, plan, b, presentation_angles_collect, &s);
        if (!s.valid)
            return (struct angles_option){};
        if (!closed) {
            if ((ANGLES_SELECT & DEGREES) == 0)
                return (struct angles_option){};
            return (struct angles_option){true, ANGLES_DEGREES};
        }
    } else {
        return (struct angles_option){};
    }
    return (struct angles_option){true, s.moves ? ANGLES_MOVING : ANGLES_STILL};
}

// presentation.rs:513-518
struct slice_option presentation_transition_text(const struct plan_value *value) {
    // A reduced-motion rule with no base transition selects an absent value
    // on the other branch (LLP 1223.001 D2).
    if (value->kind == PLAN_VALUE_OPTION && !value->option)
        return (struct slice_option){true, TEXT("none")};
    if (!plan_value_is_str(value))
        return (struct slice_option){};
    return (struct slice_option){true, slice_trim(plan_value_text(value))};
}

// presentation.rs:521-525
struct f32_option presentation_layout_duration(struct slice text) {
    struct presentation_presentation policy = {};
    if (!presentation_presentation_layout_transition(&policy, text))
        return (struct f32_option){};
    if ((policy.transitions & 16) == 0)
        return (struct f32_option){};
    return (struct f32_option){true, policy.layout.duration};
}

// presentation.rs:527-534
static struct presentation_presentation_option presentation_layout_policy(const struct plan *plan,
                                                                          struct bindings_row binding) {
    if (!bindings_row_is_style(binding, GENERATED_STYLE_ID_LAYOUT_TRANSITION))
        return (struct presentation_presentation_option){};
    struct presentation_presentation policy = {};
    if (!presentation_presentation_style(&policy, plan, binding, nullptr))
        return (struct presentation_presentation_option){};
    return (struct presentation_presentation_option){true, policy};
}

// presentation.rs:554-578
struct slice_option presentation_android_motion_refusal(const struct plan *plan, struct bindings_row b,
                                                        bool painted_leaf, bool (*box_moves)(void *context),
                                                        void *context) {
    struct generated_style_id_option style = bindings_row_style_id(b);
    if (!style.some)
        return (struct slice_option){};
    switch (style.value) {
    case GENERATED_STYLE_ID_LAYOUT_TRANSITION: {
        struct presentation_presentation_option policy = presentation_layout_policy(plan, b);
        bool refused = !policy.some || ((policy.value.transitions & 16) != 0 && !box_moves(context));
        return refused ? (struct slice_option){true, TEXT("value.style.layout_transition")}
                       : (struct slice_option){};
    }
    // The paint unit checks the choices on a leaf. Other nodes need a fixed identity.
    case GENERATED_STYLE_ID_ROTATE:
    case GENERATED_STYLE_ID_ROTATE_AXIS: {
        if (painted_leaf)
            return (struct slice_option){};
        struct f32_option angle = presentation_planar_rotation(plan, b);
        if (angle.some && fmodf(angle.value, 360.f) == 0.f)
            return (struct slice_option){};
        if (style.value == GENERATED_STYLE_ID_ROTATE)
            return (struct slice_option){true, TEXT("value.style.rotate")};
        return (struct slice_option){true, TEXT("value.style.rotate_axis")};
    }
    default:
        return (struct slice_option){};
    }
}

// AppKit plays box geometry, height, planar transforms, opacity and background color on native
// layers.
// presentation.rs:582-596
bool presentation_transition_supported(
    const struct plan *plan, struct bindings_row binding, enum admission_host host,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *)) {
    struct presentation_presentation policy = {};
    bool valid =
        binding.id == GENERATED_STYLE_ID_TRANSITION
            ? presentation_presentation_css(&policy, plan, binding, parse, host != ADMISSION_HOST_APP_KIT)
            : presentation_presentation_style(&policy, plan, binding, nullptr);
    return valid
           && (host != ADMISSION_HOST_APP_KIT || (policy.transitions & ~(128u | 64u | 16u | 0b1111u)) == 0);
}

// presentation.rs:598-625
struct u32_u32_pair_option presentation_drag(const struct plan *plan, uint32_t handle, bool photo) {
    const struct nodes_row *node = &plan->nodes.at[handle];
    enum generated_prop_id prop =
        photo ? GENERATED_PROP_ID_TRANSFORM_DRAG_FOR : GENERATED_PROP_ID_HEIGHT_DRAG_FOR;
    enum event_kind release = photo ? EVENT_KIND_TRANSFORMRELEASE : EVENT_KIND_HEIGHTRELEASE;
    struct str_id_option name = sites_literal_prop(plan, node, prop);
    if (!name.some)
        return (struct u32_u32_pair_option){};
    if (!presentation_hears(plan, node, release)
        || (photo && !presentation_hears(plan, node, EVENT_KIND_TRANSFORMGEOMETRY)))
        return (struct u32_u32_pair_option){};
    uint32_t parent = handle;
    struct u32_u32_pair_option found = {};
    for (uint32_t depth = 1; depth <= plan->nodes.count; depth++) {
        struct u32_option id = sites_enclosing(plan, parent);
        if (!id.some)
            break;
        parent = id.value;
        struct str_id_option id_name =
            sites_literal_prop(plan, &plan->nodes.at[id.value], GENERATED_PROP_ID_ID);
        if (id_name.some && id_name.value.value == name.value.value) {
            if (found.some || (photo && !sites_enclosing(plan, id.value).some))
                return (struct u32_u32_pair_option){};
            found = (struct u32_u32_pair_option){true, {id.value, depth}};
        }
    }
    return found;
}

// Photo drags use an unrotated coordinate system from the handle to the root.
// The target receives translation and scale from the gesture presenter.
// presentation.rs:629-644
struct u32_u32_pair_option presentation_photo_rotation(const struct plan *plan, uint32_t handle) {
    struct u32_list nodes =
        mounts_ancestor_nodes(plan, (struct u32_option){true, handle}, (struct u32_option){});
    EACH (node, nodes) {
        struct u32_list ids = bindings_range_iter(plan->nodes.at[*node].bindings);
        struct u32_option last = {};
        EACH (id, ids)
            if (bindings_row_is_style(plan_binding(plan, *id), GENERATED_STYLE_ID_ROTATE))
                last = (struct u32_option){true, *id};
        if (!last.some)
            continue;
        struct angles_option angle = presentation_angles(plan, plan_binding(plan, last.value), false);
        if (!(angle.some && angle.value == ANGLES_STILL))
            return (struct u32_u32_pair_option){true, {*node, last.value}};
    }
    return (struct u32_u32_pair_option){};
}

// presentation.rs:674-676
bool presentation_grouped_row(struct bindings_row b) {
    return !b.written && bindings_row_is_prop(b, GENERATED_PROP_ID_GROUPED_ROW_SEPARATOR);
}

// presentation.rs:687-689
static bool presentation_generated_delete(const struct plan *plan, struct bindings_row b) {
    return !b.written && bindings_row_is_prop(b, GENERATED_PROP_ID_SWIPE_TRAILING)
           && !swipes_swipe_group(plan, b).some;
}

// A leading grouped symbol has a reserved slot. UIKit supplies the glyph
// size only while the author leaves its fitting and typography to the cell.
// presentation.rs:700-714
static bool presentation_list_symbol(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_IMAGE)
        return false;
    bool leading = false;
    EACH (bp, sites_node_bindings(plan, node)) {
        struct bindings_row b = *bp;
        struct generated_style_id_option style = bindings_row_style_id(b);
        if (!style.some)
            continue;
        bool sized = style.value == GENERATED_STYLE_ID_WIDTH || style.value == GENERATED_STYLE_ID_HEIGHT
                     || style.value == GENERATED_STYLE_ID_FONT_SIZE
                     || style.value == GENERATED_STYLE_ID_FONT_WEIGHT
                     || style.value == GENERATED_STYLE_ID_OBJECT_FIT;
        if (sized && b.written)
            return false;
        if (style.value == GENERATED_STYLE_ID_WIDTH) {
            struct slice_option text = bindings_row_direct_text(b, plan);
            leading = text.some && slice_is(text.value, "-exact-grouped-symbol-width");
        }
    }
    return leading;
}

// presentation.rs:716-720
bool presentation_readable(const struct plan *plan, struct bindings_row b) {
    struct slice_option text = bindings_row_direct_text(b, plan);
    return !b.written && bindings_row_is_style(b, GENERATED_STYLE_ID_PADDING_RIGHT) && text.some
           && slice_equal(text.value, READABLE_ROW_INSET);
}

// presentation.rs:729-753
uint32_t presentation_grouped_edges(const struct plan *plan, const struct nodes_row *node, bool uikit) {
    uint32_t edges = 1, asked = 0;
    EACH (bp, sites_node_bindings(plan, node)) {
        struct bindings_row b = *bp;
        if (uikit && presentation_generated_delete(plan, b)) {
            edges |= 16;
        } else if (b.written) {
            struct generated_style_id_option style = bindings_row_style_id(b);
            if (!style.some)
                continue;
            uint32_t edge = 0;
            switch (style.value) {
            case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
            case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
                edge = 2;
                break;
            case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
            case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
                edge = 4;
                break;
            case GENERATED_STYLE_ID_BACKGROUND_IMAGE:
                edges |= 4;
                continue;
            default:
                continue;
            }
            if (computed_literal_value(plan, b).some)
                edges |= edge;
            else
                asked |= edge;
        }
    }
    return edges | asked | (asked & ~edges) << GROUPED_ASKED;
}

// presentation.rs:759-761
struct u32_presentation_presentation_pair_list presentation_resolve_with(
    const struct plan *plan,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *)) {
    return presentation_resolve_for(plan, parse, ADMISSION_HOST_CURRENT);
}

// presentation.rs:763-881
struct u32_presentation_presentation_pair_list presentation_resolve_for(
    const struct plan *plan,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    enum admission_host host) {
    bool uikit = host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_PORTABLE;
    struct presentation_rows rows = {};
    bool selection = style_selection_uses_selection_group(plan, uikit);
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        // A part of a drawing has no box to present.
        if (sites_svg_part(node))
            continue;
        struct presentation_presentation row = {};
        if (uikit && presentation_list_symbol(plan, node))
            row.grouped_edges = 8;
        EACH (bp, sites_node_bindings(plan, node)) {
            struct bindings_row b = *bp;
            if (uikit && presentation_readable(plan, b)) {
                // The scroll owns the line. Its cell can be inside a wrapper or disclosure.
                struct u32_option path = {true, i};
                while (path.some && !presentation_has_grouped_row(plan, path.value))
                    path = sites_enclosing(plan, path.value);
                if (path.some) {
                    uint32_t id = path.value;
                    presentation_rows_entry(&rows, id, nullptr)->grouped_edges |= 8;
                    if (id != i && swipes_has_swipe(plan, &plan->nodes.at[id]))
                        row.grouped_edges |= 8;
                }
            }
            struct u32_option swipe = swipes_swipe_group(plan, b);
            if (swipe.some) {
                row.grouped_edges |= swipe.value;
            } else if (presentation_grouped_row(b)) {
                row.grouped_edges |= presentation_literal_is(plan, b, false)
                                         ? GROUPED_TITLE
                                         : presentation_grouped_edges(plan, node, uikit);
            } else if (host == ADMISSION_HOST_UI_KIT && !b.written
                       && (bindings_row_is_style(b, GENERATED_STYLE_ID_BACKGROUND_COLOR)
                           || bindings_row_is_style(b, GENERATED_STYLE_ID_BORDER_WIDTH_TOP))) {
                struct slice_option text = bindings_row_direct_text(b, plan);
                if (text.some && slice_in(text.value, "-exact-grouped-ground", "-exact-grouped-page-ground"))
                    row.grouped_edges |= 32;
                else if (text.some && slice_is(text.value, "-exact-grouped-card-fill"))
                    row.grouped_edges |= 64;
                else if (text.some && slice_is(text.value, "-exact-grouped-edge-width"))
                    row.grouped_edges |= 128;
            } else if (host == ADMISSION_HOST_UI_KIT && !b.written
                       && bindings_row_is_style(b, GENERATED_STYLE_ID_CORNER_SHAPE)) {
                // The iOS column of this metric is the continuous curve.
                struct slice_option text = bindings_row_direct_text(b, plan);
                row.continuous = text.some && slice_is(text.value, "-exact-grouped-card-corner-shape");
            } else if (!presentation_resolves_policy(b)) {
                continue;
            } else if (b.kind == BINDING_KIND_STYLE) {
                presentation_presentation_style(&row, plan, b, parse);
            } else {
                bool photo = b.id == GENERATED_PROP_ID_TRANSFORM_DRAG_FOR;
                struct u32_u32_pair_option drag = presentation_drag(plan, i, photo);
                if (drag.some) {
                    presentation_rows_entry(&rows, drag.value.first, nullptr)->target = true;
                    row.depth = drag.value.second;
                    row.photo = photo;
                }
            }
        }
        // Only a `scroll` that zooms tells `manipulation` from `auto`.
        bool max_zoom = false;
        EACH (bp, sites_node_bindings(plan, node))
            max_zoom |= bindings_row_is_prop(*bp, GENERATED_PROP_ID_MAX_ZOOM);
        if (row.touch == 32 && !max_zoom)
            row.touch = 0;
        // Without a layout transition of its own, a shared element flies on Android. Only a policy
        // tells the host that the element turns its motion off (LLP 1013.000 D2).
        bool layout_transition = false, shared_element = false;
        EACH (bp, sites_node_bindings(plan, node)) {
            layout_transition |= bindings_row_is_style(*bp, GENERATED_STYLE_ID_LAYOUT_TRANSITION);
            shared_element |= bindings_row_is_prop(*bp, GENERATED_PROP_ID_SHARED_ELEMENT);
        }
        if (admission_host_presenter(host) == ADMISSION_HOST_ANDROID_CANVAS && layout_transition
            && shared_element)
            row.transitions |= 16;
        // UIKit reports where a revision leaves such a row. An authored group already has bit 256,
        // where this bit is part of its policy.
        if (SWIPE_TOGGLES && host == ADMISSION_HOST_UI_KIT
            && presentation_hears(plan, node, EVENT_KIND_TOGGLE)) {
            bool generated = false;
            EACH (bp, sites_node_bindings(plan, node))
                generated |= presentation_generated_delete(plan, *bp);
            if (generated)
                row.grouped_edges |= 512;
        }
        if (presentation_hears(plan, node, EVENT_KIND_PAN)) {
            row.touch |= 4;
            if (presentation_hears(plan, node, EVENT_KIND_PANRELEASE))
                row.touch |= 8;
            if (presentation_hears(plan, node, EVENT_KIND_PANCANCEL))
                row.touch |= 16;
        }
        if (selection)
            row.selection = style_selection_selection_boundary(plan, i, uikit);
        if (presentation_presentation_styled(row) || row.smooth_scroll || presentation_has_slop(row.slop)
            || row.depth != 0 || row.selection.some || row.grouped_edges != 0) {
            struct presentation_presentation *entry = presentation_rows_entry(&rows, i, nullptr);
            row.target = entry->target;
            row.grouped_edges |= entry->grouped_edges;
            *entry = row;
        }
    }
    struct u32_presentation_presentation_pair_list out = {};
    EACH (e, rows)
        PUSH(&out, {e->key, e->value});
    return out;
}
