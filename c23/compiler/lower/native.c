// contract/lower/src/native.rs
#include "lower.h"

static const struct slice NATIVE_RESERVED_1[] = {
    TEXT("annotation-xml"), TEXT("color-profile"),    TEXT("font-face"),      TEXT("font-face-src"),
    TEXT("font-face-uri"),  TEXT("font-face-format"), TEXT("font-face-name"), TEXT("missing-glyph"),
};
const struct slice_list NATIVE_RESERVED = {(void *)NATIVE_RESERVED_1, 8, 0};
static const struct slice BOX_PROPS_1[] = {
    TEXT("testId"), TEXT("id"), TEXT("role"), TEXT("disabled"), TEXT("inert"), TEXT("tabindex"),
};
static const struct slice_list BOX_PROPS = {(void *)BOX_PROPS_1, 6, 0};
static const struct slice NATIVE_MODULE_EVENTS_1[] = {
    TEXT("press"),   TEXT("change"), TEXT("hover"), TEXT("focus"),   TEXT("blur"),
    TEXT("keydown"), TEXT("submit"), TEXT("load"),  TEXT("message"),
};
const struct slice_list NATIVE_MODULE_EVENTS = {(void *)NATIVE_MODULE_EVENTS_1, 9, 0};
static const struct slice CONTROL_PROPS_1[] = {
    TEXT("value"),
    TEXT("placeholder"),
    TEXT("autofocus"),
    TEXT("type"),
    TEXT("min"),
    TEXT("max"),
    TEXT("step"),
    TEXT("-exact-neutral-value"),
    TEXT("list"),
    TEXT("accept"),
    TEXT("multiple"),
    TEXT("readonly"),
    TEXT("inputmode"),
    TEXT("enterkeyhint"),
    TEXT("autocomplete"),
    TEXT("autocapitalize"),
    TEXT("autocorrect"),
    TEXT("spellcheck"),
    TEXT("writingsuggestions"),
    TEXT("-exact-smart-quotes"),
    TEXT("-exact-smart-dashes"),
    TEXT("-exact-text-replacement"),
    TEXT("-exact-text-axis"),
    TEXT("markup"),
    TEXT("emojiPicker"),
    TEXT("checked"),
    TEXT("name"),
};
static const struct slice_list CONTROL_PROPS = {(void *)CONTROL_PROPS_1, 27, 0};

// native.rs:37-54
bool native_is_module_tag(struct slice name) {
    bool segment_start = true, dashed = false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint8_t b = name.at[i];
        if (segment_start) {
            if (!is_ascii_lower(b))
                return false;
            segment_start = false;
        } else if (b == '-') {
            dashed = true;
            segment_start = true;
        } else if (!(is_ascii_lower(b) || is_ascii_digit(b) || b == '_')) {
            return false;
        }
    }
    return dashed && !segment_start && !slice_list_has(NATIVE_RESERVED, name) && !tags_tag(name).some;
}

// native.rs:60-67
struct tag_option native_tag(struct slice name) {
    if (!native_is_module_tag(name))
        return (struct tag_option){};
    static const struct generated_style_id_slice_pair DISPLAY_BLOCK[] = {
        {GENERATED_STYLE_ID_DISPLAY, TEXT("block")},
    };
    return (struct tag_option){true,
                               {GENERATED_NODE_TYPE_NATIVE_VIEW, {(void *)DISPLAY_BLOCK, 1, 0}, {}, {}}};
}

// native.rs:73-80
bool native_leftover(struct slice tag, const struct ast_attr *a) {
    return native_is_module_tag(tag) && !slice_is(a->name, "class") && !slice_is(a->name, "gesture")
           && !dataset_word(a->name).some && (!tags_attr(a->name).some || svg_only_prop(a->name))
           && !tags_renamed(a->name).some;
}

// native.rs:87-93
bool native_declared(struct lower_cx *cx, struct slice tag, const struct ast_attr *a) {
    return native_is_module_tag(tag) && !slice_is(a->name, "class") && !slice_is(a->name, "gesture")
           && !dataset_word(a->name).some && native_typed_declares_prop(cx, tag, a->name);
}

static bool native_addressed(const struct ast_attr *a) {
    return slice_equal(a->name, VIEW_ADDRESS);
}

// native.rs:98-130
struct ast_attr_list_ast_attr_list_pair_option native_split_declared(struct lower_lowerer *lower,
                                                                     struct slice tag,
                                                                     struct ast_attr_list attrs) {
    struct lower_cx *cx = &lower->cx;
    struct declared_view *view = slice_declared_view_map_get(cx->declared_views, tag);
    if (!view)
        return (struct ast_attr_list_ast_attr_list_pair_option){};
    // A literal id in the expanded view can still be a prop in a retained body.
    bool own = false;
    EACH (a, attrs)
        if (native_addressed(a))
            own = true;
    const struct ast_attr *mount = nullptr;
    EACH (a, attrs) {
        if (!own && slice_is(a->name, "id") && slice_starts(view->extension, TEXT("local/"))
            && (lower->components.active_def.some || a->value.kind == EXPR_STR)) {
            mount = a;
            break;
        }
    }
    if (!mount && !own) {
        bool declared_any = false;
        EACH (a, attrs) {
            if (native_declared(cx, tag, a)) {
                declared_any = true;
                break;
            }
        }
        if (!declared_any)
            return (struct ast_attr_list_ast_attr_list_pair_option){};
    }
    struct ast_attr_list props = {}, rest = {};
    EACH (a, attrs) {
        if (native_addressed(a) || native_declared(cx, tag, a))
            PUSH(&props, ast_attr_clone(a));
        else
            PUSH(&rest, ast_attr_clone(a));
    }
    // Keep the box id and send the same value through the native prop
    // channel so hosts can resolve committed view commands.
    if (mount) {
        struct ast_attr address = ast_attr_clone(mount);
        address.name = VIEW_ADDRESS;
        PUSH(&props, address);
    }
    return (struct ast_attr_list_ast_attr_list_pair_option){true, {props, rest}};
}

static bool native_control_row(enum generated_style_id row) {
    return row == GENERATED_STYLE_ID_APPEARANCE || row == GENERATED_STYLE_ID_ACCENT_COLOR
           || row == GENERATED_STYLE_ID_CARET_COLOR;
}

static bool native_text_row(enum generated_style_id row) {
    return generated_style_id_affects_text(row) || row == GENERATED_STYLE_ID_TEXT_COLOR
           || row == GENERATED_STYLE_ID_TEXT_DECORATION_LINE;
}

static bool native_any_row(struct generated_style_id_list rows, bool (*test)(enum generated_style_id row)) {
    EACH (row, rows)
        if (test(*row))
            return true;
    return false;
}

// native.rs:144-189
struct lower_error_option native_refused(struct lower_cx *cx, struct slice tag, const struct ast_attr *a) {
    if (!native_is_module_tag(tag) || native_leftover(tag, a) || native_declared(cx, tag, a))
        return (struct lower_error_option){};
    struct attr_target_option found = tags_attr(a->name);
    if (!found.some)
        return (struct lower_error_option){};
    const struct attr_target *target = &found.value;
    const char *what;
    if (target->kind == ATTR_TARGET_STYLES) {
        if (native_any_row(target->styles, native_control_row))
            what = "a form control's row";
        else if (native_any_row(target->styles, native_text_row))
            what = "a text row";
        else
            return (struct lower_error_option){};
    } else if (target->kind == ATTR_TARGET_HANDLER && !slice_list_has(NATIVE_MODULE_EVENTS, a->name)) {
        what = "an event the box hears and a module never sends "
               "(a module sends press, change, hover, focus, blur, key, submit, load and message)";
    } else if (target->kind == ATTR_TARGET_HANDLER || target->kind == ATTR_TARGET_FLEX) {
        return (struct lower_error_option){};
    } else if (slice_is(a->name, "hatch") || slice_list_has(BOX_PROPS, a->name)
               || slice_starts(a->name, TEXT("aria-"))) {
        return (struct lower_error_option){};
    } else if (slice_list_has(CONTROL_PROPS, a->name)) {
        what = "a form control's prop";
    } else {
        what = "another element's attribute";
    }
    return (struct lower_error_option){
        true,
        {TEXT("lower-native-attr"),
         format("`{}` on `{}` is {}, which a native module's box never uses; a known attribute binds to the "
                "box, not the module, so give the module prop another name",
                a->name, tag, what),
         a->span},
    };
}

static bool native_has_span(struct ast_attr_list attrs, struct syntax_span span) {
    EACH (a, attrs)
        if (syntax_span_equal(a->span, span))
            return true;
    return false;
}

// native.rs:195-208
struct lower_error native_name_the_fix(const struct ast_node *n, struct lower_error e) {
    if (n->kind != AST_NODE_ELEMENT)
        return e;
    if (native_is_module_tag(n->element.tag)
        && (slice_is(e.id, "lower-unknown-attr") || slice_is(e.id, "lower-attr-tag"))
        && native_has_span(n->element.attrs, e.span)) {
        e.message =
            format("{}; on `{}` a name Contract knows binds to the box, not the module, so give the module "
                   "prop another name",
                   e.message, n->element.tag);
    }
    return e;
}

// native.rs:254-259
struct slice_syntax_span_pair_list native_module_tags(const struct ast_file *file) {
    struct slice_syntax_span_pair_list out = {};
    EACH (c, file->components) {
        struct slice_syntax_span_pair_list part = native_module_tags_in(c->view);
        EXTEND(&out, part);
    }
    return out;
}

// native.rs:261-287
static void native_walk_module_tags(struct ast_node_list nodes, struct slice_syntax_span_pair_list *out) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_ELEMENT) {
            if (native_is_module_tag(n->element.tag))
                PUSH(out, ((struct slice_syntax_span_pair){n->element.tag, n->element.span}));
            native_walk_module_tags(n->element.children, out);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(n);
            EACH (child, lists)
                native_walk_module_tags(*child, out);
        }
    }
}

// native.rs:261-287
struct slice_syntax_span_pair_list native_module_tags_in(struct ast_node_list nodes) {
    struct slice_syntax_span_pair_list out = {};
    native_walk_module_tags(nodes, &out);
    return out;
}
