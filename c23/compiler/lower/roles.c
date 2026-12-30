// contract/lower/src/roles.rs
#include "lower.h"

static struct slice_option roles_native_role(struct slice tag, const struct tag *element);

struct roles_native_row {
    struct slice tag;
    struct slice role;
};

// The native role of each tag whose role does not depend on its node type.
static const struct roles_native_row ROLES_NATIVE_ROWS[] = {
    {TEXT("tr"), TEXT("row")},          {TEXT("td"), TEXT("cell")},
    {TEXT("th"), TEXT("columnheader")}, {TEXT("image"), TEXT("img")},
    {TEXT("svg"), TEXT("img")},         {TEXT("hr"), TEXT("separator")},
    {TEXT("nav"), TEXT("navigation")},  {TEXT("aside"), TEXT("complementary")},
    {TEXT("header"), TEXT("banner")},   {TEXT("footer"), TEXT("contentinfo")},
    {TEXT("section"), TEXT("region")},  {TEXT("thead"), TEXT("rowgroup")},
    {TEXT("tbody"), TEXT("rowgroup")},  {TEXT("tfoot"), TEXT("rowgroup")},
    {TEXT("em"), TEXT("emphasis")},     {TEXT("dt"), TEXT("term")},
    {TEXT("dd"), TEXT("definition")},
};

static const struct slice ABSTRACT_ROLES[] = {
    TEXT("command"), TEXT("composite"),   TEXT("input"),  TEXT("landmark"),  TEXT("range"),  TEXT("roletype"),
    TEXT("section"), TEXT("sectionhead"), TEXT("select"), TEXT("structure"), TEXT("widget"), TEXT("window"),
};

// roles.rs:8-16
bool roles_literals_lower_error(const struct expr *value,
                                bool (*visit)(void *context, struct slice_option, struct syntax_span,
                                              struct lower_error *error),
                                void *context, struct lower_error *error) {
    struct expr_ref_list arms = lower_roles_results(value);
    EACH (arm, arms) {
        const struct expr *leaf = *arm;
        if (leaf->kind == EXPR_STR) {
            if (!visit(context, (struct slice_option){true, leaf->str.text}, leaf->str.span, error))
                return false;
        } else if (!visit(context, (struct slice_option){}, expr_span(leaf), error)) {
            return false;
        }
    }
    return true;
}

// roles.rs:8-16
bool roles_literals_slice_option(const struct expr *value,
                                 bool (*visit)(void *context, struct slice_option, struct syntax_span,
                                               struct slice_option *error),
                                 void *context, struct slice_option *error) {
    struct expr_ref_list arms = lower_roles_results(value);
    EACH (arm, arms) {
        const struct expr *leaf = *arm;
        if (leaf->kind == EXPR_STR) {
            if (!visit(context, (struct slice_option){true, leaf->str.text}, leaf->str.span, error))
                return false;
        } else if (!visit(context, (struct slice_option){}, expr_span(leaf), error)) {
            return false;
        }
    }
    return true;
}

// roles.rs:8-16
bool roles_literals_unit(const struct expr *value,
                         bool (*visit)(void *context, struct slice_option, struct syntax_span),
                         void *context) {
    struct expr_ref_list arms = lower_roles_results(value);
    EACH (arm, arms) {
        const struct expr *leaf = *arm;
        if (leaf->kind == EXPR_STR) {
            if (!visit(context, (struct slice_option){true, leaf->str.text}, leaf->str.span))
                return false;
        } else if (!visit(context, (struct slice_option){}, expr_span(leaf))) {
            return false;
        }
    }
    return true;
}

// roles.rs:18-43
struct expr_ref_list lower_roles_results(const struct expr *value) {
    struct expr_ref_list out = {};
    struct expr_ref_list pending = {};
    PUSH(&pending, value);
    const struct expr **top;
    while ((top = POP(&pending))) {
        const struct expr *arm = *top;
        switch (arm->kind) {
        case EXPR_TERNARY:
            PUSH(&pending, arm->ternary.no);
            PUSH(&pending, arm->ternary.yes);
            break;
        case EXPR_MATCH:
            PUSH(&pending, arm->match.none);
            PUSH(&pending, arm->match.some);
            break;
        case EXPR_ENUM_MATCH:
            EACH_BACK (match_arm, arm->enum_match.arms)
                PUSH(&pending, &match_arm->body);
            break;
        case EXPR_LET:
            PUSH(&pending, arm->let.body);
            break;
        case EXPR_SOME:
            PUSH(&pending, arm->some.value);
            break;
        case EXPR_TYPED:
            PUSH(&pending, arm->typed.value);
            break;
        default:
            PUSH(&out, arm);
            break;
        }
    }
    return out;
}

// roles.rs:48-55
struct slice_option roles_applied(struct slice written) {
    struct slice_list tokens = slice_split_ascii_whitespace(written);
    EACH (token, tokens) {
        EACH (role, ARIA_ROLES) {
            if (slice_equal_ignore_case(*role, *token))
                return (struct slice_option){true, *role};
        }
    }
    return (struct slice_option){};
}

// roles.rs:57-88
static struct slice_option roles_native_role(struct slice tag, const struct tag *element) {
    EACH (fixed, element->fixed_props) {
        if (fixed->first == GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            return (struct slice_option){true, fixed->second};
    }
    if (slice_in(tag, "input", "textarea") && element->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
        return (struct slice_option){true, TEXT("textbox")};
    for (size_t i = 0; i < sizeof ROLES_NATIVE_ROWS / sizeof ROLES_NATIVE_ROWS[0]; i++) {
        if (slice_equal(tag, ROLES_NATIVE_ROWS[i].tag))
            return (struct slice_option){true, ROLES_NATIVE_ROWS[i].role};
    }
    EACH (fixed, element->fixed_props) {
        if (fixed->first == GENERATED_PROP_ID_SEMANTIC_TAG && slice_list_has(ARIA_ROLES, fixed->second))
            return (struct slice_option){true, fixed->second};
    }
    return (struct slice_option){};
}

// The attribute's roles (empty: any role), or none when the attribute is not checked.
static struct slice_option roles_attr_allowed(struct slice name) {
    if (slice_is(name, "aria-multiselectable"))
        return (struct slice_option){true, TEXT("listbox tree grid treegrid tablist")};
    if (slice_is(name, "aria-readonly"))
        return (struct slice_option){true,
                                     TEXT("checkbox columnheader combobox grid gridcell listbox radiogroup "
                                          "rowheader searchbox slider spinbutton switch textbox treegrid")};
    if (slice_is(name, "aria-posinset") || slice_is(name, "aria-setsize"))
        return (struct slice_option){true, TEXT("article comment listitem menuitem menuitemcheckbox "
                                                "menuitemradio option radio row tab treeitem")};
    if (slice_is(name, "aria-rowcount") || slice_is(name, "aria-colcount"))
        return (struct slice_option){true, TEXT("table grid treegrid")};
    if (slice_is(name, "aria-rowindex") || slice_is(name, "aria-colindex"))
        return (struct slice_option){true, TEXT("row cell gridcell columnheader rowheader")};
    if (slice_is(name, "aria-roledescription"))
        return (struct slice_option){true, TEXT("")};
    return (struct slice_option){};
}

static bool roles_date_input(struct slice tag, struct ast_attr_list attrs) {
    struct slice_option control = controls_input_control(tag, attrs);
    return control.some && slice_in(control.value, "date", "time", "datetime-local");
}

static bool roles_accepts(struct slice allowed, struct slice role) {
    return allowed.length == 0 || slice_list_has(slice_split_ascii_whitespace(allowed), role);
}

// roles.rs:90-133
bool roles_check_widgets(struct slice tag, const struct tag *element, struct ast_attr_list attrs,
                         struct lower_error *error) {
    EACH (attr, attrs) {
        if (slice_is(attr->name, "aria-readonly")
            && (element->node_type == GENERATED_NODE_TYPE_TEXT_INPUT || roles_date_input(tag, attrs))) {
            *error = (struct lower_error){TEXT("lower-attr-tag"),
                                          format("Use `readonly` on `{}` in place of `aria-readonly`.", tag),
                                          attr->span};
            return false;
        }
        struct slice_option allowed_option = roles_attr_allowed(attr->name);
        if (!allowed_option.some)
            continue;
        struct slice allowed = allowed_option.value;
        struct slice_option native = roles_native_role(tag, element);
        const struct ast_attr *role_attr = nullptr;
        EACH_BACK (candidate, attrs) {
            if (slice_is(candidate->name, "role")) {
                role_attr = candidate;
                break;
            }
        }
        bool valid = false;
        if (role_attr) {
            struct expr_ref_list arms = lower_roles_results(&role_attr->value);
            EACH (arm, arms) {
                const struct expr *leaf = *arm;
                if (leaf->kind != EXPR_STR) {
                    valid = true;
                    break;
                }
                struct slice_option role = roles_applied(leaf->str.text);
                if (!role.some)
                    role = native;
                if (role.some && roles_accepts(allowed, role.value)) {
                    valid = true;
                    break;
                }
            }
        } else {
            valid = native.some && roles_accepts(allowed, native.value);
        }
        if (!valid) {
            struct slice remedy =
                allowed.length == 0
                    ? TEXT("give the element a role, such as `role=\"group\"`, or use an element with a "
                           "native role")
                    : format("use one of the roles {}", slice_replace(allowed, TEXT(" "), TEXT(", ")));
            *error = (struct lower_error){TEXT("lower-attr-tag"), format("For `{}`, {}.", attr->name, remedy),
                                          attr->span};
            return false;
        }
    }
    return true;
}

// roles.rs:135-171
bool roles_widget_value(enum generated_prop_id prop, const struct expr *value, const struct types_ty *ty,
                        const struct types_ty **out, struct lower_error *error) {
    const struct widget_aria *attr = generated_prop_id_widget_aria(prop);
    if (!attr) {
        *out = ty;
        return true;
    }
    struct expr_ref_list literals = lower_roles_results(value);
    EACH (literal, literals) {
        const struct expr *leaf = *literal;
        struct f64_option n = values_numeric_literal(leaf);
        if (attr->min.some && n.some && !widget_aria_accepts_number(attr, n.value)) {
            *error = (struct lower_error){
                TEXT("lower-attr-value"),
                format("`{}` takes a whole number from {} to {}.", attr->name, attr->min.value, INT32_MAX),
                expr_span(leaf)};
            return false;
        }
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_ROLE_DESCRIPTION && leaf->kind == EXPR_STR
            && slice_trim(leaf->str.text).length == 0) {
            *error = (struct lower_error){TEXT("lower-attr-value"),
                                          TEXT("`aria-roledescription` takes a nonempty string."),
                                          expr_span(leaf)};
            return false;
        }
    }
    *out = ty->kind == TYPES_TY_OPTION ? ty->option : ty;
    return true;
}

static bool roles_is_abstract(struct slice word) {
    for (size_t i = 0; i < sizeof ABSTRACT_ROLES / sizeof ABSTRACT_ROLES[0]; i++) {
        if (slice_equal_ignore_case(ABSTRACT_ROLES[i], word))
            return true;
    }
    return false;
}

static bool roles_admits(void *, struct slice word) {
    return slice_list_has(ARIA_ROLES, word);
}

static bool roles_check_visit(void *, struct slice_option text, struct syntax_span span,
                              struct lower_error *error) {
    if (!text.some)
        return true;
    // An empty role is no role, as in HTML: one arm of a computed role.
    if (slice_trim(text.value).length == 0 || roles_applied(text.value).some)
        return true;
    struct slice_list words = slice_split_ascii_whitespace(text.value);
    EACH (word, words) {
        if (roles_is_abstract(*word)) {
            *error = (struct lower_error){
                TEXT("lower-unknown-role"),
                format(
                    "`role=\"{}\"`: `{}` is an abstract role; ARIA forbids authors to write an abstract role",
                    text.value, *word),
                span};
            return false;
        }
    }
    struct slice lower = slice_ascii_lower(text.value);
    struct slice_option similar =
        spelling_similar_in(slice_split_ascii_whitespace(lower), roles_admits, nullptr);
    struct slice hint = similar.some ? format("; did you mean `{}`?", similar.value) : (struct slice){};
    *error =
        (struct lower_error){TEXT("lower-unknown-role"),
                             format("`role=\"{}\"` has no concrete ARIA role{}", text.value, hint), span};
    return false;
}

// roles.rs:173-212
bool roles_check(const struct expr *value, struct lower_error *error) {
    return roles_literals_lower_error(value, roles_check_visit, nullptr, error);
}
