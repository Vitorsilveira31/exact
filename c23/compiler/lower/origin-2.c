// contract/lower/src/origin.rs
#include "lower.h"

static bool lower_lowerer_origin_record(struct lower_lowerer *self, const struct expr *expr,
                                        const struct collection_decl *decl, uint32_t ty, bool without_key,
                                        const struct types_scope *scope, uint16_t locals,
                                        struct plan_code *out, struct lower_error *error);
static bool lower_lowerer_origin_set(struct lower_lowerer *self, struct expr_list args,
                                     const struct types_scope *scope, uint16_t locals, struct plan_code *out,
                                     struct lower_error *error);

// origin.rs:430-443
bool lower_lowerer_origin_subject(struct lower_lowerer *self, const struct expr *list,
                                  const struct types_scope *scope, uint16_t locals,
                                  struct plan_code_types_ty_pair *out, struct lower_error *error) {
    if (self->origin && origin_state_is_window(self->origin, list)) {
        struct types_ty ty = {TYPES_TY_LIST, .list = BOX((struct types_ty){
                                                 TYPES_TY_RECORD, .record = self->origin->decl.shape})};
        struct asm_ empty = asm__new();
        asm__list(&empty, 0);
        *out = (struct plan_code_types_ty_pair){plan_builder_code(&self->b, empty), ty};
        return true;
    }
    return lower_lowerer_typed_code(self, list, scope, locals, out, error);
}

// origin.rs:445-491
struct types_ty_option lower_lowerer_origin_status(struct lower_lowerer *self, struct asm_ *asm_,
                                                   struct slice name, struct expr_list args,
                                                   const struct types_scope *scope) {
    struct origin_state *origin = self->origin;
    if (!origin || !slice_in(name, "pending", "current", "failed", "failure"))
        return (struct types_ty_option){};
    if (args.count != 1 || args.at[0].kind != EXPR_IDENT)
        return (struct types_ty_option){};
    struct status_ref_option status =
        types_scope_status_ref(scope, args.at[0].ident.name, args.at[0].ident.span, &self->types->shapes);
    if (!status.some)
        return (struct types_ty_option){};
    uint32_t slot;
    switch (status.value.kind) {
    case STATUS_REF_COLLECTION: {
        if (!origin->statuses.some)
            return (struct types_ty_option){};
        struct u32_u32_u32_triple statuses = origin->statuses.value;
        if (slice_is(name, "pending"))
            slot = statuses.first;
        else if (slice_is(name, "current"))
            slot = statuses.second;
        else
            slot = statuses.third;
        break;
    }
    case STATUS_REF_WRITE: {
        struct u32_u32_pair *outcome = syntax_span_u32_u32_pair_map_get(origin->outcomes, status.value.write);
        if (!outcome)
            return (struct types_ty_option){};
        slot = slice_is(name, "pending") ? outcome->first : outcome->second;
        break;
    }
    default:
        return (struct types_ty_option){};
    }
    asm__load_slot(asm_, slot);
    if (slice_is(name, "failed"))
        asm__simple(asm__simple(asm_, OPCODE_NONE), OPCODE_NE);
    if (slice_is(name, "failure"))
        return (struct types_ty_option){true, origin_failure_type()};
    return (struct types_ty_option){true, {TYPES_TY_BOOL}};
}

// origin.rs:493-559
bool lower_lowerer_origin_write(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args,
                                struct syntax_span at, const struct types_scope *scope, uint16_t locals,
                                bool bind_id, struct lower_error *error) {
    struct origin_state *origin = self->origin;
    if (!origin)
        UNREACHABLE("the write selected its collection");
    const struct collection_write *write = syntax_span_collection_write_map_get(origin->writes, at);
    if (!write)
        UNREACHABLE("the write has its collection entry");
    struct u32_u32_pair *found = syntax_span_u32_u32_pair_map_get(origin->outcomes, at);
    bool bound = found != nullptr;
    struct u32_u32_pair binding = found ? *found : (struct u32_u32_pair){};
    uint32_t action = origin->action;
    enum collection_operation operation;
    switch (write->op) {
    case COLLECTION_OP_ADD:
        operation = COLLECTION_OPERATION_ADD;
        break;
    case COLLECTION_OP_PUT:
        operation = COLLECTION_OPERATION_PUT;
        break;
    case COLLECTION_OP_REMOVE:
        operation = COLLECTION_OPERATION_REMOVE;
        break;
    case COLLECTION_OP_SET:
        operation = COLLECTION_OPERATION_SET;
        break;
    }
    struct plan_code argument;
    switch (operation) {
    case COLLECTION_OPERATION_ADD:
    case COLLECTION_OPERATION_PUT: {
        if (!origin->types.some)
            UNREACHABLE("the collection shape is lowered first");
        bool without_key = operation == COLLECTION_OPERATION_ADD;
        uint32_t ty = origin->types.value.first;
        if (without_key) {
            if (!origin->types.value.third.some)
                UNREACHABLE("add has a keyless type");
            ty = origin->types.value.third.value;
        }
        TRY(lower_lowerer_origin_record(self, &args.at[0], &origin->decl, ty, without_key, scope, locals,
                                        &argument, error));
        break;
    }
    case COLLECTION_OPERATION_SET:
        TRY(lower_lowerer_origin_set(self, args, scope, locals, &argument, error));
        break;
    case COLLECTION_OPERATION_REMOVE:
        TRY(lower_lowerer_expr_code(self, &args.at[0], scope, locals, &argument, error));
        break;
    }
    uint32_t statement_offset = asm__position(asm_);
    asm__simple(asm__simple(asm_, bound ? OPCODE_NONE : OPCODE_UNIT),
                bind_id ? OPCODE_BIND_LOCAL : OPCODE_POP);
    struct write_site site = {action,   statement_offset,        operation,
                              argument, {bound, binding.second}, {bound, binding.first}};
    PUSH(&origin->sites, site);
    if (self->sites)
        PUSH(&self->sites->writes, {statement_offset, at});
    return true;
}

// The last named argument from `from` on whose name is `name`: a map of the names keeps that one.
static const struct expr *origin_named_arg(struct expr_list args, uint32_t from, struct slice name) {
    for (uint32_t i = args.count; i > from; i--) {
        const struct expr *arg = &args.at[i - 1];
        if (arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, name))
            return arg->named_arg.value;
    }
    return nullptr;
}

// origin.rs:561-606
static bool lower_lowerer_origin_record(struct lower_lowerer *self, const struct expr *expr,
                                        const struct collection_decl *decl, uint32_t ty, bool without_key,
                                        const struct types_scope *scope, uint16_t locals,
                                        struct plan_code *out, struct lower_error *error) {
    if (expr->kind != EXPR_CALL)
        return error_err(TEXT("lower-collection-argument"),
                         TEXT("give the collection write a row constructor"), expr_span(expr), error);
    struct expr_list args = expr->call.args;
    const struct slice_types_ty_pair_list *shape =
        slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, decl->shape);
    if (!shape)
        UNREACHABLE("the collection shape is declared");
    struct slice_types_ty_pair_list fields = *shape;
    struct asm_ body = asm__new();
    EACH (field, fields) {
        if (without_key && slice_equal(field->first, decl->key))
            continue;
        const struct expr *arg = origin_named_arg(args, 0, field->first);
        if (!arg)
            return error_err(TEXT("lower-collection-argument"), format("supply the {} field", field->first),
                             expr_span(expr), error);
        struct types_ty have;
        TRY(expr_compile(self, &body, arg, scope, &locals, &have, error));
        tagged_enums_coerce_id(&body, &have, &field->second);
    }
    asm__record(&body, ty);
    *out = plan_builder_code(&self->b, body);
    return true;
}

struct origin_set_value {
    uint32_t number;
    const struct expr *value;
    struct types_ty ty;
};
LIST(origin_set_value_list, struct origin_set_value);

// origin.rs:614-725
// A record of the key, then the named fields in the row's order. The
// values are evaluated in the row's order, as a record literal's are, and
// packed key first. Naming every other field of a row whose key comes
// first builds the row itself.
static bool lower_lowerer_origin_set(struct lower_lowerer *self, struct expr_list args,
                                     const struct types_scope *scope, uint16_t locals, struct plan_code *out,
                                     struct lower_error *error) {
    struct origin_state *origin = self->origin;
    if (!origin)
        UNREACHABLE("the write selected its collection");
    if (!origin->types.some)
        UNREACHABLE("the collection shape is lowered first");
    if (!args.count)
        UNREACHABLE("a set write has a key argument");
    uint32_t shape = origin->types.value.first;
    uint32_t start = plan_type(plan_builder_plan(&self->b), shape)->fields.start;
    uint32_t key = origin->types.value.second - start;
    const struct slice_types_ty_pair_list *shape_fields =
        slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, origin->decl.shape);
    if (!shape_fields)
        UNREACHABLE("the collection shape is declared");
    struct slice_types_ty_pair_list fields = *shape_fields;
    // Values run in field order. Those before the key are held in locals
    // and loaded after it, so only they take locals.
    struct origin_set_value_list values = {};
    for (uint32_t number = 0; number < fields.count; number++) {
        const struct slice_types_ty_pair *field = &fields.at[number];
        const struct expr *value = number == key ? &args.at[0] : origin_named_arg(args, 1, field->first);
        if (value)
            PUSH(&values, {number, value, field->second});
    }
    uint32_t ahead = 0;
    while (ahead < values.count && values.at[ahead].number != key)
        ahead++;
    if (ahead == values.count)
        UNREACHABLE("the key is among the values");
    uint16_t base = locals;
    struct asm_ body = asm__new();
    for (uint32_t at = 0; at < values.count; at++) {
        const struct origin_set_value *v = &values.at[at];
        struct types_ty have;
        TRY(expr_compile(self, &body, v->value, scope, &locals, &have, error));
        tagged_enums_coerce_id(&body, &have, &v->ty);
        if (at < ahead) {
            asm__bind_local(&body);
            uint16_t bound;
            TRY(error_next_local(&locals, expr_span(v->value), &bound, error));
        } else if (at == ahead) {
            for (uint16_t held = base; held < locals; held++)
                asm__load_local(&body, held);
        }
    }
    for (uint32_t i = 0; i < ahead; i++)
        asm__drop_local(&body);
    struct u32_list numbers = {};
    PUSH(&numbers, key);
    EACH (v, values) {
        if (v->number != key)
            PUSH(&numbers, v->number);
    }
    uint32_t ty;
    bool whole = numbers.count == fields.count;
    for (uint32_t i = 0; whole && i < numbers.count; i++)
        whole = numbers.at[i] == i;
    if (whole) {
        ty = shape;
    } else if (u32_list_u32_map_get(origin->drafts, numbers)) {
        ty = *u32_list_u32_map_get(origin->drafts, numbers);
    } else {
        const struct plan *plan = plan_builder_plan(&self->b);
        struct slice_u32_pair_list draft = {};
        for (uint32_t i = 0; i < numbers.count; i++) {
            const struct fields_row *field = plan_field(plan, start + numbers.at[i]);
            PUSH(&draft, {plan_str(plan, field->name), field->ty});
        }
        ty = plan_builder_record(&self->b, TEXT("#collection-set"), draft);
        u32_list_u32_map_put(&origin->drafts, numbers, ty);
    }
    asm__record(&body, ty);
    *out = plan_builder_code(&self->b, body);
    return true;
}

// origin.rs:728-730
struct types_ty origin_failure_type(void) {
    struct types_ty *record = BOX((struct types_ty){TYPES_TY_RECORD, .record = TEXT("Failure")});
    return (struct types_ty){TYPES_TY_OPTION, .option = record};
}

// origin.rs:732-778
bool origin_write_bound(struct stmt_list body, struct syntax_span_collection_write_map writes, uint8_t count,
                        struct syntax_span_option call,
                        void (*named)(void *context, struct syntax_span, const struct collection_write *),
                        void *context, uint8_t *out, struct lower_error *error) {
    EACH (statement, body) {
        switch (statement->kind) {
        case STMT_IF: {
            uint8_t then_count, otherwise_count;
            TRY(origin_write_bound(statement->if_.then, writes, count, call, named, context, &then_count,
                                   error));
            TRY(origin_write_bound(statement->if_.otherwise, writes, count, call, named, context,
                                   &otherwise_count, error));
            count = then_count > otherwise_count ? then_count : otherwise_count;
            break;
        }
        case STMT_MATCH: {
            uint8_t some_count, none_count;
            TRY(origin_write_bound(statement->match.some.second, writes, count, call, named, context,
                                   &some_count, error));
            TRY(origin_write_bound(statement->match.none, writes, count, call, named, context, &none_count,
                                   error));
            count = some_count > none_count ? some_count : none_count;
            break;
        }
        case STMT_MATCH_ARMS: {
            uint8_t best = count;
            EACH (arm, statement->match_arms.arms) {
                uint8_t arm_count;
                TRY(origin_write_bound(arm->body, writes, count, call, named, context, &arm_count, error));
                best = arm_count > best ? arm_count : best;
            }
            count = best;
            break;
        }
        case STMT_CALL: {
            struct syntax_span_option inner = call;
            if (!inner.some)
                inner = (struct syntax_span_option){true, statement->call.span};
            uint8_t inner_count;
            TRY(origin_write_bound(statement->call.body, writes, count, inner, named, context, &inner_count,
                                   error));
            count = inner_count;
            break;
        }
        case STMT_COMMAND:
            if (!syntax_span_collection_write_map_has(writes, statement->command.span))
                break;
            if (count == 8)
                return error_err(TEXT("lower-collection-write-limit"),
                                 TEXT("an action can write at most eight points in one turn; split the turn"),
                                 call.some ? call.value : statement->command.span, error);
            named(context, statement->command.span,
                  syntax_span_collection_write_map_get(writes, statement->command.span));
            count++;
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
    *out = count;
    return true;
}
