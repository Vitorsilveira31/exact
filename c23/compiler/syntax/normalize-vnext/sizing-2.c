// contract/syntax/src/normalize_vnext/sizing.rs
#include "../syntax.h"

static const struct slice_bool_pair PROPERTIES_1[] = {
    {TEXT("width"), true},        {TEXT("height"), true},      {TEXT("min-width"), true},
    {TEXT("min-height"), true},   {TEXT("max-width"), true},   {TEXT("max-height"), true},
    {TEXT("aspect-ratio"), true}, {TEXT("flex-grow"), true},   {TEXT("flex-shrink"), true},
    {TEXT("flex-basis"), true},   {TEXT("align-self"), false}, {TEXT("grid-column"), false},
    {TEXT("grid-row"), false},
};
static const struct slice_bool_pair_list PROPERTIES = {(void *)PROPERTIES_1, 13, 0};

static bool sizing_merged_rows(struct expr_ref_list items, struct ast_attr_list rows,
                               struct ast_attr_list kept, struct slice_style_decl_map styles,
                               struct ast_attr_list *out, struct syntax_error *error);
static struct expr_option sizing_chosen_argument(struct slice name, const struct expr *bound,
                                                 const struct expr *body);

// The references to the items of a list, in order.
static struct expr_ref_list sizing_item_refs(struct expr_list items) {
    struct expr_ref_list out = {};
    EACH (item, items)
        PUSH(&out, item);
    return out;
}

static bool sizing_refuse(struct slice message, struct syntax_span span, struct syntax_error *error) {
    *error = (struct syntax_error){TEXT("syntax-sizing-style"), message, span};
    return false;
}

// Whether a row of `attrs` writes `name`, or a longhand of `name` when the row is `flex`.
static bool sizing_written(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name)
            || (slice_is(attr->name, "flex") && slice_list_has(FLEX_LONGHANDS, name)))
            return true;
    return false;
}

// The last row that sets `name`, or null.
static const struct ast_attr *sizing_last(struct ast_attr_list rows, struct slice name) {
    EACH_BACK (row, rows)
        if (slice_equal(row->name, name))
            return row;
    return nullptr;
}

static const struct slice_bool_pair *sizing_property(struct slice name) {
    EACH (property, PROPERTIES)
        if (slice_equal(property->first, name))
            return property;
    return nullptr;
}

static bool sizing_has_number(const struct ast_attr *row) {
    EACH (part, expr_walk(&row->value))
        if ((*part)->kind == EXPR_IDENT && sizing_is_number((*part)->ident.name))
            return true;
    return false;
}

static bool sizing_drop_number_arg(void *context, struct slice name, struct ast_attr_list *args,
                                   struct syntax_error *error) {
    (void)context;
    (void)name;
    (void)error;
    RETAIN(arg, args, !sizing_is_number(arg->name));
    return true;
}

struct style_call_state {
    struct slice_sizing_calls_map *sized;
    struct slice_style_decl_map styles;
};

static bool sizing_style_call(void *context, struct slice name, struct ast_attr_list *args,
                              struct syntax_error *error) {
    struct style_call_state *state = context;
    uint32_t at = 0;
    while (at < args->count && !normalize_vnext_is_style_list(&args->at[at]))
        at++;
    if (at == args->count || !slice_sizing_calls_map_has(*state->sized, name))
        return true;
    struct ast_attr style = args->at[at];
    REMOVE(args, at, 1);
    struct ast_attr_list rows = {};
    TRY(sizing_merged_rows(sizing_item_refs(sizing_items(&style.value)), sizing_unset_rows(style.span),
                           (struct ast_attr_list){}, state->styles, &rows, error));
    return sizing_pass(name, state->sized, args, rows, style.span, error);
}

static struct expr_expr_option_pair_option sizing_result(struct expr choice, struct expr_option computed) {
    return (struct expr_expr_option_pair_option){true, {choice, computed}};
}

static struct expr_option sizing_some(struct expr value) {
    return (struct expr_option){true, value};
}

static struct expr sizing_index(size_t n, struct syntax_span span) {
    return (struct expr){EXPR_NUMBER, .number = {(double)n, span}};
}

static struct expr sizing_or_zero(struct expr_option e, struct syntax_span span) {
    return e.some ? e.value : sizing_index(0, span);
}

static struct expr sizing_pick(const struct expr *cond, struct expr yes, struct expr no,
                               struct syntax_span span) {
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(cond)), BOX(yes), BOX(no), span}};
}

// Whether a literal `v` of a choice is the same literal as `value`.
static bool sizing_same_literal(const struct expr *v, const struct expr *value) {
    switch (v->kind) {
    case EXPR_NONE:
        return value->kind == EXPR_NONE;
    case EXPR_STR:
        return value->kind == EXPR_STR && slice_equal(v->str.text, value->str.text);
    case EXPR_NUMBER:
        return value->kind == EXPR_NUMBER && v->number.value == value->number.value;
    default:
        return false;
    }
}

// sizing.rs:408-510
bool sizing_site_place(struct sizing_site *self, struct ast_node_list *view, const struct sizing_calls *calls,
                       struct slice_list *out, struct syntax_error *error) {
    struct outer_ast_attr_list_mut_pair_option found = sizing_outer(view);
    if (!found.some)
        UNREACHABLE("a checked place");
    bool call = found.value.first.kind == OUTER_CALL;
    struct slice tag = call ? TEXT("") : found.value.first.element;
    struct slice callee = call ? found.value.first.call : TEXT("");
    struct ast_attr_list *attrs = found.value.second;
    uint32_t at = 0;
    while (at < attrs->count && !sizing_places(&attrs->at[at]))
        at++;
    if (at == attrs->count)
        UNREACHABLE("a checked place");
    struct syntax_span span = attrs->at[at].span;
    struct expr_list list = COPY(sizing_items(&attrs->at[at].value));
    uint32_t own = 0;
    while (own < list.count && !sizing_is_style(&list.at[own]))
        own++;
    if (own == list.count)
        UNREACHABLE("a checked place");
    struct expr_list after = {};
    for (uint32_t i = own + 1; i < list.count; i++)
        PUSH(&after, list.at[i]);
    list.count = own;

    // An element keeps the rest of its styles. A call takes sizes only.
    struct ast_attr_list before = {};
    struct slice_style_decl_map styles = self->sizes;
    if (call) {
        before = sizing_unset_rows(span);
        styles = self->styles;
    }
    struct ast_attr_list kept = {};
    if (!call)
        kept = view_rows_to_keep(tag, *attrs, self->declared);
    struct ast_attr_list rows = {};
    TRY(sizing_merged_rows(sizing_item_refs(list), before, kept, styles, &rows, error));
    struct expr_ref_list class_items = {};
    if (!call) {
        EACH (attr, *attrs) {
            if (slice_is(attr->name, "class")) {
                PUSH(&class_items, &attr->value);
                break;
            }
        }
    }
    struct ast_attr_list class_rows = {};
    TRY(sizing_merged_rows(class_items, sizing_tag_sizes(tag, *attrs, span), (struct ast_attr_list){}, styles,
                           &class_rows, error));
    // What a later condition omits, it clears: of the class it keeps `kept`.
    struct ast_attr_list decided = {};
    TRY(sizing_merged_rows(sizing_item_refs(after), (struct ast_attr_list){}, (struct ast_attr_list){},
                           styles, &decided, error));
    struct ast_attr_list kept_alone = {};
    EACH (row, kept)
        if (view_outlives_condition(row))
            PUSH(&kept_alone, ast_attr_clone(row));

    struct slice_list numbers = {};
    // Choosers of properties that every call sets together read one number.
    struct chooser_entry {
        const struct size_expr_map *chosen;
        struct slice name;
    };
    LIST(choosers, struct chooser_entry);
    struct choosers choosers = {};
    struct ast_attr_list placed = {};
    EACH (entry, calls->rows) {
        const struct choices *choices = &entry->value;
        PUSH(&numbers, sizing_choice_prop(entry->key));
        if (choices->computed)
            PUSH(&numbers, sizing_computed_prop(entry->key));
        if (!call && sizing_written(*attrs, entry->key))
            continue;
        struct slice chooser = {};
        bool shared = false;
        EACH (known, choosers) {
            if (size_expr_map_equal(*known->chosen, choices->chosen)) {
                chooser = known->name;
                shared = true;
                break;
            }
        }
        if (!shared) {
            chooser = sizing_choice_prop(entry->key);
            PUSH(&choosers, ((struct chooser_entry){&choices->chosen, chooser}));
        }
        const struct ast_attr *fallback = sizing_last(decided, entry->key)
                                              ? sizing_last(kept_alone, entry->key)
                                              : sizing_last(class_rows, entry->key);
        const struct ast_attr *unset = sizing_last(rows, entry->key);
        if (!unset)
            unset = fallback;
        struct expr_list values = {};
        PUSH(&values, unset ? expr_clone(&unset->value) : (struct expr){EXPR_NONE, .none = span});
        EACH (v, choices->values)
            PUSH(&values, expr_clone(v));
        struct expr by = {EXPR_IDENT, .ident = {chooser, span}};
        PUSH(&placed, ((struct ast_attr){.name = entry->key,
                                         .value = sizing_choose(&by, values, 0, span),
                                         .span = span,
                                         .written = true}));
    }
    TRY(sizing_merged_rows(sizing_item_refs(after), normalize_vnext_merge_attrs(rows, placed), kept, styles,
                           &rows, error));
    EXTEND(&list, after);
    if (call) {
        if (slice_sizing_calls_map_has(*self->sized, callee)) {
            REMOVE(attrs, at, 1);
            TRY(sizing_pass(callee, self->sized, attrs, rows, span, error));
        }
        *out = numbers;
        return true;
    }
    if (!list.count)
        REMOVE(attrs, at, 1);
    else
        attrs->at[at].value = (struct expr){EXPR_LIST, .list = {list, span}};
    // The list keeps the rows that no call changes.
    EACH (row, rows)
        if (sizing_has_number(row))
            PUSH(attrs, *row);
    *out = numbers;
    return true;
}

// sizing.rs:514-524
// `rows` with each style item over the ones before it. A condition falls back to `kept`.
static bool sizing_merged_rows(struct expr_ref_list items, struct ast_attr_list rows,
                               struct ast_attr_list kept, struct slice_style_decl_map styles,
                               struct ast_attr_list *out, struct syntax_error *error) {
    EACH (item, items) {
        struct ast_attr_list resolved = {};
        TRY(view_resolve_style_item(*item, rows, kept, styles, &resolved, error));
        rows = normalize_vnext_merge_attrs(rows, resolved);
    }
    *out = rows;
    return true;
}

// sizing.rs:527-546
struct expr sizing_choose(const struct expr *by, struct expr_list values, size_t first,
                          struct syntax_span span) {
    size_t half = values.count / 2;
    if (half == 0)
        return expr_clone(&values.at[0]);
    struct expr_list low = {values.at, (uint32_t)half, (uint32_t)half};
    struct expr_list high = {values.at + half, values.count - (uint32_t)half, values.count - (uint32_t)half};
    size_t middle = first + half;
    struct expr below = {EXPR_NUMBER, .number = {(double)middle, span}};
    struct expr test = {EXPR_BINARY, .binary = {BIN_OP_LT, BOX(expr_clone(by)), BOX(below), span}};
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(test), BOX(sizing_choose(by, low, first, span)),
                                                   BOX(sizing_choose(by, high, middle, span)), span}};
}

// sizing.rs:548-561
bool sizing_each_call(struct ast_node_list *nodes,
                      bool (*visit)(void *context, struct slice, struct ast_attr_list *,
                                    struct syntax_error *error),
                      void *context, struct syntax_error *error) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_USE)
            TRY(visit(context, node->use.name, &node->use.args, error));
        EACH (lists, ast_node_child_lists_mut(node))
            TRY(sizing_each_call(*lists, visit, context, error));
    }
    return true;
}

// sizing.rs:564-569
bool sizing_drop_numbers(struct ast_node_list *view, struct syntax_error *error) {
    return sizing_each_call(view, sizing_drop_number_arg, nullptr, error);
}

// sizing.rs:572-588
bool sizing_style_calls(struct ast_node_list *view, struct slice_sizing_calls_map *sized,
                        struct slice_style_decl_map styles, struct syntax_error *error) {
    struct style_call_state state = {sized, styles};
    return sizing_each_call(view, sizing_style_call, &state, error);
}

// sizing.rs:591-654
bool sizing_pass(struct slice name, struct slice_sizing_calls_map *sized, struct ast_attr_list *args,
                 struct ast_attr_list rows, struct syntax_span span, struct syntax_error *error) {
    struct sizing_calls *calls = slice_sizing_calls_map_get(*sized, name);
    if (!calls)
        UNREACHABLE("a sized component");
    size_t call = calls->count;
    calls->count++;
    EACH (row, rows) {
        if (sizing_is_unset(&row->value))
            continue;
        const struct slice_bool_pair *property = sizing_property(row->name);
        if (!property) {
            if (slice_is(row->name, "flex"))
                return sizing_refuse(FLEX_SYNTAX, span, error);
            struct slice_list names = {};
            EACH (p, PROPERTIES)
                PUSH(&names, format("`{}`", p->first));
            return sizing_refuse(
                format("`{}` is not a size, and a call's style sets only the size of a component's outer "
                       "element: "
                       "`flex`, {}. Set `{}` inside the component, or on an element around the call",
                       row->name, slice_join(names, TEXT(", ")), row->name),
                span, error);
        }
        bool fresh = false;
        struct choices *choices = slice_choices_map_entry(&calls->rows, property->first, &fresh);
        if (fresh)
            *choices = (struct choices){property->first, property->second};
        struct expr_expr_option_pair_option picked = choices_choose(choices, &row->value);
        if (!picked.some) {
            if (property->second)
                return sizing_refuse(
                    format(
                        "a computed `{}` in a call's style is a number; write a percentage or a keyword as a "
                        "literal, or choose between literals: `cond ? \"100%\" : \"50%\"`",
                        property->first),
                    span, error);
            return sizing_refuse(
                format("`{}` in a call's style is a literal or a choice of literals: `cond ? a : b`",
                       property->first),
                span, error);
        }
        struct expr choice = picked.value.first;
        struct expr_option computed = picked.value.second;
        if (choice.kind == EXPR_NUMBER && choice.number.value == 0.0)
            continue;
        size_expr_map_put(&choices->chosen, call, expr_clone(&choice));
        PUSH(args, ((struct ast_attr){.name = sizing_choice_prop(property->first),
                                      .value = choice,
                                      .span = span,
                                      .written = true}));
        if (computed.some)
            PUSH(args, ((struct ast_attr){.name = sizing_computed_prop(property->first),
                                          .value = computed.value,
                                          .span = span,
                                          .written = true}));
    }
    RETAIN(entry, &calls->rows, entry->value.chosen.count > 0);
    return true;
}

// sizing.rs:657-665
struct f64_option sizing_negative(const struct expr *value) {
    if (value->kind == EXPR_UNARY && value->unary.op == UN_OP_NEG
        && value->unary.operand->kind == EXPR_NUMBER)
        return (struct f64_option){true, -value->unary.operand->number.value};
    return (struct f64_option){};
}

// sizing.rs:667-677
bool sizing_fits(const struct expr *value, const struct type_expr *ty) {
    if (value->kind == EXPR_NONE && ty->kind == TYPE_EXPR_OPTION)
        return true;
    if (value->kind == EXPR_STR && ty->kind == TYPE_EXPR_ENUM)
        return slice_list_has(ty->enum_.values, value->str.text);
    if (ty->kind != TYPE_EXPR_NAMED)
        return false;
    if (value->kind == EXPR_STR)
        return slice_is(ty->named.name, "string");
    if (value->kind == EXPR_NUMBER)
        return slice_is(ty->named.name, "number");
    if (value->kind == EXPR_BOOL)
        return slice_is(ty->named.name, "bool");
    return slice_is(ty->named.name, "number") && sizing_negative(value).some;
}

// sizing.rs:681-687
const struct expr *sizing_literal_argument(const struct expr *bound) {
    switch (bound->kind) {
    case EXPR_TYPED:
        return sizing_fits(bound->typed.value, &bound->typed.type) ? bound->typed.value : nullptr;
    case EXPR_NONE:
    case EXPR_STR:
    case EXPR_NUMBER:
    case EXPR_BOOL:
        return bound;
    default:
        return nullptr;
    }
}

static bool sizing_all_fit(const struct expr *value, const struct type_expr *ty) {
    if (value->kind == EXPR_TERNARY)
        return sizing_all_fit(value->ternary.yes, ty) && sizing_all_fit(value->ternary.no, ty);
    return sizing_fits(value, ty);
}

// False if `body` reads the parameter in another way than to give it back.
static bool sizing_give_back(struct expr *body, struct slice name, const struct expr *value) {
    if (body->kind == EXPR_IDENT && slice_equal(body->ident.name, name)) {
        *body = expr_clone(value);
        return true;
    }
    if (body->kind == EXPR_TERNARY)
        return !view_expr_mentions_free(body->ternary.condition, name)
               && sizing_give_back(body->ternary.yes, name, value)
               && sizing_give_back(body->ternary.no, name, value);
    // Under a name that the value reads, it would read the wrong one.
    if (body->kind == EXPR_LET && !slice_equal(body->let.name, name)
        && !view_expr_mentions_free(value, body->let.name))
        return !view_expr_mentions_free(body->let.value, name)
               && sizing_give_back(body->let.body, name, value);
    return !view_expr_mentions_free(body, name);
}

// sizing.rs:691-730
// `body` with the literals that a call's condition chooses between, `Wide(on ? 40 : 60)`, where
// it gives the parameter back. A body that computes with the parameter keeps it bound.
static struct expr_option sizing_chosen_argument(struct slice name, const struct expr *bound,
                                                 const struct expr *body) {
    if (bound->kind != EXPR_TYPED || !sizing_all_fit(bound->typed.value, &bound->typed.type))
        return (struct expr_option){};
    struct expr copy = expr_clone(body);
    if (!sizing_give_back(&copy, name, bound->typed.value))
        return (struct expr_option){};
    return sizing_some(copy);
}

// sizing.rs:735-824
struct expr_expr_option_pair_option choices_choose(struct choices *self, const struct expr *value) {
    struct syntax_span span = expr_span(value);
    struct f64_option negative = sizing_negative(value);
    if (negative.some) {
        struct expr number = {EXPR_NUMBER, .number = {negative.value, span}};
        return choices_choose(self, &number);
    }
    if (sizing_is_unset(value))
        return sizing_result(sizing_index(0, span), (struct expr_option){});
    switch (value->kind) {
    case EXPR_TYPED:
        return choices_choose(self, value->typed.value);
    case EXPR_NONE:
    case EXPR_STR:
    case EXPR_NUMBER: {
        size_t at = 0;
        while (at < self->values.count && !sizing_same_literal(&self->values.at[at], value))
            at++;
        if (at == self->values.count)
            PUSH(&self->values, expr_clone(value));
        return sizing_result(sizing_index(at + 1, span), (struct expr_option){});
    }
    case EXPR_TERNARY: {
        const struct expr *cond = value->ternary.condition;
        struct bool_option settled = class_eval_const_bool(cond);
        if (settled.some)
            return choices_choose(self, settled.value ? value->ternary.yes : value->ternary.no);
        struct expr_expr_option_pair_option yes_choice = choices_choose(self, value->ternary.yes);
        if (!yes_choice.some)
            return (struct expr_expr_option_pair_option){};
        struct expr_expr_option_pair_option no_choice = choices_choose(self, value->ternary.no);
        if (!no_choice.some)
            return (struct expr_expr_option_pair_option){};
        struct expr yes = yes_choice.value.first;
        struct expr no = no_choice.value.first;
        struct expr_option computed = {};
        if (yes_choice.value.second.some || no_choice.value.second.some)
            computed = sizing_some(sizing_pick(cond, sizing_or_zero(yes_choice.value.second, span),
                                               sizing_or_zero(no_choice.value.second, span), span));
        // `on ? 40 : 40` keeps its condition for the type checker, unless the computed value has it.
        bool dropped = yes.kind == EXPR_NUMBER && no.kind == EXPR_NUMBER
                       && yes.number.value == no.number.value && (yes.number.value == 0.0 || computed.some);
        struct expr choice = dropped ? yes : sizing_pick(cond, yes, no, span);
        return sizing_result(choice, computed);
    }
    case EXPR_LET: {
        struct slice name = value->let.name;
        const struct expr *bound = value->let.value;
        const struct expr *body = value->let.body;
        struct syntax_span let_span = value->let.span;
        const struct expr *literal = sizing_literal_argument(bound);
        if (literal) {
            struct slice_expr_map known = {};
            slice_expr_map_put(&known, name, expr_clone(literal));
            struct expr substituted = subst_values(body, known);
            return choices_choose(self, &substituted);
        }
        struct expr_option chosen = sizing_chosen_argument(name, bound, body);
        if (chosen.some)
            return choices_choose(self, &chosen.value);
        struct expr_expr_option_pair_option inner = choices_choose(self, body);
        if (!inner.some)
            return (struct expr_expr_option_pair_option){};
        struct expr choice = inner.value.first;
        struct expr_option computed = inner.value.second;
        bool mentions = view_expr_mentions_free(&choice, name)
                        || (computed.some && view_expr_mentions_free(&computed.value, name));
        if (mentions) {
            view_wrap_let_in_expr(&choice, name, bound, let_span);
            if (computed.some)
                view_wrap_let_in_expr(&computed.value, name, bound, let_span);
        } else {
            // A settled condition can drop an argument. The checker still reads it.
            struct expr wrapped = {EXPR_LET, .let = {name, BOX(expr_clone(bound)), BOX(choice), let_span}};
            choice = wrapped;
        }
        return sizing_result(choice, computed);
    }
    case EXPR_TEMPLATE:
        return (struct expr_expr_option_pair_option){};
    default:
        break;
    }
    if (!self->number)
        return (struct expr_expr_option_pair_option){};
    size_t at = 0;
    while (at < self->values.count && self->values.at[at].kind != EXPR_IDENT)
        at++;
    if (at == self->values.count) {
        struct expr read = {EXPR_IDENT, .ident = {sizing_computed_prop(self->property), span}};
        PUSH(&self->values, read);
    }
    self->computed = true;
    return sizing_result(sizing_index(at + 1, span), sizing_some(expr_clone(value)));
}
