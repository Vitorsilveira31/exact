// contract/lower/src/collection.rs
#include "lower.h"

static struct slice_expr_expr_triple_option collection_section_grip(struct ast_attr_list attrs,
                                                                    struct ast_node_list *sections);
static bool lower_lowerer_window_margin_text(struct lower_lowerer *self, struct slice text,
                                             struct slice *error);

// A section's element with the name `name`, whose attributes are `allowed` (and `testId`) and whose
// content is what the name asks for. Its attributes and children are returned.
static bool grip_part(struct ast_node *node, const char *name, struct slice_list allowed,
                      struct ast_attr_list **attrs, struct ast_node_list *children) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, name))
        return false;
    struct slice tag = node->element.tag;
    struct expr_list args = node->element.positional;
    bool content;
    if ((slice_is(tag, "text") || slice_is(tag, "strong")) && args.count == 1)
        content = true;
    else if (slice_is(tag, "image") && args.count == 1 && args.at[0].kind == EXPR_STR)
        content = slice_equal(args.at[0].str.text, TEXT("symbol:reorder"));
    else if (slice_is(tag, "image") || slice_is(tag, "text"))
        content = false;
    else
        content = args.count == 0;
    if (!content)
        return false;
    EACH (a, node->element.attrs) {
        if (!slice_equal(a->name, TEXT("testId")) && !slice_list_has(allowed, a->name))
            return false;
    }
    *attrs = &node->element.attrs;
    *children = node->element.children;
    return true;
}

static bool grip_text(struct ast_node *node) {
    struct ast_attr_list *attrs = nullptr;
    struct ast_node_list children = {};
    return grip_part(node, "text", (struct slice_list){}, &attrs, &children) && children.count == 0;
}

static bool grip_header(struct ast_node *node) {
    struct ast_attr_list *attrs = nullptr;
    struct ast_node_list children = {};
    if (!grip_part(node, "header", (struct slice_list){}, &attrs, &children) || children.count != 1)
        return false;
    struct ast_node *title = children.at;
    struct ast_node_list strong = {};
    return grip_text(title)
           || (grip_part(title, "strong", (struct slice_list){}, &attrs, &strong) && strong.count == 0);
}

static struct f64_option grip_size(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *a = collection_literal(attrs, name);
    if (!a || a->value.kind != EXPR_NUMBER || !isfinite(a->value.number.value))
        return (struct f64_option){};
    return (struct f64_option){true, a->value.number.value};
}

static struct slice_option grip_string(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *a = collection_literal(attrs, name);
    return a ? collection_string(a) : (struct slice_option){};
}

static bool grip_grouped(struct ast_attr_list attrs) {
    struct slice_option style = {};
    struct lower_error ignored = {};
    return grouped_style(TEXT("list"), attrs, &style, &ignored) && style.some
           && (slice_is(style.value, "grouped") || slice_is(style.value, "inset-grouped"));
}

static struct ast_attr grip_implied(struct slice name, struct expr value, struct syntax_span span) {
    return (struct ast_attr){name, value, span, IMPLIED};
}

// collection.rs:381-536
// Match the expanded list before the grouped sheet inserts card columns (LLP 1215.004 D3).
// Returns the loop's item name, its list and its key.
static struct slice_expr_expr_triple_option collection_section_grip(struct ast_attr_list attrs,
                                                                    struct ast_node_list *sections) {
    const struct ast_attr *id_attr = collection_literal(attrs, TEXT("id"));
    struct slice_option id = id_attr ? collection_string(id_attr) : (struct slice_option){};
    struct f64_option height = grip_size(attrs, TEXT("height"));
    if (!id.some || slice_trim(id.value).length == 0 || !height.some || height.value < 44.
        || !grip_grouped(attrs))
        return (struct slice_expr_expr_triple_option){};
    EACH (a, attrs) {
        if (a->written
            && !slice_in(a->name, "id", "listStyle", "height", "testId", "reorderdrop", "cardInset"))
            return (struct slice_expr_expr_triple_option){};
    }
    struct ast_node *keyed = nullptr;
    EACH (section, *sections) {
        struct ast_attr_list *section_attrs = nullptr;
        struct ast_node_list rows = {};
        if (!grip_part(section, "section", (struct slice_list){}, &section_attrs, &rows))
            return (struct slice_expr_expr_triple_option){};
        if (rows.count && grip_header(rows.at))
            rows = SUBLIST(rows, 1, rows.count);
        if (!rows.count)
            return (struct slice_expr_expr_triple_option){};
        EACH (row, rows) {
            if (collection_stays(row))
                continue;
            if (row->kind != AST_NODE_EACH)
                return (struct slice_expr_expr_triple_option){};
            const struct expr *item = &row->each.key;
            if (item->kind == EXPR_MEMBER)
                item = item->member.base;
            if (item->kind != EXPR_IDENT || !slice_equal(item->ident.name, row->each.var) || keyed)
                return (struct slice_expr_expr_triple_option){};
            keyed = row;
        }
    }
    if (!keyed)
        return (struct slice_expr_expr_triple_option){};
    struct ast_node_list body = keyed->each.body;
    if (body.count != 1)
        return (struct slice_expr_expr_triple_option){};
    struct ast_node *row = body.at;
    struct ast_attr_list *row_attrs = nullptr;
    struct ast_node_list row_children = {};
    if (!grip_part(row, "row", LIST_OF(struct slice_list, TEXT("height")), &row_attrs, &row_children)
        || row_children.count != 2)
        return (struct slice_expr_expr_triple_option){};
    struct ast_node *grip = row_children.at;
    struct ast_node *title = row_children.at + 1;
    struct f64_option row_height = grip_size(*row_attrs, TEXT("height"));
    if (!row_height.some || row_height.value < 44. || !grip_text(title))
        return (struct slice_expr_expr_triple_option){};

    const struct syntax_span span = ast_node_span(grip);
    struct ast_attr_list *box_attrs = nullptr;
    struct ast_node_list box_children = {};
    if (!grip_part(grip, "box",
                   LIST_OF(struct slice_list, TEXT("reorderFor"), TEXT("width"), TEXT("height"),
                           TEXT("touch-action"), TEXT("aria-label"), TEXT("aria-disabled")),
                   &box_attrs, &box_children))
        return (struct slice_expr_expr_triple_option){};
    struct slice_option reorder_for = grip_string(*box_attrs, TEXT("reorderFor"));
    struct slice_option touch = grip_string(*box_attrs, TEXT("touch-action"));
    struct f64_option width = grip_size(*box_attrs, TEXT("width"));
    struct f64_option box_height = grip_size(*box_attrs, TEXT("height"));
    if (!reorder_for.some || !slice_equal(reorder_for.value, id.value) || !touch.some
        || !slice_equal(touch.value, TEXT("none")) || !width.some || width.value != 44. || !box_height.some
        || box_height.value != 44.)
        return (struct slice_expr_expr_triple_option){};
    if (box_children.count == 1) {
        struct ast_attr_list *dims = nullptr;
        struct ast_node_list dims_children = {};
        if (!grip_part(box_children.at, "image",
                       LIST_OF(struct slice_list, TEXT("width"), TEXT("height"), TEXT("alt")), &dims,
                       &dims_children)
            || dims_children.count != 0)
            return (struct slice_expr_expr_triple_option){};
        struct f64_option dim_width = grip_size(*dims, TEXT("width"));
        struct f64_option dim_height = grip_size(*dims, TEXT("height"));
        if (!dim_width.some || dim_width.value != 18. || !dim_height.some || dim_height.value != 18.)
            return (struct slice_expr_expr_triple_option){};
    } else if (box_children.count != 0) {
        return (struct slice_expr_expr_triple_option){};
    }
    PUSH(box_attrs, grip_implied(TEXT("role"), (struct expr){EXPR_STR, .str = {TEXT("button"), span}}, span));
    PUSH(box_attrs,
         grip_implied(TEXT("flex-shrink"), (struct expr){EXPR_NUMBER, .number = {0., span}}, span));

    struct template_part_list by_key = {};
    PUSH(&by_key, ((struct template_part){TEMPLATE_PART_TEXT, .text = TEXT("Reorder ")}));
    PUSH(&by_key, ((struct template_part){TEMPLATE_PART_EXPR, .expr = expr_clone(&keyed->each.key)}));
    struct expr by_key_expr = {.kind = EXPR_TEMPLATE, .template = {by_key, span}};

    struct ast_attr *aria = nullptr;
    EACH (a, *box_attrs) {
        if (!aria && slice_equal(a->name, TEXT("aria-label")))
            aria = a;
    }
    if (aria) {
        struct expr_list args = LIST_OF(struct expr_list, expr_clone(&aria->value), by_key_expr);
        aria->value = (struct expr){.kind = EXPR_CALL, .call = {GRIP_NAME, args, aria->span}};
    } else {
        PUSH(box_attrs, grip_implied(TEXT("aria-label"), by_key_expr, span));
    }
    return (struct slice_expr_expr_triple_option){
        true, {keyed->each.var, expr_clone(&keyed->each.list), expr_clone(&keyed->each.key)}};
}

// collection.rs:539-582
bool lower_lowerer_reorder_sections(struct lower_lowerer *self, struct ast_attr_list attrs,
                                    struct ast_node_list children, const struct types_scope *scope,
                                    struct ast_node_list_option *out, struct lower_error *error) {
    const struct ast_attr *drop_attr = collection_literal(attrs, TEXT("reorderdrop"));
    if (!drop_attr) {
        *out = (struct ast_node_list_option){};
        return true;
    }
    struct ast_node_list sections = ast_node_list_clone(children);
    const struct types_shapes *shapes = &self->types->shapes;
    struct slice_expr_expr_triple_option grip = collection_section_grip(attrs, &sections);
    struct types_ty key = {};
    bool has_key = false;
    if (grip.some) {
        struct types_ty list_ty = {};
        struct slice_syntax_span_pair probe_error = {};
        if (types_scope_probe(scope, &grip.value.second, shapes, &list_ty, &probe_error)
            && (list_ty.kind == TYPES_TY_LIST || list_ty.kind == TYPES_TY_BOUNDED_LIST)) {
            const struct types_ty *item =
                list_ty.kind == TYPES_TY_LIST ? list_ty.list : list_ty.bounded_list.item;
            struct types_scope inner = types_scope_clone(scope);
            types_scope_push_each(&inner, grip.value.first, (struct slice_option){}, *item);
            has_key = types_scope_probe(&inner, &grip.value.third, shapes, &key, &probe_error);
        }
    }
    if (!has_key || key.kind != TYPES_TY_STRING)
        return error_err(TEXT("lower-reorder-collection"),
                         TEXT("Give the grouped list an `id` and one section with `for item in strings "
                              "key=item` or `for item in records key=item.id`. "
                              "Give its row a 44 by 44 box with `touch-action=\"none\"` and `reorderFor` "
                              "naming the list, then text. "
                              "Set list and row heights to at least 44. "
                              "Put a `row`, `button` or `link` without a grip before or after that loop, or "
                              "in another section. "
                              "To keep sections without reordering, remove `reorderdrop` and `reorderFor`. "
                              "For a flat `list virtualized=true` without `listStyle` or `section`, use one "
                              "direct `for` keyed by a string."),
                         drop_attr->span, error);
    if (self->profile == PROFILE_TERMINAL)
        return error_err(TEXT("lower-reorder-collection"),
                         TEXT("The terminal cannot reorder a grouped section. Remove `reorderdrop` and "
                              "`reorderFor` or target iOS or web."),
                         drop_attr->span, error);
    if (self->sites && !self->sites->section_reorder.some)
        self->sites->section_reorder = (struct syntax_span_option){true, drop_attr->span};
    *out = (struct ast_node_list_option){true, sections};
    return true;
}

static bool window_margin_takes_length(void *context, enum theme_kind kind, bool varies) {
    (void)context;
    (void)varies;
    return kind == THEME_KIND_LENGTH;
}

// The margin `text` gives in one column and app mode, or why it is refused.
static bool window_margin_check(struct slice text, bool terminal, struct window_margin *out,
                                struct slice *why) {
    struct style_value value = {.kind = STYLE_VALUE_TEXT, .text = text};
    return collection_window_margin(&value, terminal, out, why);
}

// collection.rs:584-636
static bool lower_lowerer_window_margin_text(struct lower_lowerer *self, struct slice text,
                                             struct slice *error) {
    bool terminal = self->profile == PROFILE_TERMINAL;
    struct window_margin margin = {};
    struct slice why = {};
    if (!theme_measure(text, window_margin_takes_length, nullptr).some) {
        if (window_margin_check(text, terminal, &margin, &why))
            return true;
        *error = format("{:?} {}", text, why);
        return false;
    }
    if (!self->window_margin_themes.some) {
        uint32_t count = 0;
        EACH (e, self->theme) {
            if (e->slices.count > count)
                count = e->slices.count;
        }
        struct style_style_theme_entry_list_list built = {};
        for (uint32_t mode = 0; mode < (count > 1 ? count : 1); mode++) {
            struct slice_slice_bool_theme_kind_bool_tuple_list entries = {};
            EACH (e, self->theme) {
                struct theme_kind_option kind = theme_kernel_kind(e->kind);
                if (!kind.some)
                    continue;
                struct slice value = mode < e->slices.count ? e->slices.at[mode] : e->value;
                PUSH(&entries, ((struct slice_slice_bool_theme_kind_bool_tuple){
                                   e->name, value, false, kind.value, e->slices.count != 0}));
            }
            PUSH(&built, theme_kinded(entries));
        }
        self->window_margin_themes = (struct style_style_theme_entry_list_list_option){true, built};
    }
    struct style_style_theme_entry_list_list tables = self->window_margin_themes.value;
    bool varies = false;
    EACH (pair, COLUMNS) {
        if (terminal != (pair->second == METRICS_COLUMN_TERMINAL))
            continue;
        bool seen = false;
        struct window_margin first = {};
        for (uint32_t i = 0; i < tables.count; i++) {
            struct theme_scope scope = theme_bind(tables.at[i]);
            struct slice_option resolved = collection_measure_length_in(text, tables.at[i], pair->second, 0);
            if (!resolved.some) {
                theme_scope_drop(&scope);
                *error = format("{:?} does not resolve to a length on {}", text, pair->first);
                return false;
            }
            struct window_margin length = {};
            struct slice resolved_why = {};
            bool fits = window_margin_check(resolved.value, terminal, &length, &resolved_why);
            theme_scope_drop(&scope);
            if (!fits) {
                struct slice place = tables.count > 1 ? TEXT(" in an app mode") : TEXT("");
                *error = format("{:?} resolves to {:?} on {}{}, which {}", text, resolved.value, pair->first,
                                place, resolved_why);
                return false;
            }
            if (!seen) {
                first = length;
                seen = true;
            } else {
                varies |= !window_margin_equal(first, length);
            }
        }
    }
    if (varies) {
        *error = format("{:?} changes with the app's modes", text);
        return false;
    }
    return true;
}

// Whether `name` is the name of one of the two rows.
static bool name_is_row(struct slice_option_x2 row_names, struct slice name) {
    for (uint32_t i = 0; i < 2; i++) {
        if (row_names.at[i].some && slice_equal(row_names.at[i].value, name))
            return true;
    }
    return false;
}

// collection.rs:638-667
bool lower_lowerer_window_margin_value(struct lower_lowerer *self, const struct expr *value,
                                       struct slice_option written, struct slice_option_x2 row_names,
                                       struct slice *error) {
    struct f64_option number = values_numeric_literal(value);
    if (number.some) {
        struct style_value sv = {.kind = STYLE_VALUE_NUMBER, .number = number.value};
        struct window_margin margin = {};
        struct slice why = {};
        if (collection_window_margin(&sv, false, &margin, &why))
            return true;
        *error = format("{} {}", number.value, why);
        return false;
    }
    if (value->kind == EXPR_STR)
        return lower_lowerer_window_margin_text(self, value->str.text, error);
    struct expr_ref_x2_option bottoms = inset_section_bottoms(value);
    if (bottoms.some) {
        for (uint32_t i = 0; i < 2; i++) {
            if (!lower_lowerer_window_margin_value(self, bottoms.value.at[i], written, row_names, error))
                return false;
        }
        return true;
    }
    bool reads = false;
    EACH (e, expr_walk(value)) {
        if ((*e)->kind == EXPR_IDENT && name_is_row(row_names, (*e)->ident.name)) {
            reads = true;
            break;
        }
    }
    struct slice why = reads ? TEXT("reads the row or its index") : TEXT("is computed at run time");
    struct slice subject = written.some ? format("`{}`", written.value) : TEXT("The expression");
    *error = format("{} {}", subject, why);
    return false;
}

// The function a margin template calls, by name.
static struct fn_decl_ref_expr_ref_pair_option fold_margin_fn(void *context, struct slice name) {
    struct lower_lowerer *self = context;
    struct fn_decl_ref_expr_ref_pair *found = slice_fn_decl_ref_expr_ref_pair_map_get(self->fns, name);
    return found ? (struct fn_decl_ref_expr_ref_pair_option){true, *found}
                 : (struct fn_decl_ref_expr_ref_pair_option){};
}

// collection.rs:669-684
void lower_lowerer_fold_margin_templates(struct lower_lowerer *self, struct ast_attr_list *attrs) {
    EACH (attr, *attrs) {
        if (!slice_in(attr->name, "margin", "margin-top", "margin-right", "margin-bottom", "margin-left"))
            continue;
        struct syntax_span span = expr_span(&attr->value);
        struct slice_option folded = keyframes_constant_template(&attr->value, fold_margin_fn, self);
        if (folded.some)
            attr->value = (struct expr){.kind = EXPR_STR, .str = {folded.value, span}};
    }
}

// The key types a `for` of the list accepts: a string, number, bool, enum or unknown.
static bool keep_mounted_key(const struct types_ty *t) {
    return t->kind == TYPES_TY_STRING || t->kind == TYPES_TY_NUMBER || t->kind == TYPES_TY_BOOL
           || t->kind == TYPES_TY_ENUM || t->kind == TYPES_TY_UNKNOWN;
}

// collection.rs:688-722
// `keep-mounted=keys` (@ref LLP 1010 §6.11): a list of row keys, each a string, number or bool or an
// option of one, as a `for`'s `key=` is.
bool lower_lowerer_bind_keep_mounted(struct lower_lowerer *self, const struct ast_attr *attr,
                                     const struct types_scope *scope, uint16_t locals,
                                     struct bindings_row_list *bindings, struct lower_error *error) {
    struct plan_code_types_ty_pair typed = {};
    if (!lower_lowerer_typed_code(self, &attr->value, scope, locals, &typed, error))
        return false;
    const struct types_ty *ty = &typed.second;
    bool keys = false;
    if (ty->kind == TYPES_TY_LIST || ty->kind == TYPES_TY_BOUNDED_LIST) {
        const struct types_ty *item = ty->kind == TYPES_TY_LIST ? ty->list : ty->bounded_list.item;
        keys = item->kind == TYPES_TY_OPTION ? keep_mounted_key(item->option) : keep_mounted_key(item);
    }
    if (!keys)
        return error_err(TEXT("lower-attr-type"),
                         format("`keep-mounted` takes a list of row keys, each a string, number or bool (or "
                                "an option of one, `none` naming no row), as the `for`'s `key=` gives them: "
                                "`keep-mounted=[first(ids), ids.at(-1)]`; this is {}",
                                types_ty_text(ty)),
                         attr->span, error);
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_KEEP_MOUNTED, typed.first, attr->written));
    return true;
}
