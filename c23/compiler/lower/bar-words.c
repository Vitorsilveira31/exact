// contract/lower/src/bar_words.rs
#include "lower.h"

#define FALLBACK_TITLE TEXT("-exact-fallback-title")

static bool lower_lowerer_always_titled(struct lower_lowerer *self, struct ast_node_list children);

// The last attribute with the name, or null.
static const struct ast_attr *last_attr_named(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// bar_words.rs:15-70
bool lower_lowerer_bar_words(struct lower_lowerer *self, struct slice_slice_option_pair arg1,
                             struct ast_attr_list attrs, struct ast_node_list children,
                             const struct types_scope *scope, struct syntax_span_u32_pair arg5,
                             struct ast_attr_list_ast_node_list_pair_option *out, struct lower_error *error) {
    *out = (struct ast_attr_list_ast_node_list_pair_option){};
    const struct ast_attr *words = last_attr_named(attrs, FALLBACK_TITLE);
    bool role = last_attr_named(attrs, BUTTON_ROLE) != nullptr;
    if (words) {
        if (!role)
            return error_err(TEXT("lower-attr-tag"), NEEDS_ROLE, words->span, error);
        if (children.count)
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT(
                    "This button shows its own title or image on every host. Remove `-exact-fallback-title`"),
                words->span, error);
        struct types_ty ty = {};
        struct type_error inference_error = {};
        bool typed = inference_infer(&words->value, scope, &self->types->shapes, &ty, &inference_error);
        if (!typed || ty.kind != TYPES_TY_STRING || native_rows_always_empty(&words->value))
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`-exact-fallback-title` takes the words to show, such as \"Done\""),
                             words->span, error);
    }
    if (!role)
        return true;
    // Every target checks the role's place, so one source gets one answer.
    struct syntax_span_option checked = {};
    TRY(menus_check_button_role(arg1.first, arg1.second, attrs, &checked, error));
    bool ordinary = words != nullptr;
    // Without a target the app runs as on the web, but its plan can go to any host.
    if (self->cx.shortcut_platform.some) {
        if (slice_in(self->cx.shortcut_platform.value, "ios", "macos"))
            ordinary = false;
        else
            ordinary = words != nullptr || lower_lowerer_always_titled(self, children);
    }
    if (!words && !ordinary)
        return true;
    struct ast_attr_list kept_attrs = ast_attr_list_clone(attrs);
    RETAIN(a, &kept_attrs,
           !slice_equal(a->name, FALLBACK_TITLE) && !(ordinary && slice_equal(a->name, BUTTON_ROLE)));
    struct ast_node_list kept_children = ast_node_list_clone(children);
    if (words && ordinary)
        PUSH(&kept_children,
             ((struct ast_node){
                 .kind = AST_NODE_ELEMENT,
                 .element = {.tag = TEXT("text"),
                             .positional = LIST_OF(struct expr_list, expr_clone(&words->value)),
                             .attrs = {},
                             .children = {},
                             .span = arg5.first,
                             .instance = arg5.second},
             }));
    *out = (struct ast_attr_list_ast_node_list_pair_option){true, {kept_attrs, kept_children}};
    return true;
}

// bar_words.rs:72-78
static bool lower_lowerer_always_titled(struct lower_lowerer *self, struct ast_node_list children) {
    struct lower_error ignored = {};
    struct ast_node_list_option spinner = {};
    if (!button_spinner_spinner_as_image(children, &spinner, &ignored))
        return false;
    struct ast_node_list nodes = spinner.some ? spinner.value : children;
    struct u8_u8_pair_list faces = {};
    if (!face_counts(self, nodes, false, &faces, &ignored))
        return false;
    EACH (face, faces)
        if (face->first == 0)
            return false;
    return true;
}
