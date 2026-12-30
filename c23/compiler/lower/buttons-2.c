// contract/lower/src/buttons.rs
#include "lower.h"

static bool buttons_known_caption(const struct ast_node *node);
static bool lower_lowerer_paints_a_radio(struct lower_lowerer *self, struct ast_node_list nodes, bool *out,
                                         struct lower_error *error);

// The last attribute of `attrs` named `name`, or null.
static const struct ast_attr *buttons_last_named(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// Whether an attribute of either list writes a style row.
static bool buttons_writes_row(struct ast_attr_list first, struct ast_attr_list second) {
    EACH (a, first)
        if (valued_rows(a).count)
            return true;
    EACH (a, second)
        if (valued_rows(a).count)
            return true;
    return false;
}

// Whether an attribute of either list writes a row that disables the platform's appearance.
static bool buttons_disables_row(struct ast_attr_list first, struct ast_attr_list second) {
    EACH (a, first)
        EACH (id, valued_rows(a))
            if (fields_disables(*id))
                return true;
    EACH (a, second)
        EACH (id, valued_rows(a))
            if (fields_disables(*id))
                return true;
    return false;
}

// Whether a text holds a line break.
static bool buttons_has_break(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '\n' || text.at[i] == '\r')
            return true;
    return false;
}

// buttons.rs:275-315
bool lower_lowerer_styled_button_face(struct lower_lowerer *self, struct ast_node_list nodes, bool *out,
                                      struct lower_error *error) {
    EACH (node, nodes) {
        bool styled = false;
        if (face_is_badge(node)) {
            // A tab's badge is the author's own box, drawn as written.
            styled = false;
        } else {
            switch (node->kind) {
            case AST_NODE_ELEMENT: {
                struct ast_attr_list_option omitted =
                    lower_lowerer_without_inherited(self, node->element.attrs);
                struct ast_attr_list attrs = omitted.some ? omitted.value : node->element.attrs;
                struct slice_ast_attr_list_pair_option class = {};
                TRY(lower_lowerer_class_rows(self, attrs, &class, error));
                struct ast_attr_list rows = class.some ? class.value.second : (struct ast_attr_list){};
                styled = buttons_writes_row(rows, attrs);
                break;
            }
            case AST_NODE_WHEN:
                TRY(lower_lowerer_styled_button_face(self, node->when.then, &styled, error));
                if (!styled)
                    TRY(lower_lowerer_styled_button_face(self, node->when.otherwise, &styled, error));
                break;
            case AST_NODE_MATCH:
                TRY(lower_lowerer_styled_button_face(self, node->match.some.second, &styled, error));
                if (!styled)
                    TRY(lower_lowerer_styled_button_face(self, node->match.none, &styled, error));
                break;
            case AST_NODE_MATCH_ARMS:
                EACH (arm, node->match_arms.arms) {
                    TRY(lower_lowerer_styled_button_face(self, arm->body, &styled, error));
                    if (styled)
                        break;
                }
                break;
            case AST_NODE_LET:
                TRY(lower_lowerer_styled_button_face(self, node->let.body, &styled, error));
                break;
            case AST_NODE_WITH_STYLE:
                TRY(lower_lowerer_styled_button_face(self, node->with_style.body, &styled, error));
                break;
            default:
                break;
            }
        }
        if (styled) {
            *out = true;
            return true;
        }
    }
    *out = false;
    return true;
}

// buttons.rs:321-352
bool lower_lowerer_subtitle_site(struct lower_lowerer *self, struct ast_attr_list class,
                                 struct ast_attr_list own, struct ast_node_list children,
                                 struct lower_error *error) {
    const struct ast_attr *direction = buttons_last_named(own, TEXT("flex-direction"));
    if (!direction)
        direction = buttons_last_named(class, TEXT("flex-direction"));
    if (!direction || (direction->value.kind == EXPR_STR && slice_is(direction->value.str.text, "row")))
        return true;
    bool panel = !self->menu_parent.some || self->menu_parent.value == MENU_ROWS_PARENT_POPOVER;
    if (!panel || !self->sites)
        return true;
    struct ast_node_list_option face = grouped_unsheet(children);
    if (face.some)
        children = face.value;
    struct ast_node_list_option spinner = {};
    TRY(button_spinner_spinner_as_image(children, &spinner, error));
    if (spinner.some)
        children = spinner.value;
    bool tab = buttons_last_named(own, TEXT("aria-controls")) != nullptr;
    struct u8_u8_pair_list faces = {};
    TRY(face_counts(self, children, tab, &faces, error));
    EACH (face, faces)
        if (face->first > 1) {
            syntax_span_set_add(&self->sites->button_subtitles, direction->span);
            break;
        }
    return true;
}

// buttons.rs:359-401
bool lower_lowerer_sizing_titles(struct lower_lowerer *self, const struct types_scope *scope, uint16_t locals,
                                 struct plan_code_option *out, struct lower_error *error) {
    if (!self->sizing_titles.some) {
        *out = (struct plan_code_option){};
        return true;
    }
    struct ast_attr a = self->sizing_titles.value.first;
    bool known = self->sizing_titles.value.second;
    if (a.value.kind == EXPR_LIST) {
        struct slice_option_list literal = {};
        EACH (item, a.value.list.items)
            PUSH(&literal, values_constant_text(item));
        EACH (text, literal)
            if (text->some && buttons_has_break(text->value))
                return error_err(TEXT("lower-attr-type"),
                                 TEXT("each title in `-exact-sizing-titles` is one line"), a.span, error);
        bool complete = true;
        EACH (text, literal)
            if (!text->some)
                complete = false;
        if (complete) {
            struct slice_list titles = {};
            EACH (text, literal)
                PUSH(&titles, text->value);
            RETAIN(title, &titles, slice_trim(*title).length > 0);
            if (titles.count == 0) {
                *out = (struct plan_code_option){};
                return true;
            }
            if (!known)
                INSERT(&titles, 0, (struct slice){});
            struct plan_value value = plan_value_str(slice_join(titles, TEXT("\n")));
            *out = (struct plan_code_option){true, plan_builder_constant(&self->b, &value)};
            return true;
        }
    }
    struct asm_ asm_ = {};
    asm__str(&asm_, plan_builder_str(&self->b, TEXT("\n")));
    struct types_ty ty = {};
    TRY(expr_compile(self, &asm_, &a.value, scope, &locals, &ty, error));
    bool strings = (ty.kind == TYPES_TY_LIST && types_ty_is_string(ty.list))
                   || (ty.kind == TYPES_TY_BOUNDED_LIST && types_ty_is_string(ty.bounded_list.item));
    if (!strings)
        return error_err(
            TEXT("lower-attr-type"),
            format("`-exact-sizing-titles` is a list of strings, the titles the button can show; got `{}`",
                   types_ty_text(&ty)),
            a.span, error);
    asm__str(&asm_, plan_builder_str(&self->b, TEXT("\n")));
    asm__call(&asm_, STDLIB_JOIN);
    asm__simple(&asm_, OPCODE_CONCAT);
    *out = (struct plan_code_option){true, plan_builder_code(&self->b, asm_)};
    return true;
}

// buttons.rs:406-412
bool buttons_plain_caption(const struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT)
        return slice_is(node->element.tag, "text");
    if (node->kind == AST_NODE_WHEN) {
        EACH (child, ast_node_children(node))
            if (!buttons_plain_caption(*child))
                return false;
        return true;
    }
    return false;
}

// buttons.rs:415-418
bool buttons_known_face(struct ast_attr_list attrs, struct ast_node_list children) {
    const struct ast_attr *size = buttons_last_named(attrs, TEXT("-exact-control-size"));
    if (!size || !native_rows_literals(&size->value).some)
        return false;
    EACH (child, children)
        if (!buttons_known_caption(child))
            return false;
    return true;
}

// buttons.rs:420-425
static bool buttons_known_caption(const struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT) {
        EACH (text, node->element.positional)
            if (!native_rows_literals(text).some)
                return false;
        return true;
    }
    EACH (child, ast_node_children(node))
        if (!buttons_known_caption(*child))
            return false;
    return true;
}

// buttons.rs:428-433
struct slice_option buttons_literal(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *a = buttons_last_named(attrs, name);
    if (!a || a->value.kind != EXPR_STR)
        return (struct slice_option){};
    return (struct slice_option){true, a->value.str.text};
}

// buttons.rs:443-465
bool lower_lowerer_painted_radio_group(struct lower_lowerer *self, struct ast_attr_list attrs,
                                       struct ast_attr_list class, struct ast_node_list children,
                                       struct syntax_span span, struct ast_attr_option *out,
                                       struct lower_error *error) {
    struct slice_option role = buttons_literal(attrs, TEXT("role"));
    if (!role.some || !slice_is(role.value, "radiogroup") || buttons_last_named(class, TEXT("appearance"))
        || buttons_last_named(attrs, TEXT("appearance"))) {
        *out = (struct ast_attr_option){};
        return true;
    }
    bool paints = false;
    TRY(lower_lowerer_paints_a_radio(self, children, &paints, error));
    if (!paints) {
        *out = (struct ast_attr_option){};
        return true;
    }
    // Written, as the author's paint is what asked for it: every host
    // keeps a group whose `appearance: none` is written as authored.
    *out = (struct ast_attr_option){true,
                                    {.name = TEXT("appearance"),
                                     .value = {.kind = EXPR_STR, .str = {TEXT("none"), span}},
                                     .span = span,
                                     .written = true}};
    return true;
}

// buttons.rs:470-501
static bool lower_lowerer_paints_a_radio(struct lower_lowerer *self, struct ast_node_list nodes, bool *out,
                                         struct lower_error *error) {
    EACH (node, nodes) {
        bool paints = false;
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice_option role = buttons_literal(node->element.attrs, TEXT("role"));
            if (slice_is(node->element.tag, "button") && role.some && slice_is(role.value, "radio")) {
                struct ast_attr_list_option omitted =
                    lower_lowerer_without_inherited(self, node->element.attrs);
                struct ast_attr_list attrs = omitted.some ? omitted.value : node->element.attrs;
                struct slice_ast_attr_list_pair_option class = {};
                TRY(lower_lowerer_class_rows(self, attrs, &class, error));
                struct ast_attr_list rows = class.some ? class.value.second : (struct ast_attr_list){};
                paints = buttons_disables_row(rows, attrs);
            }
        } else if (node->kind != AST_NODE_USE && node->kind != AST_NODE_CHILDREN) {
            EACH (list, ast_node_child_lists(node)) {
                TRY(lower_lowerer_paints_a_radio(self, *list, &paints, error));
                if (paints)
                    break;
            }
        }
        if (paints) {
            *out = true;
            return true;
        }
    }
    *out = false;
    return true;
}

// buttons.rs:521-539
struct slice buttons_button_style_edit(const struct bare *kind, struct slice reason, bool titles) {
    struct slice custom =
        titles ? TEXT("for a custom face, remove `buttonStyle` and `-exact-sizing-titles` (or write "
                      "`appearance=\"none\"` "
                      "without them)")
               : TEXT("for a custom face, remove `buttonStyle` (or write `appearance=\"none\"` without it)");
    if (kind->kind == BARE_FACE)
        return format(
            "{}. A native button's face is `text`s and a symbol `image`, the symbol sized by `font-size` on "
            "the `image` (`font-size=\"-exact-title3\"`); {}",
            reason, custom);
    if (kind->kind == BARE_DROPS)
        return format("to keep the native button, remove `{}` (it drops the platform's appearance); {}",
                      kind->drops, custom);
    if (kind->kind == BARE_PLACE)
        return format("{}. This button is bare: {}", custom, reason);
    return reason;
}
