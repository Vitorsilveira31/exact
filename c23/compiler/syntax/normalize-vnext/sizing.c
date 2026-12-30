// contract/syntax/src/normalize_vnext/sizing.rs
#include "../syntax.h"

#define SIZING TEXT("sizing")
static const struct slice_bool_pair PROPERTIES_1[] = {
    {TEXT("width"), true},        {TEXT("height"), true},      {TEXT("min-width"), true},
    {TEXT("min-height"), true},   {TEXT("max-width"), true},   {TEXT("max-height"), true},
    {TEXT("aspect-ratio"), true}, {TEXT("flex-grow"), true},   {TEXT("flex-shrink"), true},
    {TEXT("flex-basis"), true},   {TEXT("align-self"), false}, {TEXT("grid-column"), false},
    {TEXT("grid-row"), false},
};
static const struct slice_bool_pair_list PROPERTIES = {(void *)PROPERTIES_1, 13, 0};

static struct slice_style_decl_map sizing_longhand_styles(struct slice_style_decl_map styles);
static struct size_list sizing_callers_first(struct ast_component_list components);
static bool sizing_check_place(struct ast_node_list *view, struct slice component,
                               const struct syntax_ast_param *prop, struct syntax_error *error);

// sizing.rs:179
static bool sizing_is_property(struct slice name) {
    EACH (property, PROPERTIES)
        if (slice_equal(property->first, name))
            return true;
    return false;
}

// sizing.rs:347
static bool sizing_has_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return true;
    return false;
}

// sizing.rs:158
static void sizing_visit_nothing(void *context, struct slice name, const struct ast_node *node) {
    (void)context;
    (void)name;
    (void)node;
}

// sizing.rs:167
static struct slice_sizing_calls_map sizing_no_calls(struct slice_syntax_span_map props) {
    struct slice_sizing_calls_map out = {};
    EACH (entry, props)
        slice_sizing_calls_map_put(&out, entry->key, (struct sizing_calls){});
    return out;
}

// sizing.rs:280-298
static void sizing_visit_callers(size_t at, struct ast_component_list components,
                                 struct slice_size_map indices, struct bool_list *seen,
                                 struct size_list *out) {
    if (REPLACE(&seen->at[at], true))
        return;
    EACH (node, ast_node_walk(components.at[at].view)) {
        if ((*node)->kind == AST_NODE_USE) {
            const size_t *used = slice_size_map_get(indices, (*node)->use.name);
            if (used)
                sizing_visit_callers(*used, components, indices, seen, out);
        }
    }
    PUSH(out, at);
}

// sizing.rs:63-65
struct slice sizing_choice_prop(struct slice property) {
    return format("{}{}", SIZING_CHOICE, property);
}

// sizing.rs:68-73
const struct expr *sizing_unsized_value(const struct expr *value) {
    if (sizing_is_choice(value))
        return sizing_unsized_value(value->ternary.yes);
    return value;
}

// sizing.rs:76-82
bool sizing_is_choice(const struct expr *value) {
    if (value->kind != EXPR_TERNARY)
        return false;
    const struct expr *below = value->ternary.condition;
    return below->kind == EXPR_BINARY && below->binary.op == BIN_OP_LT
           && below->binary.left->kind == EXPR_IDENT
           && slice_starts(below->binary.left->ident.name, SIZING_CHOICE);
}

// sizing.rs:84-86
struct slice sizing_computed_prop(struct slice property) {
    return format("{}{}", COMPUTED_SIZE, property);
}

// sizing.rs:89-91
bool sizing_is_number(struct slice prop) {
    return slice_starts(prop, SIZING_CHOICE) || slice_starts(prop, COMPUTED_SIZE);
}

// sizing.rs:96-98
bool sizing_is_unset(const struct expr *value) {
    return value->kind == EXPR_IDENT && slice_equal(value->ident.name, UNSET);
}

// sizing.rs:101-109
struct ast_attr_list sizing_unset_rows(struct syntax_span span) {
    struct ast_attr_list rows = {};
    EACH (property, PROPERTIES)
        PUSH(&rows, (struct ast_attr){property->first, {EXPR_IDENT, .ident = {UNSET, span}}, span, true});
    return rows;
}

// sizing.rs:111-115
bool sizing_is_sizing(const struct syntax_ast_param *prop) {
    if (!slice_equal(prop->name, STYLE) || !prop->ty.some || prop->ty.value.kind != TYPE_EXPR_OPTION)
        return false;
    const struct type_expr *inner = prop->ty.value.option.item;
    return inner->kind == TYPE_EXPR_NAMED && slice_equal(inner->named.name, SIZING);
}

// sizing.rs:119-127
struct ast_component_ref_list sizing_sized_components(const struct ast_file *file) {
    struct ast_component_ref_list out = {};
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    bool own = false;
    EACH (shape, file->shapes)
        own |= slice_equal(shape->name, SIZING);
    EACH (decl, file->enums)
        own |= slice_equal(decl->name, SIZING);
    if (vnext)
        EACH (vocab, vnext->enum_vocabs)
            own |= slice_equal(vocab->key, SIZING);
    EACH (use, file->uses)
        EACH (name, use->names)
            own |= slice_equal(use_name_local(name), SIZING);
    if (own)
        return out;
    EACH (component, file->components) {
        EACH (prop, component->props)
            if (sizing_is_sizing(prop)) {
                PUSH(&out, component);
                break;
            }
    }
    return out;
}

// sizing.rs:131-147
bool sizing_check_style_name(struct ast_file_ref_list files, struct syntax_error *error) {
    const struct ast_component *sized = nullptr;
    EACH (file, files) {
        struct ast_component_ref_list found = sizing_sized_components(*file);
        if (found.count) {
            sized = found.at[0];
            break;
        }
    }
    if (!sized)
        return true;
    EACH (file, files)
        EACH (style, (*file)->styles)
            if (slice_equal(style->name, STYLE)) {
                *error = (struct syntax_error){
                    TEXT("syntax-sizing-name"),
                    format("`{}` takes `style: sizing?`, so `style=[style]` is the size that a call passes: "
                           "give this "
                           "style another name",
                           sized->name),
                    style->span,
                };
                return false;
            }
    return true;
}

// sizing.rs:150-247
bool sizing_apply(struct ast_file *file, struct slice_style_decl_map styles, struct syntax_error *error) {
    TRY(sizing_check_style_name(LIST_OF(struct ast_file_ref_list, file), error));
    struct slice_syntax_span_map props = {};
    EACH (component, sizing_sized_components(file)) {
        EACH (prop, (*component)->props)
            if (sizing_is_sizing(prop)) {
                slice_syntax_span_map_put(&props, (*component)->name, prop->span);
                break;
            }
    }
    if (!props.count)
        return true;
    struct slice_set app = normalize_vnext_reached(file, sizing_visit_nothing, nullptr);
    // A preview compiles as an app of its own, from the components as they are written.
    struct preview_decl_list previews = preview_decl_list_clone(ast_file_previews(file));
    struct unsized *written = nullptr;
    if (previews.count) {
        struct unsized as_written = {ast_component_list_clone(file->components), previews};
        written = BOX(as_written);
    }
    // The sizes outside what the app draws are checked and add nothing to it.
    struct slice_sizing_calls_map sized = sizing_no_calls(props);
    struct slice_sizing_calls_map aside = sizing_no_calls(props);
    name_spans_vnext_mut(&file->names)->sized = props;
    name_spans_vnext_mut(&file->names)->unsized_app = written;
    struct slice_style_decl_map declared = styles;
    styles = sizing_longhand_styles(styles);
    // The place of a style reads only the sizes under it.
    struct slice_style_decl_map sizes = slice_style_decl_map_clone(styles);
    EACH (entry, sizes)
        RETAIN(row, &entry->value.attrs, sizing_is_property(row->name));
    struct v_next_syntax *vnext = file->names.vnext;
    if (vnext) {
        EACH (preview, vnext->previews) {
            TRY(sizing_style_calls(&preview->body, &aside, styles, error));
            TRY(sizing_drop_numbers(&preview->body, error));
        }
    }
    struct size_list order = sizing_callers_first(file->components);
    EACH (index, order) {
        struct ast_node_list view = TAKE(&file->components.at[*index].view);
        struct slice name = file->components.at[*index].name;
        bool drawn = slice_set_has(app, name);
        struct slice_sizing_calls_map *here = drawn ? &sized : &aside;
        struct sizing_calls calls = {};
        if (slice_sizing_calls_map_remove(here, name, &calls)) {
            struct ast_component *component = &file->components.at[*index];
            size_t at = 0;
            while (at < component->props.count && !sizing_is_sizing(&component->props.at[at]))
                at++;
            if (at == component->props.count)
                UNREACHABLE("a sized component's prop");
            struct syntax_ast_param prop = component->props.at[at];
            REMOVE(&component->props, at, 1);
            if (component->binding) {
                struct binding_pair *pair = component->binding;
                if (pair->value == at || pair->edit == at) {
                    *error = (struct syntax_error){
                        TEXT("syntax-expected"),
                        TEXT("`bind` cannot name `style: sizing?`, which holds no value and is no action"),
                        pair->span,
                    };
                    return false;
                }
                // The pair counts the props that are left.
                if (pair->value > at)
                    pair->value--;
                if (pair->edit > at)
                    pair->edit--;
            }
            const struct expr *default_value = ast_file_prop_default(file, name, STYLE);
            struct slice shown = ast_component_declared_name(component);
            if (default_value) {
                *error = (struct syntax_error){
                    TEXT("syntax-sizing-default"),
                    format("`style: sizing?` takes no default: write the sizes of `{}` on its outer element, "
                           "before "
                           "`style`",
                           shown),
                    expr_span(default_value),
                };
                return false;
            }
            TRY(sizing_check_place(&view, shown, &prop, error));
            struct sizing_site site = {
                .styles = styles,
                .declared = declared,
                .sizes = sizes,
                .sized = here,
            };
            struct slice_list numbers = {};
            TRY(sizing_site_place(&site, &view, &calls, &numbers, error));
            struct slice_slice_pair_expr_map *defaults = &name_spans_vnext_mut(&file->names)->prop_defaults;
            EACH (number, numbers) {
                struct slice_slice_pair key = {name, *number};
                slice_slice_pair_expr_map_put(defaults, key,
                                              (struct expr){EXPR_NUMBER, .number = {0.0, prop.span}});
                struct syntax_ast_param param = {
                    *number,
                    {true, {TYPE_EXPR_NAMED, .named = {TEXT("number"), prop.span}}},
                    prop.span,
                };
                PUSH(&component->props, param);
            }
        }
        TRY(sizing_style_calls(&view, here, styles, error));
        if (!drawn)
            TRY(sizing_drop_numbers(&view, error));
        file->components.at[*index].view = view;
    }
    return true;
}

// sizing.rs:251-276
// The styles with each `flex` written as its longhands, so that a call's `flex` and the
// component's `flex-grow` meet under one name.
static struct slice_style_decl_map sizing_longhand_styles(struct slice_style_decl_map styles) {
    styles = slice_style_decl_map_clone(styles);
    EACH (entry, styles) {
        struct ast_attr_list rows = {};
        struct ast_attr_list attrs = TAKE(&entry->value.attrs);
        EACH (row, attrs) {
            struct expr values[3] = {};
            struct syntax_span malformed = {};
            bool flex = slice_is(row->name, "flex");
            for (size_t i = 0; flex && i < 3; i++)
                flex = flex_component(&row->value, i, &values[i], &malformed);
            if (!flex) {
                rows = normalize_vnext_merge_attrs(rows, LIST_OF(struct ast_attr_list, *row));
                continue;
            }
            for (size_t i = 0; i < 3; i++) {
                struct ast_attr longhand = *row;
                longhand.name = FLEX_LONGHANDS.at[i];
                longhand.value = values[i];
                rows = normalize_vnext_merge_attrs(rows, LIST_OF(struct ast_attr_list, longhand));
            }
        }
        entry->value.attrs = rows;
    }
    return styles;
}

// sizing.rs:279-311
// The components, each after every component that uses it.
static struct size_list sizing_callers_first(struct ast_component_list components) {
    struct slice_size_map indices = {};
    for (uint32_t i = 0; i < components.count; i++)
        slice_size_map_put(&indices, components.at[i].name, i);
    struct bool_list seen = {};
    for (uint32_t i = 0; i < components.count; i++)
        PUSH(&seen, false);
    struct size_list out = {};
    for (size_t at = 0; at < components.count; at++)
        sizing_visit_callers(at, components, indices, &seen, &out);
    REVERSE(&out);
    return out;
}

// sizing.rs:313-318
struct expr_list sizing_items(const struct expr *list) {
    if (list->kind == EXPR_LIST)
        return list->list.items;
    return LIST_OF(struct expr_list, *list);
}

// sizing.rs:320-322
bool sizing_is_style(const struct expr *item) {
    return item->kind == EXPR_IDENT && slice_equal(item->ident.name, STYLE);
}

// sizing.rs:325-327
bool sizing_places(const struct ast_attr *attr) {
    if (!normalize_vnext_is_style_list(attr))
        return false;
    EACH (e, expr_walk(&attr->value))
        if (sizing_is_style(*e))
            return true;
    return false;
}

// sizing.rs:336-343
struct outer_ast_attr_list_mut_pair_option sizing_outer(struct ast_node_list *view) {
    if (view->count != 1)
        return (struct outer_ast_attr_list_mut_pair_option){};
    struct ast_node *node = &view->at[0];
    switch (node->kind) {
    case AST_NODE_LET:
        return sizing_outer(&node->let.body);
    case AST_NODE_WITH_STYLE:
        return sizing_outer(&node->with_style.body);
    case AST_NODE_ELEMENT:
        return (struct outer_ast_attr_list_mut_pair_option){
            true,
            {{OUTER_ELEMENT, .element = node->element.tag}, &node->element.attrs},
        };
    case AST_NODE_USE:
        return (struct outer_ast_attr_list_mut_pair_option){
            true,
            {{OUTER_CALL, .call = node->use.name}, &node->use.args},
        };
    default:
        return (struct outer_ast_attr_list_mut_pair_option){};
    }
}

// sizing.rs:346-360
struct ast_attr_list sizing_tag_sizes(struct slice tag, struct ast_attr_list attrs, struct syntax_span span) {
    struct slice_option control = controls_input_control(tag, attrs);
    struct slice name = {};
    if (control.some && slice_is(control.value, "select"))
        name = TEXT("max-width");
    else if (control.some && slice_is(control.value, "range") && !controls_stepper(attrs))
        name = TEXT("width");
    else if (slice_is(tag, "progress")
             && (sizing_has_attr(attrs, TEXT("value")) || sizing_has_attr(attrs, TEXT("start"))))
        name = TEXT("width");
    else
        return (struct ast_attr_list){};
    struct ast_attr size = {name, {EXPR_STR, .str = {TEXT("100%"), span}}, span, true};
    return LIST_OF(struct ast_attr_list, size);
}

// sizing.rs:362-393
static bool sizing_check_place(struct ast_node_list *view, struct slice component,
                               const struct syntax_ast_param *prop, struct syntax_error *error) {
    size_t placed = 0;
    struct syntax_span place = {};
    EACH (node, ast_node_walk(*view)) {
        struct ast_attr_list attrs = {};
        if ((*node)->kind == AST_NODE_ELEMENT)
            attrs = (*node)->element.attrs;
        else if ((*node)->kind == AST_NODE_USE)
            attrs = (*node)->use.args;
        EACH (attr, attrs)
            if (sizing_places(attr)) {
                if (!placed)
                    place = attr->span;
                placed++;
            }
    }
    if (!placed) {
        *error = (struct syntax_error){
            TEXT("syntax-sizing-place"),
            format("`{}` takes `style: sizing?` and places it nowhere: write `style=[style]` on its outer "
                   "element",
                   component),
            prop->span,
        };
        return false;
    }
    bool on_outer = false;
    struct outer_ast_attr_list_mut_pair_option found = sizing_outer(view);
    if (found.some) {
        EACH (attr, *found.value.second)
            if (sizing_places(attr)) {
                size_t styles = 0;
                EACH (item, sizing_items(&attr->value))
                    if (sizing_is_style(item))
                        styles++;
                on_outer = styles == 1;
                break;
            }
    }
    if (placed == 1 && on_outer)
        return true;
    *error = (struct syntax_error){
        TEXT("syntax-sizing-place"),
        format("`style` sizes `{}` for its caller, so it goes once, as an item of its own, on the one outer "
               "element: "
               "`style=[style]`. Put one element around a view that starts with several nodes, an `if` or a "
               "loop",
               component),
        place,
    };
    return false;
}
