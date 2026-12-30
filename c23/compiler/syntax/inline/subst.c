// contract/syntax/src/inline/subst.rs
#include "../syntax.h"

static bool subst_expr_binds_call(struct subst_expr *self, struct slice name);
static bool subst_slice_binds_call(struct subst_slice *self, struct slice name);

struct expr_name_scope {
    struct subst_expr *s;
    struct slice name;
};

struct slice_name_scope {
    struct subst_slice *s;
    struct slice name;
};

struct arm_scope {
    const struct expr *body;
    const struct match_pattern *pattern;
};

static struct subst_replacement_option name_option(struct slice name) {
    return (struct subst_replacement_option){true, {SUBST_REPLACEMENT_NAME, .name = name}};
}

// Whether the replacements hold the name: the test of a record constructor that shares it.
static bool expr_map_has_name(void *context) {
    const struct expr_name_scope *scope = context;
    return slice_expr_map_has(scope->s->map, scope->name);
}

static bool slice_map_has_name(void *context) {
    const struct slice_name_scope *scope = context;
    return slice_slice_map_has(scope->s->map, scope->name);
}

// The occurrence test of an expression's scope.
static bool expr_occurs(void *context, struct slice name) {
    return subst_occurs(context, name);
}

static bool arrow_occurs(void *context, struct slice name) {
    const struct expr *e = context;
    return subst_occurs(e->arrow.body, name) || slice_list_has(e->arrow.params, name);
}

static bool arm_occurs(void *context, struct slice name) {
    const struct arm_scope *scope = context;
    return subst_occurs(scope->body, name) || slice_list_has(match_pattern_bindings(scope->pattern), name);
}

static bool request_args_occur(void *context, struct slice name) {
    const struct resource_decl *r = context;
    EACH (a, r->args)
        if (subst_occurs(a, name))
            return true;
    return false;
}

// `args` with its first argument replaced by the clones of `prefix`, as `args.splice(..1, prefix)`.
static struct expr_list splice_prefix(struct expr_list prefix, struct expr_list args) {
    struct expr_list out = {};
    EACH (p, prefix)
        PUSH(&out, expr_clone(p));
    for (uint32_t i = 1; i < args.count; i++)
        PUSH(&out, args.at[i]);
    return out;
}

// subst.rs:39-44
struct subst_replacement expr_replacement(const struct expr *self) {
    if (self->kind == EXPR_IDENT)
        return (struct subst_replacement){SUBST_REPLACEMENT_NAME, .name = self->ident.name};
    return (struct subst_replacement){SUBST_REPLACEMENT_EXPR, .expr = self};
}

// subst.rs:45-47
void expr_free_names(const struct expr *self, struct slice_set *out) {
    struct slice_list bound = {};
    subst_free_names(self, &bound, out);
}

// subst.rs:88-100
struct subst_expr subst_expr_new(struct slice_expr_map map, struct slice_set records) {
    return (struct subst_expr){.map = map, .calls = true, .records = records};
}

// subst.rs:88-100
struct subst_slice subst_slice_new(struct slice_slice_map map, struct slice_set records) {
    return (struct subst_slice){.map = map, .calls = true, .records = records};
}

// subst.rs:102-107
struct subst_expr subst_expr_with_resources(struct subst_expr self, const struct resources *resources) {
    if (resources->names.count)
        self.resources = resources;
    return self;
}

// A named operation addresses the whole lifted resource: its root name, unless a binder in force
// hides the name or the substitution has no resources. The first such reference is recorded.
static struct slice_option resource_root(struct slice_slice_option_pair_list binders,
                                         const struct resources *resources, struct slice name) {
    EACH (b, binders)
        if (slice_equal(b->first, name))
            return (struct slice_option){};
    if (!resources)
        return (struct slice_option){};
    const struct slice *root = slice_slice_map_get(resources->names, name);
    if (!root)
        return (struct slice_option){};
    if (resources->row_operation && !resources->row_operation->some)
        *resources->row_operation = (struct slice_option){true, name};
    return (struct slice_option){true, *root};
}

// subst.rs:109-119
struct slice_option subst_expr_resource_name(struct subst_expr *self, struct slice name) {
    return resource_root(self->binders, self->resources, name);
}

// subst.rs:109-119
struct slice_option subst_slice_resource_name(struct subst_slice *self, struct slice name) {
    return resource_root(self->binders, self->resources, name);
}

// subst.rs:124-129
struct subst_expr subst_expr_into_calls(struct subst_expr self, struct slice_expr_map map) {
    self.callee = (struct slice_expr_map_option){true, map};
    return self;
}

// subst.rs:132-137
struct subst_expr subst_expr_values(struct slice_expr_map map, struct slice_set records) {
    struct subst_expr s = subst_expr_new(map, records);
    s.calls = false;
    return s;
}

// subst.rs:132-137
struct subst_slice subst_slice_values(struct slice_slice_map map, struct slice_set records) {
    struct subst_slice s = subst_slice_new(map, records);
    s.calls = false;
    return s;
}

// subst.rs:140-144
void subst_expr_shadow(struct subst_expr *self, struct slice name) {
    if (slice_expr_map_has(self->map, name)) {
        struct slice_slice_option_pair pair = {name, {}};
        PUSH(&self->binders, pair);
    }
}

// subst.rs:146-149
struct subst_expr subst_expr_with_value_only(struct subst_expr self, struct slice_set names) {
    self.value_only = names;
    return self;
}

// subst.rs:153-156
struct slice_expr_map subst_expr_map(struct subst_expr *self) {
    return self->map;
}

// subst.rs:158-165
struct subst_replacement_option subst_expr_get(struct subst_expr *self, struct slice name) {
    EACH_BACK (b, self->binders)
        if (slice_equal(b->first, name))
            return b->second.some ? name_option(b->second.value) : (struct subst_replacement_option){};
    const struct expr *value = slice_expr_map_get(self->map, name);
    if (!value)
        return (struct subst_replacement_option){};
    return (struct subst_replacement_option){true, expr_replacement(value)};
}

// subst.rs:158-165
struct subst_replacement_option subst_slice_get(struct subst_slice *self, struct slice name) {
    EACH_BACK (b, self->binders)
        if (slice_equal(b->first, name))
            return b->second.some ? name_option(b->second.value) : (struct subst_replacement_option){};
    const struct slice *value = slice_slice_map_get(self->map, name);
    return value ? name_option(*value) : (struct subst_replacement_option){};
}

// A value binder protects call heads from prop substitution but cannot rename them. Freshening
// appends `@…`, retaining the authored name so later substitutions can preserve that protection.
static bool binds_call(struct slice_slice_option_pair_list binders, struct slice name) {
    EACH (b, binders) {
        if (slice_equal(b->first, name))
            return true;
        struct slice authored = {};
        if (slice_split_once(b->first, TEXT("@"), &authored, nullptr) && slice_equal(authored, name))
            return true;
    }
    return false;
}

// subst.rs:170-177
// A value binder protects call heads from prop substitution but cannot rename them. Freshening
// appends `@…`, retaining the authored name so later substitutions can preserve that protection.
static bool subst_expr_binds_call(struct subst_expr *self, struct slice name) {
    return binds_call(self->binders, name);
}

// subst.rs:170-177
// A value binder protects call heads from prop substitution but cannot rename them. Freshening
// appends `@…`, retaining the authored name so later substitutions can preserve that protection.
static bool subst_slice_binds_call(struct subst_slice *self, struct slice name) {
    return binds_call(self->binders, name);
}

// subst.rs:179-187
struct slice_set subst_expr_free(struct subst_expr *self) {
    if (!self->free.some) {
        struct slice_set out = {};
        EACH (e, self->map)
            expr_free_names(&e->value, &out);
        self->free = (struct slice_set_option){true, out};
    }
    return self->free.value;
}

// subst.rs:179-187
struct slice_set subst_slice_free(struct subst_slice *self) {
    if (!self->free.some) {
        struct slice_set out = {};
        EACH (e, self->map)
            slice_set_add(&out, e->value);
        self->free = (struct slice_set_option){true, out};
    }
    return self->free.value;
}

static bool binder_introduced(struct slice_slice_option_pair_list binders, struct slice name) {
    EACH (b, binders)
        if (b->second.some && slice_equal(b->second.value, name))
            return true;
    return false;
}

// subst.rs:189-193
bool subst_expr_introduced(struct subst_expr *self, struct slice name) {
    return binder_introduced(self->binders, name);
}

// subst.rs:189-193
bool subst_slice_introduced(struct subst_slice *self, struct slice name) {
    return binder_introduced(self->binders, name);
}

// The spelling of binder `var`: `var` itself unless a replacement or a binder in force holds it,
// then the first `var@k` that nothing holds and `occurs` does not find.
static struct slice binder_spelling(struct slice_set free, struct slice_slice_option_pair_list binders,
                                    struct slice var, bool (*occurs)(void *context, struct slice),
                                    void *context) {
    if (!slice_set_has(free, var) && !binder_introduced(binders, var))
        return var;
    for (uint32_t k = 1;; k++) {
        struct slice spelled = format("{}@{}", var, k);
        if (!occurs(context, spelled) && !slice_set_has(free, spelled)
            && !binder_introduced(binders, spelled))
            return spelled;
    }
}

// Enter a binder and return its spelling. Renaming whenever a replacement mentions `var` is
// conservative and always correct.
static struct slice enter_binder(struct slice_slice_option_pair_list *binders, struct slice_set free,
                                 struct slice var, bool (*occurs)(void *context, struct slice),
                                 void *context) {
    struct slice spelled = binder_spelling(free, *binders, var, occurs, context);
    bool renamed = !slice_equal(spelled, var);
    struct slice_slice_option_pair pair = {var, {renamed, spelled}};
    PUSH(binders, pair);
    return spelled;
}

// subst.rs:198-210
struct slice subst_expr_enter(struct subst_expr *self, struct slice var,
                              bool (*occurs)(void *context, struct slice), void *context) {
    struct slice_set free = subst_expr_free(self);
    return enter_binder(&self->binders, free, var, occurs, context);
}

// subst.rs:198-210
struct slice subst_slice_enter(struct subst_slice *self, struct slice var,
                               bool (*occurs)(void *context, struct slice), void *context) {
    struct slice_set free = subst_slice_free(self);
    return enter_binder(&self->binders, free, var, occurs, context);
}

// subst.rs:212-214
void subst_expr_leave(struct subst_expr *self) {
    POP(&self->binders);
}

// subst.rs:212-214
void subst_slice_leave(struct subst_slice *self) {
    POP(&self->binders);
}

// subst.rs:219-241
struct expr_list_resource_pages_option_pair subst_request(const struct resource_decl *r,
                                                          struct subst_expr *s) {
    struct resource_pages_option pages = resource_pages_option_clone(r->pages);
    if (pages.some)
        pages.value.cursor = subst_expr_enter(s, pages.value.cursor, request_args_occur, (void *)r);
    struct expr_list args = {};
    EACH (a, r->args)
        PUSH(&args, subst_expr_expr(a, s));
    if (pages.some) {
        subst_expr_leave(s);
        pages.value.page = subst_expr_enter(s, pages.value.page, expr_occurs, &pages.value.next);
        if (pages.value.prev.some)
            pages.value.prev.value =
                subst_expr_enter(s, pages.value.prev.value, expr_occurs, &pages.value.next);
        pages.value.next = subst_expr_expr(&pages.value.next, s);
        if (pages.value.prev.some)
            subst_expr_leave(s);
        subst_expr_leave(s);
    }
    return (struct expr_list_resource_pages_option_pair){args, pages};
}

// subst.rs:244-253
struct expr subst_renamed_locals(const struct expr *e, struct slice_slice_map map) {
    if (!map.count)
        return expr_clone(e);
    // No call's head is replaced here, so no record constructor need be known.
    struct subst_slice s = subst_slice_new(map, (struct slice_set){});
    s.calls = false;
    return subst_expr_slice(e, &s);
}

// subst.rs:257-265
struct expr subst_values(const struct expr *e, struct slice_expr_map map) {
    if (!map.count)
        return expr_clone(e);
    struct subst_expr s = subst_expr_new(map, (struct slice_set){});
    s.calls = false;
    return subst_expr_expr(e, &s);
}

// subst.rs:296-339
static struct expr subst_call_expr(const struct expr *e, struct subst_expr *s) {
    struct slice n = e->call.name;
    if (s->resources && slice_list_has(STATUS_CALLS, n) && e->call.args.count
        && e->call.args.at[0].kind == EXPR_IDENT) {
        const struct expr *target = &e->call.args.at[0];
        struct slice_option lifted = subst_expr_resource_name(s, target->ident.name);
        if (lifted.some) {
            struct expr_list values = {};
            struct expr head = {EXPR_IDENT, .ident = {lifted.value, target->ident.span}};
            PUSH(&values, head);
            for (uint32_t i = 1; i < e->call.args.count; i++)
                PUSH(&values, subst_expr_expr(&e->call.args.at[i], s));
            return (struct expr){EXPR_CALL, .call = {n, values, e->call.span}};
        }
    }
    struct expr_list args = {};
    EACH (a, e->call.args)
        PUSH(&args, subst_expr_expr(a, s));
    if (slice_is(n, "path")) {
        struct slice_option key = routes_relative_path(args);
        if (key.some) {
            struct subst_replacement_option binding = subst_expr_get(s, key.value);
            if (binding.some && binding.value.kind == SUBST_REPLACEMENT_EXPR
                && binding.value.expr->kind == EXPR_CALL)
                args = splice_prefix(binding.value.expr->call.args, args);
        }
    }
    // Named fields belong to a constructor even when an action prop shares its name.
    struct expr_name_scope bound = {s, n};
    if (!s->calls || (args.count && args.at[0].kind == EXPR_NAMED_ARG) || slice_set_has(s->value_only, n)
        || subst_expr_binds_call(s, n)
        || (slice_set_has(s->records, n) && calls_record_call(args, false, expr_map_has_name, &bound)))
        return (struct expr){EXPR_CALL, .call = {n, args, e->call.span}};
    struct subst_replacement_option head = subst_expr_get(s, n);
    if (!head.some)
        return (struct expr){EXPR_CALL, .call = {n, args, e->call.span}};
    if (head.value.kind == SUBST_REPLACEMENT_NAME)
        return (struct expr){EXPR_CALL, .call = {head.value.name, args, e->call.span}};
    if (head.value.expr->kind == EXPR_CALL) {
        struct expr_list all = {};
        EACH (a, head.value.expr->call.args)
            PUSH(&all, expr_clone(a));
        EXTEND(&all, args);
        return (struct expr){EXPR_CALL, .call = {head.value.expr->call.name, all, e->call.span}};
    }
    return expr_clone(head.value.expr);
}

// subst.rs:296-339
static struct expr subst_call_slice(const struct expr *e, struct subst_slice *s) {
    struct slice n = e->call.name;
    if (s->resources && slice_list_has(STATUS_CALLS, n) && e->call.args.count
        && e->call.args.at[0].kind == EXPR_IDENT) {
        const struct expr *target = &e->call.args.at[0];
        struct slice_option lifted = subst_slice_resource_name(s, target->ident.name);
        if (lifted.some) {
            struct expr_list values = {};
            struct expr head = {EXPR_IDENT, .ident = {lifted.value, target->ident.span}};
            PUSH(&values, head);
            for (uint32_t i = 1; i < e->call.args.count; i++)
                PUSH(&values, subst_expr_slice(&e->call.args.at[i], s));
            return (struct expr){EXPR_CALL, .call = {n, values, e->call.span}};
        }
    }
    struct expr_list args = {};
    EACH (a, e->call.args)
        PUSH(&args, subst_expr_slice(a, s));
    // Named fields belong to a constructor even when an action prop shares its name.
    struct slice_name_scope bound = {s, n};
    if (!s->calls || (args.count && args.at[0].kind == EXPR_NAMED_ARG) || slice_set_has(s->value_only, n)
        || subst_slice_binds_call(s, n)
        || (slice_set_has(s->records, n) && calls_record_call(args, false, slice_map_has_name, &bound)))
        return (struct expr){EXPR_CALL, .call = {n, args, e->call.span}};
    struct subst_replacement_option head = subst_slice_get(s, n);
    if (!head.some)
        return (struct expr){EXPR_CALL, .call = {n, args, e->call.span}};
    return (struct expr){EXPR_CALL, .call = {head.value.name, args, e->call.span}};
}

// subst.rs:284-517
struct expr subst_expr_expr(const struct expr *e, struct subst_expr *s) {
    if (!s->map.count && !s->binders.count)
        return expr_clone(e);
    switch (e->kind) {
    case EXPR_IDENT: {
        struct subst_replacement_option r = subst_expr_get(s, e->ident.name);
        if (!r.some)
            return expr_clone(e);
        // Renaming a child state does not move its reference to the use site. Keep the
        // expression's source span for diagnostics.
        if (r.value.kind == SUBST_REPLACEMENT_NAME)
            return (struct expr){EXPR_IDENT, .ident = {r.value.name, e->ident.span}};
        return expr_clone(r.value.expr);
    }
    case EXPR_CALL:
        return subst_call_expr(e, s);
    case EXPR_MEMBER:
        return (struct expr){EXPR_MEMBER, .member = {BOX(subst_expr_expr(e->member.base, s)), e->member.field,
                                                     e->member.span}};
    case EXPR_RECORD_UPDATE: {
        struct expr base = subst_expr_expr(e->record_update.base, s);
        struct expr_list fields = {};
        EACH (f, e->record_update.fields)
            PUSH(&fields, subst_expr_expr(f, s));
        return (struct expr){EXPR_RECORD_UPDATE, .record_update = {BOX(base), fields, e->record_update.span}};
    }
    case EXPR_TYPED:
        return (struct expr){EXPR_TYPED, .typed = {BOX(subst_expr_expr(e->typed.value, s)),
                                                   type_expr_clone(&e->typed.type), e->typed.span}};
    case EXPR_NAMED_ARG:
        return (struct expr){
            EXPR_NAMED_ARG,
            .named_arg = {e->named_arg.name, BOX(subst_expr_expr(e->named_arg.value, s)), e->named_arg.span}};
    case EXPR_SOME:
        return (struct expr){EXPR_SOME, .some = {BOX(subst_expr_expr(e->some.value, s)), e->some.span}};
    case EXPR_UNARY:
        return (struct expr){
            EXPR_UNARY, .unary = {e->unary.op, BOX(subst_expr_expr(e->unary.operand, s)), e->unary.span}};
    case EXPR_BINARY: {
        struct expr left = subst_expr_expr(e->binary.left, s);
        struct expr right = subst_expr_expr(e->binary.right, s);
        return (struct expr){EXPR_BINARY, .binary = {e->binary.op, BOX(left), BOX(right), e->binary.span}};
    }
    case EXPR_TERNARY: {
        struct expr condition = subst_expr_expr(e->ternary.condition, s);
        // A use that chooses a size with a literal leaves only that size.
        if (sizing_is_choice(e)) {
            struct bool_option settled = class_eval_const_bool(&condition);
            if (settled.some)
                return subst_expr_expr(settled.value ? e->ternary.yes : e->ternary.no, s);
        }
        struct expr yes = subst_expr_expr(e->ternary.yes, s);
        struct expr no = subst_expr_expr(e->ternary.no, s);
        return (struct expr){EXPR_TERNARY, .ternary = {BOX(condition), BOX(yes), BOX(no), e->ternary.span}};
    }
    case EXPR_MATCH: {
        struct expr subject = subst_expr_expr(e->match.subject, s);
        struct expr none_value = subst_expr_expr(e->match.none, s);
        struct slice var = subst_expr_enter(s, e->match.var, expr_occurs, e->match.some);
        struct expr some_value = subst_expr_expr(e->match.some, s);
        subst_expr_leave(s);
        return (struct expr){EXPR_MATCH,
                             .match = {BOX(subject), var, BOX(some_value), BOX(none_value), e->match.span}};
    }
    case EXPR_PARSE_ID:
        return (struct expr){EXPR_PARSE_ID,
                             .parse_id = {e->parse_id.entity, e->parse_id.carrier,
                                          BOX(subst_expr_expr(e->parse_id.expr, s)), e->parse_id.span}};
    case EXPR_ENUM_VARIANT: {
        struct expr_list args = {};
        EACH (a, e->enum_variant.args)
            PUSH(&args, subst_expr_expr(a, s));
        return (struct expr){
            EXPR_ENUM_VARIANT,
            .enum_variant = {e->enum_variant.enum_name, e->enum_variant.variant, args, e->enum_variant.span}};
    }
    case EXPR_OUTCOME_IS: {
        const struct expr *subject = e->outcome_is.subject;
        if (subject->kind == EXPR_IDENT) {
            struct slice_option lifted = subst_expr_resource_name(s, subject->ident.name);
            if (lifted.some) {
                struct expr target = {EXPR_IDENT, .ident = {lifted.value, subject->ident.span}};
                return (struct expr){EXPR_OUTCOME_IS,
                                     .outcome_is = {BOX(target), e->outcome_is.variant, e->outcome_is.span}};
            }
        }
        return (struct expr){EXPR_OUTCOME_IS, .outcome_is = {BOX(subst_expr_expr(subject, s)),
                                                             e->outcome_is.variant, e->outcome_is.span}};
    }
    case EXPR_ENUM_MATCH: {
        struct expr subject = subst_expr_expr(e->enum_match.subject, s);
        struct outcome_subject *outcome =
            e->enum_match.outcome ? subst_outcome_subject_expr(e->enum_match.outcome, s) : nullptr;
        struct enum_match_arm_list arms = {};
        EACH (arm, e->enum_match.arms) {
            struct arm_scope scope = {&arm->body, &arm->pattern};
            struct match_pattern_size_pair pattern = subst_pattern_expr(&arm->pattern, s, arm_occurs, &scope);
            struct expr body = subst_expr_expr(&arm->body, s);
            for (size_t k = 0; k < pattern.second; k++)
                subst_expr_leave(s);
            struct enum_match_arm out = {pattern.first, body, arm->span};
            PUSH(&arms, out);
        }
        return (struct expr){EXPR_ENUM_MATCH,
                             .enum_match = {BOX(subject), outcome, arms, e->enum_match.span}};
    }
    case EXPR_LET: {
        struct expr value = subst_expr_expr(e->let.value, s);
        struct slice name = subst_expr_enter(s, e->let.name, expr_occurs, e->let.body);
        struct expr body = subst_expr_expr(e->let.body, s);
        subst_expr_leave(s);
        return (struct expr){EXPR_LET, .let = {name, BOX(value), BOX(body), e->let.span}};
    }
    case EXPR_ARROW: {
        struct slice_list params = {};
        EACH (p, e->arrow.params) {
            struct slice spelled = subst_expr_enter(s, *p, arrow_occurs, (void *)e);
            PUSH(&params, spelled);
        }
        struct expr body = subst_expr_expr(e->arrow.body, s);
        for (uint32_t i = 0; i < e->arrow.params.count; i++)
            subst_expr_leave(s);
        return (struct expr){EXPR_ARROW, .arrow = {params, BOX(body), e->arrow.span}};
    }
    case EXPR_TEMPLATE: {
        struct template_part_list parts = {};
        EACH (p, e->template.parts) {
            if (p->kind == TEMPLATE_PART_TEXT) {
                struct template_part part = {TEMPLATE_PART_TEXT, .text = p->text};
                PUSH(&parts, part);
            } else {
                struct template_part part = {TEMPLATE_PART_EXPR, .expr = subst_expr_expr(&p->expr, s)};
                PUSH(&parts, part);
            }
        }
        return (struct expr){EXPR_TEMPLATE, .template = {parts, e->template.span}};
    }
    case EXPR_LIST: {
        struct expr_list items = {};
        EACH (x, e->list.items)
            PUSH(&items, subst_expr_expr(x, s));
        return (struct expr){EXPR_LIST, .list = {items, e->list.span}};
    }
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        return expr_clone(e);
    }
    UNREACHABLE("an expression is one of the listed kinds");
}

// subst.rs:284-517
struct expr subst_expr_slice(const struct expr *e, struct subst_slice *s) {
    if (!s->map.count && !s->binders.count)
        return expr_clone(e);
    switch (e->kind) {
    case EXPR_IDENT: {
        struct subst_replacement_option r = subst_slice_get(s, e->ident.name);
        if (!r.some)
            return expr_clone(e);
        // Renaming a child state does not move its reference to the use site. Keep the
        // expression's source span for diagnostics.
        return (struct expr){EXPR_IDENT, .ident = {r.value.name, e->ident.span}};
    }
    case EXPR_CALL:
        return subst_call_slice(e, s);
    case EXPR_MEMBER:
        return (struct expr){EXPR_MEMBER, .member = {BOX(subst_expr_slice(e->member.base, s)),
                                                     e->member.field, e->member.span}};
    case EXPR_RECORD_UPDATE: {
        struct expr base = subst_expr_slice(e->record_update.base, s);
        struct expr_list fields = {};
        EACH (f, e->record_update.fields)
            PUSH(&fields, subst_expr_slice(f, s));
        return (struct expr){EXPR_RECORD_UPDATE, .record_update = {BOX(base), fields, e->record_update.span}};
    }
    case EXPR_TYPED:
        return (struct expr){EXPR_TYPED, .typed = {BOX(subst_expr_slice(e->typed.value, s)),
                                                   type_expr_clone(&e->typed.type), e->typed.span}};
    case EXPR_NAMED_ARG:
        return (struct expr){EXPR_NAMED_ARG,
                             .named_arg = {e->named_arg.name, BOX(subst_expr_slice(e->named_arg.value, s)),
                                           e->named_arg.span}};
    case EXPR_SOME:
        return (struct expr){EXPR_SOME, .some = {BOX(subst_expr_slice(e->some.value, s)), e->some.span}};
    case EXPR_UNARY:
        return (struct expr){
            EXPR_UNARY, .unary = {e->unary.op, BOX(subst_expr_slice(e->unary.operand, s)), e->unary.span}};
    case EXPR_BINARY: {
        struct expr left = subst_expr_slice(e->binary.left, s);
        struct expr right = subst_expr_slice(e->binary.right, s);
        return (struct expr){EXPR_BINARY, .binary = {e->binary.op, BOX(left), BOX(right), e->binary.span}};
    }
    case EXPR_TERNARY: {
        struct expr condition = subst_expr_slice(e->ternary.condition, s);
        // A use that chooses a size with a literal leaves only that size.
        if (sizing_is_choice(e)) {
            struct bool_option settled = class_eval_const_bool(&condition);
            if (settled.some)
                return subst_expr_slice(settled.value ? e->ternary.yes : e->ternary.no, s);
        }
        struct expr yes = subst_expr_slice(e->ternary.yes, s);
        struct expr no = subst_expr_slice(e->ternary.no, s);
        return (struct expr){EXPR_TERNARY, .ternary = {BOX(condition), BOX(yes), BOX(no), e->ternary.span}};
    }
    case EXPR_MATCH: {
        struct expr subject = subst_expr_slice(e->match.subject, s);
        struct expr none_value = subst_expr_slice(e->match.none, s);
        struct slice var = subst_slice_enter(s, e->match.var, expr_occurs, e->match.some);
        struct expr some_value = subst_expr_slice(e->match.some, s);
        subst_slice_leave(s);
        return (struct expr){EXPR_MATCH,
                             .match = {BOX(subject), var, BOX(some_value), BOX(none_value), e->match.span}};
    }
    case EXPR_PARSE_ID:
        return (struct expr){EXPR_PARSE_ID,
                             .parse_id = {e->parse_id.entity, e->parse_id.carrier,
                                          BOX(subst_expr_slice(e->parse_id.expr, s)), e->parse_id.span}};
    case EXPR_ENUM_VARIANT: {
        struct expr_list args = {};
        EACH (a, e->enum_variant.args)
            PUSH(&args, subst_expr_slice(a, s));
        return (struct expr){
            EXPR_ENUM_VARIANT,
            .enum_variant = {e->enum_variant.enum_name, e->enum_variant.variant, args, e->enum_variant.span}};
    }
    case EXPR_OUTCOME_IS: {
        const struct expr *subject = e->outcome_is.subject;
        if (subject->kind == EXPR_IDENT) {
            struct slice_option lifted = subst_slice_resource_name(s, subject->ident.name);
            if (lifted.some) {
                struct expr target = {EXPR_IDENT, .ident = {lifted.value, subject->ident.span}};
                return (struct expr){EXPR_OUTCOME_IS,
                                     .outcome_is = {BOX(target), e->outcome_is.variant, e->outcome_is.span}};
            }
        }
        return (struct expr){EXPR_OUTCOME_IS, .outcome_is = {BOX(subst_expr_slice(subject, s)),
                                                             e->outcome_is.variant, e->outcome_is.span}};
    }
    case EXPR_ENUM_MATCH: {
        struct expr subject = subst_expr_slice(e->enum_match.subject, s);
        struct outcome_subject *outcome =
            e->enum_match.outcome ? subst_outcome_subject_slice(e->enum_match.outcome, s) : nullptr;
        struct enum_match_arm_list arms = {};
        EACH (arm, e->enum_match.arms) {
            struct arm_scope scope = {&arm->body, &arm->pattern};
            struct match_pattern_size_pair pattern =
                subst_pattern_slice(&arm->pattern, s, arm_occurs, &scope);
            struct expr body = subst_expr_slice(&arm->body, s);
            for (size_t k = 0; k < pattern.second; k++)
                subst_slice_leave(s);
            struct enum_match_arm out = {pattern.first, body, arm->span};
            PUSH(&arms, out);
        }
        return (struct expr){EXPR_ENUM_MATCH,
                             .enum_match = {BOX(subject), outcome, arms, e->enum_match.span}};
    }
    case EXPR_LET: {
        struct expr value = subst_expr_slice(e->let.value, s);
        struct slice name = subst_slice_enter(s, e->let.name, expr_occurs, e->let.body);
        struct expr body = subst_expr_slice(e->let.body, s);
        subst_slice_leave(s);
        return (struct expr){EXPR_LET, .let = {name, BOX(value), BOX(body), e->let.span}};
    }
    case EXPR_ARROW: {
        struct slice_list params = {};
        EACH (p, e->arrow.params) {
            struct slice spelled = subst_slice_enter(s, *p, arrow_occurs, (void *)e);
            PUSH(&params, spelled);
        }
        struct expr body = subst_expr_slice(e->arrow.body, s);
        for (uint32_t i = 0; i < e->arrow.params.count; i++)
            subst_slice_leave(s);
        return (struct expr){EXPR_ARROW, .arrow = {params, BOX(body), e->arrow.span}};
    }
    case EXPR_TEMPLATE: {
        struct template_part_list parts = {};
        EACH (p, e->template.parts) {
            if (p->kind == TEMPLATE_PART_TEXT) {
                struct template_part part = {TEMPLATE_PART_TEXT, .text = p->text};
                PUSH(&parts, part);
            } else {
                struct template_part part = {TEMPLATE_PART_EXPR, .expr = subst_expr_slice(&p->expr, s)};
                PUSH(&parts, part);
            }
        }
        return (struct expr){EXPR_TEMPLATE, .template = {parts, e->template.span}};
    }
    case EXPR_LIST: {
        struct expr_list items = {};
        EACH (x, e->list.items)
            PUSH(&items, subst_expr_slice(x, s));
        return (struct expr){EXPR_LIST, .list = {items, e->list.span}};
    }
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        return expr_clone(e);
    }
    UNREACHABLE("an expression is one of the listed kinds");
}
