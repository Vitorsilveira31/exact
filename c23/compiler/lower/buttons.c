// contract/lower/src/buttons.rs
#include "lower.h"

static bool buttons_preserves_face(enum generated_style_id id);
static bool buttons_undecided_button(const struct ast_node *node);

struct button_look {
    struct slice name;
    struct bool_option look;
};
LIST(button_look_list, struct button_look);
MAP(button_looks_map, struct syntax_span, struct button_look_list, syntax_span_order);

struct node_canvas {
    const struct ast_node *node;
    bool canvas;
};
LIST(node_canvas_list, struct node_canvas);

struct button_bare {
    struct bare kind;
    struct slice reason;
};
struct button_bare_option {
    bool some;
    struct button_bare value;
};

struct button_disabled {
    struct slice longhand;
    struct slice written;
};
struct button_disabled_option {
    bool some;
    struct button_disabled value;
};

// buttons.rs:18-53
// Rows that place, size or show a native button without changing its face. `display` is here
// because admission (`check_native_button`) takes only the button's own `flex` or `none`.
static bool buttons_preserves_face(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_DISPLAY:
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_PRESS_HAPTIC:
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_ALIGN_SELF:
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_POSITION_TYPE:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_ASPECT_RATIO:
    case GENERATED_STYLE_ID_Z_INDEX:
    case GENERATED_STYLE_ID_GRID_COLUMN:
    case GENERATED_STYLE_ID_GRID_ROW:
        return true;
    default:
        return false;
    }
}

// buttons.rs:57-59
bool buttons_tint(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_ACCENT_COLOR;
}

// buttons.rs:62-64
struct ast_node_ref_list buttons_undecided(struct ast_node_list view) {
    struct ast_node_ref_list out = ast_node_walk(view);
    RETAIN(node, &out, buttons_undecided_button(*node));
    return out;
}

// buttons.rs:66-69
static bool buttons_undecided_button(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "button"))
        return false;
    EACH (a, node->element.attrs)
        if (slice_is(a->name, "appearance"))
            return false;
    return true;
}

static bool buttons_shares(const struct components_admit_prepared *prepared, struct slice c) {
    EACH (def, prepared->defs)
        if (slice_equal(def->first, c))
            return true;
    return false;
}

static bool buttons_within(const struct expanded *full, uint32_t instance, struct slice name) {
    for (struct u32_option at = {true, instance}; at.some; at = full->instances.at[at.value].parent)
        if (slice_equal(full->instances.at[at.value].component, name))
            return true;
    return false;
}

static bool buttons_writes_face(struct ast_attr_list attrs) {
    EACH (a, attrs)
        EACH (id, valued_rows(a))
            if (!buttons_preserves_face(*id) && !buttons_tint(*id))
                return true;
    return false;
}

static struct ast_attr_ref_list buttons_attr_refs(struct ast_attr_list attrs) {
    struct ast_attr_ref_list refs = {};
    EACH (a, attrs)
        PUSH(&refs, a);
    return refs;
}

static struct button_disabled_option buttons_disabled(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        EACH (id, valued_rows(a)) {
            if (!fields_disables(*id))
                continue;
            struct slice_option longhand = vocab_style_longhand(*id);
            if (!longhand.some)
                UNREACHABLE("a disabling row has a CSS longhand");
            return (struct button_disabled_option){true, {longhand.value, a->name}};
        }
    }
    return (struct button_disabled_option){};
}

// buttons.rs:73-84
struct slice_set lower_lowerer_expandable(struct lower_lowerer *self,
                                          const struct components_admit_prepared *prepared,
                                          const struct expanded *full) {
    // Such a page has nothing smaller to fall back to.
    const struct v_next_syntax *vnext = ast_file_vnext(self->file);
    bool keyed = vnext && vnext->keep_keyed_calls;
    struct slice_set out = {};
    EACH (def, prepared->defs)
        if (!full->too_large && !keyed && !slice_syntax_span_map_has(full->task_frames, def->first))
            slice_set_add(&out, def->first);
    return out;
}

// buttons.rs:90-135
struct slice_set_slice_set_pair lower_lowerer_drawn_apart(struct lower_lowerer *self,
                                                          const struct components_admit_prepared *prepared,
                                                          const struct expanded *full,
                                                          struct slice_set kept) {
    struct button_looks_map shared = {};
    EACH (called, prepared->called) {
        if (!buttons_shares(prepared, called->name))
            continue;
        EACH (button, buttons_undecided(called->view)) {
            struct syntax_span_bool_option_u32_triple found = lower_lowerer_look(self, *button, false);
            struct button_look_list *looks = button_looks_map_entry(&shared, found.first, nullptr);
            PUSH(looks, ((struct button_look){called->name, found.second}));
        }
    }
    struct slice_set apart = {};
    struct slice_set in_canvas = {};
    if (shared.count == 0)
        return (struct slice_set_slice_set_pair){apart, in_canvas};

    struct node_canvas_list pending = {};
    EACH (n, full->root.view)
        PUSH(&pending, ((struct node_canvas){n, false}));
    while (pending.count) {
        struct node_canvas top = *POP(&pending);
        const struct ast_node *node = top.node;
        bool inner = top.canvas || (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "canvas"));
        EACH (list, ast_node_child_lists(node))
            EACH (child, *list)
                PUSH(&pending, ((struct node_canvas){child, inner}));
        struct button_look_list *bodies = nullptr;
        if (buttons_undecided_button(node))
            bodies = button_looks_map_get(shared, ast_node_span(node));
        if (!bodies)
            continue;
        EACH (body, *bodies) {
            struct syntax_span_bool_option_u32_triple here = lower_lowerer_look(self, node, false);
            if (!buttons_within(full, here.third, body->name))
                continue;
            if (!bool_option_equal(here.second, body->look) && slice_set_has(kept, body->name)) {
                slice_set_add(&apart, body->name);
            } else if (top.canvas
                       && !bool_option_equal(lower_lowerer_look(self, node, true).second, body->look)) {
                // A shared caller would hold the call that has to expand.
                for (struct u32_option at = {true, here.third}; at.some;
                     at = full->instances.at[at.value].parent) {
                    struct slice component = full->instances.at[at.value].component;
                    if (buttons_shares(prepared, component) && !slice_set_has(self->cx.in_canvas, component))
                        slice_set_add(&in_canvas, component);
                }
            }
        }
    }
    return (struct slice_set_slice_set_pair){apart, in_canvas};
}

// buttons.rs:139-159
struct syntax_span_bool_option_u32_triple lower_lowerer_look(struct lower_lowerer *self,
                                                             const struct ast_node *button, bool canvas) {
    if (button->kind != AST_NODE_ELEMENT)
        UNREACHABLE("`undecided` gives elements");
    struct ast_attr_list_option omitted = lower_lowerer_without_inherited(self, button->element.attrs);
    struct ast_attr_list own = omitted.some ? omitted.value : button->element.attrs;
    struct slice_ast_attr_list_pair_option class = {};
    struct lower_error refusal = {};
    struct bool_option native = {};
    if (lower_lowerer_class_rows(self, own, &class, &refusal)) {
        struct ast_attr_list rows = class.some ? class.value.second : (struct ast_attr_list){};
        struct slice_option context =
            canvas ? (struct slice_option){true, TEXT("a `canvas`")} : (struct slice_option){};
        struct button_site_option site = {};
        if (lower_lowerer_button_appearance(self, button->element.tag, rows, own, button->element.children,
                                            context, button->element.span, &site, &refusal)
            && site.some)
            native = (struct bool_option){true, site.value.native};
    }
    return (struct syntax_span_bool_option_u32_triple){button->element.span, native,
                                                       button->element.instance};
}

// buttons.rs:163-273
bool lower_lowerer_button_appearance(struct lower_lowerer *self, struct slice tag, struct ast_attr_list class,
                                     struct ast_attr_list own, struct ast_node_list children,
                                     struct slice_option context, struct syntax_span span,
                                     struct button_site_option *out, struct lower_error *error) {
    if (!slice_is(tag, "button")) {
        *out = (struct button_site_option){};
        return true;
    }
    struct ast_attr_list attrs = {};
    EACH (a, class)
        PUSH(&attrs, ast_attr_clone(a));
    EACH (a, own)
        PUSH(&attrs, ast_attr_clone(a));
    const struct ast_attr *appearance = nullptr;
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "appearance")) {
            appearance = a;
            break;
        }
    struct slice_option explicit_value = {};
    if (appearance) {
        if (appearance->value.kind == EXPR_STR
            && (slice_is(appearance->value.str.text, "auto") || slice_is(appearance->value.str.text, "none")))
            explicit_value = (struct slice_option){true, appearance->value.str.text};
        else
            return error_err(
                TEXT("lower-appearance"),
                TEXT("a `button`'s `appearance` is a literal: `\"auto\"` (the platform's own button) or "
                     "`\"none\"` (the bare box). To switch between them, write `if` with two buttons"),
                appearance->span, error);
    }
    if (explicit_value.some && slice_is(explicit_value.value, "none")) {
        *out = (struct button_site_option){true, {false, {}, false}};
        return true;
    }

    struct ast_node_list_option face = grouped_unsheet(children);
    if (face.some)
        children = face.value;
    // UIKit and AppKit draw the buttons of a bar.
    bool in_bar = false;
    if (self->cx.shortcut_platform.some && slice_is(self->cx.shortcut_platform.value, "ios"))
        in_bar = self->in_header || self->in_bottom_toolbar;
    else if (self->cx.shortcut_platform.some && slice_is(self->cx.shortcut_platform.value, "macos"))
        in_bar = self->in_header;
    struct ast_node_list_option spinner = {};
    if (in_bar || button_spinner_takes_spinner(buttons_attr_refs(attrs))) {
        if (!button_spinner_spinner_as_image(children, &spinner, error))
            return false;
    }
    if (spinner.some)
        children = spinner.value;

    struct ast_attr_list_option timed = motion_attrs(attrs, theme_motion_tokens(&self->cx));
    struct ast_attr_list timed_attrs = timed.some ? timed.value : attrs;
    struct ast_attr_list_option composed = {};
    if (!lower_lowerer_compose_animation(self, timed_attrs, &composed, error))
        return false;
    struct ast_attr_list checked = composed.some ? composed.value : timed_attrs;
    struct button_disabled_option disabled = buttons_disabled(attrs);

    if (explicit_value.some && slice_is(explicit_value.value, "auto")) {
        if (!lower_lowerer_check_native_button(self, checked, children, span, error))
            return false;
        *out = (struct button_site_option){true, {true, {}, false}};
        return true;
    }

    const struct ast_attr *titles = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "-exact-sizing-titles")) {
            titles = a;
            break;
        }
    struct button_bare_option bare = {};
    if (context.some) {
        bare = (struct button_bare_option){true, {{.kind = BARE_PLACE}, context.value}};
    } else if (disabled.some) {
        bare = (struct button_bare_option){
            true, {{.kind = BARE_DROPS, .drops = disabled.value.written}, disabled.value.longhand}};
    } else {
        struct lower_error refusal = {};
        if (!lower_lowerer_check_native_button(self, checked, children, span, &refusal)) {
            // Only the list of titles is refused, so the button stays native.
            if (titles && syntax_span_equal(titles->span, refusal.span)) {
                *error = refusal;
                return false;
            }
            struct bare kind = {.kind = BARE_PLACE};
            if (slice_in(refusal.id, "lower-button-content", "lower-button-style-attr"))
                kind.kind = BARE_FACE;
            else if (slice_is(refusal.id, "lower-button-style"))
                kind.kind = BARE_STYLE;
            bare = (struct button_bare_option){true, {kind, refusal.message}};
        }
    }
    if (bare.some) {
        const struct ast_attr *style = nullptr;
        EACH (a, attrs)
            if (slice_is(a->name, "buttonStyle")) {
                style = a;
                break;
            }
        if (style)
            return error_err(
                TEXT("lower-button-style"),
                buttons_button_style_edit(&bare.value.kind, bare.value.reason, titles != nullptr),
                style->span, error);
        if (bare.value.kind.kind == BARE_FACE && titles)
            return error_err(TEXT("lower-button-style-attr"), bare.value.reason, titles->span, error);
    }
    struct slice_option bare_reason =
        bare.some ? (struct slice_option){true, bare.value.reason} : (struct slice_option){};
    bool native = !bare.some;
    bool migrate = false;
    if (native && self->sites) {
        migrate = buttons_writes_face(attrs);
        if (!migrate && !lower_lowerer_styled_button_face(self, children, &migrate, error))
            return false;
    }
    *out = (struct button_site_option){true, {native, bare_reason, migrate}};
    return true;
}
