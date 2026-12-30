// contract/lower/src/expr.rs
#include "lower.h"

static bool expr_callback_body(struct lower_lowerer *l, struct asm_ *asm_, enum opcode op,
                               struct types_ty listed, const struct expr *callback,
                               const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                               struct lower_error *error);

// The opcode of an arithmetic or comparison operator; `+` on strings concatenates.
static enum opcode binary_opcode(enum bin_op op, const struct types_ty *ta) {
    switch (op) {
    case BIN_OP_ADD:
        return types_ty_is_string(ta) ? OPCODE_CONCAT : OPCODE_ADD;
    case BIN_OP_SUB:
        return OPCODE_SUB;
    case BIN_OP_MUL:
        return OPCODE_MUL;
    case BIN_OP_DIV:
        return OPCODE_DIV;
    case BIN_OP_REM:
        return OPCODE_REM;
    case BIN_OP_EQ:
        return OPCODE_EQ;
    case BIN_OP_NE:
        return OPCODE_NE;
    case BIN_OP_LT:
        return OPCODE_LT;
    case BIN_OP_LE:
        return OPCODE_LE;
    case BIN_OP_GT:
        return OPCODE_GT;
    case BIN_OP_GE:
        return OPCODE_GE;
    case BIN_OP_AND:
    case BIN_OP_OR:
        break;
    }
    UNREACHABLE("`&&` and `||` are compiled apart");
}

// expr.rs:990-1073
bool expr_compile_binary(struct lower_lowerer *l, struct asm_ *asm_, enum bin_op op, const struct expr *a,
                         const struct expr *b, struct value_scope ValueScope, struct types_ty *out,
                         struct lower_error *error) {
    const struct types_scope *scope = ValueScope.first;
    uint16_t *locals = ValueScope.second;
    bool motion = ValueScope.third;
    struct types_ty ignored;
    if (op == BIN_OP_AND || op == BIN_OP_OR) {
        // Short-circuit: evaluate `a`; if it decides, keep it.
        if (!expr_compile(l, asm_, a, scope, locals, &ignored, error))
            return false;
        struct label end = asm__label(asm_);
        struct label other = asm__label(asm_);
        // Stack: [a]. Duplicate by re-evaluating is wrong (effects are none, but cost);
        // instead branch on a copy via BindLocal/LoadLocal.
        asm__bind_local(asm_);
        asm__load_local(asm_, *locals);
        if (op == BIN_OP_OR)
            asm__simple(asm_, OPCODE_NOT);
        asm__jump_if_false(asm_, other);
        asm__drop_local(asm_);
        if (!expr_compile(l, asm_, b, scope, locals, &ignored, error))
            return false;
        asm__jump(asm_, end);
        asm__place(asm_, other);
        asm__load_local(asm_, *locals);
        asm__drop_local(asm_);
        asm__place(asm_, end);
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
        return true;
    }
    struct types_ty ta;
    if (!expr_compile_value(l, asm_, a, scope, locals, motion && op == BIN_OP_ADD, &ta, error))
        return false;
    bool cross_a_to_str = false;
    if ((op == BIN_OP_EQ || op == BIN_OP_NE) && ta.kind == TYPES_TY_ID
        && ta.id.carrier == ID_CARRIER_NUMBER) {
        struct types_ty inferred;
        struct type_error probe_error;
        cross_a_to_str = inference_infer(b, scope, &l->types->shapes, &inferred, &probe_error)
                         && inferred.kind == TYPES_TY_ID && inferred.id.carrier == ID_CARRIER_STRING;
    }
    if (cross_a_to_str)
        asm__call(asm_, STDLIB_TO_STRING);
    struct types_ty tb;
    if (!expr_compile_value(l, asm_, b, scope, locals, motion && op == BIN_OP_ADD, &tb, error))
        return false;
    if (op == BIN_OP_EQ || op == BIN_OP_NE) {
        if (l->sites)
            sites_compare_events(l->sites, &ta, &tb, &l->types->shapes, expr_span(a));
    }
    if ((op == BIN_OP_EQ || op == BIN_OP_NE) && ta.kind == TYPES_TY_ID && ta.id.carrier == ID_CARRIER_STRING
        && tb.kind == TYPES_TY_ID && tb.id.carrier == ID_CARRIER_NUMBER)
        asm__call(asm_, STDLIB_TO_STRING);
    asm__simple(asm_, binary_opcode(op, &ta));
    bool arithmetic =
        op == BIN_OP_ADD || op == BIN_OP_SUB || op == BIN_OP_MUL || op == BIN_OP_DIV || op == BIN_OP_REM;
    if (!arithmetic)
        *out = (struct types_ty){.kind = TYPES_TY_BOOL};
    else if (op == BIN_OP_ADD && types_ty_is_string(&ta) && types_ty_is_string(&tb))
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
    else if (ta.kind == TYPES_TY_NUMBER && tb.kind == TYPES_TY_NUMBER)
        *out = (struct types_ty){.kind = TYPES_TY_NUMBER};
    else
        *out = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    return true;
}

// expr.rs:1076-1137
bool expr_compile_ternary(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                          const struct expr *c, const struct expr *a, const struct expr *b,
                          struct value_scope ValueScope, struct types_ty *out, struct lower_error *error) {
    const struct types_scope *scope = ValueScope.first;
    uint16_t *locals = ValueScope.second;
    bool motion = ValueScope.third;
    struct types_ty ignored;
    if (!expr_compile(l, asm_, c, scope, locals, &ignored, error))
        return false;
    const struct expr *key = e;
    bool is_outer = !expr_ref_types_ty_option_map_has(l->fn_budget.ternary_types, key);
    struct types_ty_option want = {};
    if (is_outer) {
        struct types_ty found;
        struct type_error probe_error;
        struct types_ty_option inferred = {};
        if (inference_infer_recording_ternaries(e, scope, &l->types->shapes, &l->fn_budget.ternary_types,
                                                &found, &probe_error))
            inferred = (struct types_ty_option){true, found};
        expr_ref_types_ty_option_map_put(&l->fn_budget.ternary_types, key, types_ty_option_clone(inferred));
        want = inferred;
    } else {
        struct types_ty_option *memo = expr_ref_types_ty_option_map_get(l->fn_budget.ternary_types, key);
        if (memo)
            want = types_ty_option_clone(*memo);
    }
    struct label otherwise = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__jump_if_false(asm_, otherwise);
    struct types_ty ta;
    if (!expr_compile_value(l, asm_, a, scope, locals, motion, &ta, error)) {
        if (is_outer)
            l->fn_budget.ternary_types.count = 0;
        return false;
    }
    if (want.some)
        tagged_enums_coerce_id(asm_, &ta, &want.value);
    asm__jump(asm_, end);
    asm__place(asm_, otherwise);
    struct types_ty tb;
    if (!expr_compile_value(l, asm_, b, scope, locals, motion, &tb, error)) {
        if (is_outer)
            l->fn_budget.ternary_types.count = 0;
        return false;
    }
    if (want.some)
        tagged_enums_coerce_id(asm_, &tb, &want.value);
    asm__place(asm_, end);
    if (is_outer)
        l->fn_budget.ternary_types.count = 0;
    if (want.some) {
        *out = want.value;
        return true;
    }
    struct types_ty_option unified = types_ty_unify(&ta, &tb);
    *out = unified.some ? unified.value : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    return true;
}

// expr.rs:1140-1174
bool expr_compile_opt_match(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *subject,
                            struct slice var, const struct expr *some, const struct expr *none,
                            struct value_scope ValueScope, struct types_ty *out, struct lower_error *error) {
    const struct types_scope *scope = ValueScope.first;
    uint16_t *locals = ValueScope.second;
    bool motion = ValueScope.third;
    struct types_ty subject_ty;
    if (!expr_compile(l, asm_, subject, scope, locals, &subject_ty, error))
        return false;
    struct types_ty bound_ty =
        subject_ty.kind == TYPES_TY_OPTION ? *subject_ty.option : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    struct label is_none = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__jump_if_none(asm_, is_none);
    asm__simple(asm_, OPCODE_UNWRAP);
    asm__bind_local(asm_);
    uint16_t index;
    if (!error_next_local(locals, expr_span(subject), &index, error))
        return false;
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {var, {.kind = REF_LOCAL, .local = index}, bound_ty});
    types_scope_push(&inner, names);
    struct types_ty ta;
    if (!expr_compile_value(l, asm_, some, &inner, locals, motion, &ta, error))
        return false;
    *locals -= 1;
    asm__drop_local(asm_);
    asm__jump(asm_, end);
    asm__place(asm_, is_none);
    asm__simple(asm_, OPCODE_POP);
    struct types_ty tb;
    if (!expr_compile_value(l, asm_, none, scope, locals, motion, &tb, error))
        return false;
    asm__place(asm_, end);
    struct types_ty_option unified = types_ty_unify(&ta, &tb);
    *out = unified.some ? unified.value : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    return true;
}

// expr.rs:1177-1196
bool expr_compile_let(struct lower_lowerer *l, struct asm_ *asm_, struct slice name, const struct expr *value,
                      const struct expr *body, struct value_scope ValueScope, struct types_ty *out,
                      struct lower_error *error) {
    const struct types_scope *scope = ValueScope.first;
    uint16_t *locals = ValueScope.second;
    bool motion = ValueScope.third;
    // Evaluated once, then read from the locals stack, as an inline
    // `match` binds its value.
    struct types_ty ty;
    if (!expr_compile(l, asm_, value, scope, locals, &ty, error))
        return false;
    asm__bind_local(asm_);
    uint16_t index;
    if (!error_next_local(locals, expr_span(value), &index, error))
        return false;
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_let(&inner, name, index, ty);
    if (!expr_compile_value(l, asm_, body, &inner, locals, motion, out, error))
        return false;
    *locals -= 1;
    asm__drop_local(asm_);
    return true;
}

// expr.rs:1209-1242
/// `sortBy(list, callback, direction?)` (@ref LLP 1116.016 §5): the list
/// bound as the next local, then the roster's `sortBy` on that list, its keys
/// (a `Map` of the callback over it) and whether it is descending:
///
/// ```text
/// <list> BindLocal; LoadLocal n; LoadLocal n; Map end <key> end:
/// Bool desc; Call sortBy; DropLocal
/// ```
///
/// So each key is computed once, on the `Map`'s list step, and the call
/// orders the items without running code.
bool expr_sort_by(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *list,
                  const struct expr *callback, struct expr_list rest, const struct types_scope *scope,
                  uint16_t *locals, struct types_ty *out, struct lower_error *error) {
    bool descending = false;
    bool one_text = rest.count == 1 && rest.at[0].kind == EXPR_STR;
    if (rest.count == 0) {
        descending = false;
    } else if (one_text && slice_is(rest.at[0].str.text, "asc")) {
        descending = false;
    } else if (one_text && slice_is(rest.at[0].str.text, "desc")) {
        descending = true;
    } else {
        return error_err(TEXT("lower-sort-direction"),
                         TEXT("the direction of `sortBy` is `\"asc\"` or `\"desc\"`"), expr_span(callback),
                         error);
    }
    struct types_ty listed;
    if (!expr_compile(l, asm_, list, scope, locals, &listed, error))
        return false;
    asm__bind_local(asm_);
    uint16_t at;
    if (!error_next_local(locals, expr_span(list), &at, error))
        return false;
    asm__load_local(asm_, at);
    asm__load_local(asm_, at);
    struct types_ty keys;
    bool mapped = expr_callback_body(l, asm_, OPCODE_MAP, types_ty_clone(&listed), callback, scope, locals,
                                     &keys, error);
    *locals -= 1;
    if (!mapped)
        return false;
    asm__bool(asm_, descending);
    asm__call(asm_, STDLIB_SORT_BY);
    asm__drop_local(asm_);
    *out = listed;
    return true;
}

// expr.rs:1247-1268
/// `map(list, callback)` or `filter(list, callback)` (LLP 1017.003 D5):
/// the list, then `Map`/`Filter` with the callback's body inline, the item
/// and its index the next two locals, which the VM binds for each run.
bool expr_callback_call(struct lower_lowerer *l, struct asm_ *asm_, enum stdlib f, const struct expr *list,
                        const struct expr *callback, const struct types_scope *scope, uint16_t *locals,
                        struct types_ty *out, struct lower_error *error) {
    struct types_ty listed;
    if (!expr_compile(l, asm_, list, scope, locals, &listed, error))
        return false;
    enum opcode op = f == STDLIB_MAP ? OPCODE_MAP : OPCODE_FILTER;
    struct types_ty result;
    if (!expr_callback_body(l, asm_, op, types_ty_clone(&listed), callback, scope, locals, &result, error))
        return false;
    if (f == STDLIB_MAP)
        *out = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(result)};
    else
        *out = listed;
    return true;
}

// expr.rs:1272-1317
// `op` (`Map` or `Filter`) over the list on the stack, of type `listed`, with `callback`'s body
// inline: the type of what the body leaves.
static bool expr_callback_body(struct lower_lowerer *l, struct asm_ *asm_, enum opcode op,
                               struct types_ty listed, const struct expr *callback,
                               const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                               struct lower_error *error) {
    if (callback->kind != EXPR_ARROW)
        return error_err(TEXT("lower-arrow-position"), TEXT("a callback is an arrow function"),
                         expr_span(callback), error);
    struct slice_list params = callback->arrow.params;
    const struct expr *body = callback->arrow.body;
    struct syntax_span span = callback->arrow.span;
    struct types_ty item = {.kind = TYPES_TY_UNKNOWN};
    if (listed.kind == TYPES_TY_LIST)
        item = types_ty_clone(listed.list);
    else if (listed.kind == TYPES_TY_BOUNDED_LIST)
        item = types_ty_clone(listed.bounded_list.item);
    if (params.count > 2)
        return error_err(TEXT("lower-arrow-parameters"), TEXT("a callback takes the item and its index"),
                         span, error);
    struct label end = asm__label(asm_);
    asm__each_item(asm_, op, end);
    uint16_t base;
    if (!error_next_local(locals, span, &base, error))
        return false;
    uint16_t next;
    if (!error_next_local(locals, span, &next, error))
        return false;
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    for (uint32_t i = 0; i < params.count; i++)
        PUSH(&names, {params.at[i],
                      {.kind = REF_LOCAL, .local = base + i},
                      i == 0 ? item : (struct types_ty){.kind = TYPES_TY_NUMBER}});
    types_scope_push(&inner, names);
    struct types_ty result;
    bool compiled = expr_compile(l, asm_, body, &inner, locals, &result, error);
    *locals -= 2;
    if (!compiled)
        return false;
    asm__place(asm_, end);
    *out = result;
    return true;
}

// expr.rs:1319-1326
struct types_ty expr_concat_type(const struct types_ty *a, const struct types_ty *b, bool track_maxima) {
    struct types_ty_option joined = track_maxima ? types_ty_concatenated(a, b) : types_ty_unify(a, b);
    return joined.some ? joined.value : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// expr.rs:1338-1342
// The refusal for a count past `u32::MAX` is left out: a list cannot grow that far here.
bool expr_members(size_t count, struct syntax_span span, uint32_t *out, struct lower_error *error) {
    (void)span;
    (void)error;
    *out = (uint32_t)count;
    return true;
}
