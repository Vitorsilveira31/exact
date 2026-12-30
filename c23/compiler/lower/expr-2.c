// contract/lower/src/expr.rs
#include "lower.h"

struct param_operand_context {
    struct slice name;
    uint32_t index;
};

static struct slice param_operand_what(void *context, uint64_t most) {
    const struct param_operand_context *c = context;
    return format("`{}` is parameter {}, past the {} an instruction reads: give the action fewer parameters, "
                  "or pass a record",
                  c->name, c->index, most);
}

static bool template_part_literal(const struct template_part *part) {
    if (part->kind == TEMPLATE_PART_TEXT || part->expr.kind == EXPR_STR)
        return true;
    return part->expr.kind == EXPR_NUMBER && isfinite(part->expr.number.value);
}

static bool template_all_literal(struct template_part_list parts) {
    EACH (part, parts)
        if (!template_part_literal(part))
            return false;
    return true;
}

// expr.rs:386-401
bool expr_compile_list(struct lower_lowerer *l, struct asm_ *asm_, struct expr_list items,
                       struct syntax_span span, const struct types_scope *scope, uint16_t *locals,
                       struct types_ty *out, struct lower_error *error) {
    struct types_ty item = {.kind = TYPES_TY_UNKNOWN};
    EACH (x, items) {
        struct types_ty t;
        TRY(expr_compile(l, asm_, x, scope, locals, &t, error));
        struct types_ty_option unified = types_ty_unify(&item, &t);
        item = unified.some ? unified.value : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    }
    uint32_t members;
    TRY(expr_members(items.count, span, &members, error));
    asm__list(asm_, members);
    *out = (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(item)};
    return true;
}

// expr.rs:404-441
bool expr_compile_member(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                         const struct expr *obj, struct slice field, struct syntax_span span,
                         struct value_scope ValueScope, struct types_ty *out, struct lower_error *error) {
    const struct types_scope *scope = ValueScope.first;
    uint16_t *locals = ValueScope.second;
    struct syntax_span_option site = types_shapes_write_id_site(&l->types->shapes, e);
    if (site.some) {
        struct u32_option local = types_scope_write_id(scope, site.value);
        if (!local.some)
            return error_err(
                TEXT("lower-unknown-name"),
                TEXT("read a write result's `id` after a named origin `add` in the same action block"),
                expr_span(obj), error);
        asm__load_local(asm_, (uint16_t)local.value);
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    struct types_ty t;
    TRY(expr_compile(l, asm_, obj, scope, locals, &t, error));
    if (t.kind == TYPES_TY_RECORD && l->sites)
        sites_read_event_field(l->sites, t.record, field, span,
                               (struct expr_ref_types_scope_ref_pair_option){true, {obj, scope}});
    struct size_types_ty_ref_pair_option member = types_shapes_member(&l->types->shapes, &t, field);
    if (!member.some) {
        if (t.kind != TYPES_TY_RECORD)
            return error_err(TEXT("lower-not-a-record"), format("`{}` has no fields", types_ty_text(&t)),
                             span, error);
        return error_err(TEXT("lower-unknown-field"), format("`{}` has no field `{}`", t.record, field), span,
                         error);
    }
    struct types_ty ty = types_ty_clone(member.value.second);
    uint16_t operand;
    TRY(records_field_operand(member.value.first, field, span, &operand, error));
    asm__field(asm_, operand);
    *out = ty;
    return true;
}

// expr.rs:444-458
bool expr_compile_typed(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *value,
                        const struct type_expr *ty, struct syntax_span span, struct value_scope ValueScope,
                        struct types_ty *out, struct lower_error *error) {
    struct types_ty t;
    TRY(expr_compile_value(l, asm_, value, ValueScope.first, ValueScope.second, ValueScope.third, &t, error));
    struct type_error e;
    if (!types_ascribe(&t, value, ty, &l->types->shapes, span, ValueScope.first, out, &e)) {
        *error = (struct lower_error){e.id, e.message, e.span};
        return false;
    }
    return true;
}

// expr.rs:462-496
bool expr_compile_name(struct lower_lowerer *l, struct asm_ *asm_, struct slice name, struct syntax_span span,
                       const struct types_scope *scope, struct types_ty *out, struct lower_error *error) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    if (!found.some) {
        if (types_shapes_data(&l->types->shapes, name))
            return lower_lowerer_emit_static_data_ref(l, asm_, name, span, out, error);
        return error_err(TEXT("lower-unknown-name"), format("unknown name `{}`", name), span, error);
    }
    struct ref reference = found.value.first;
    switch (reference.kind) {
    case REF_SLOT:
        asm__load_slot(asm_, l->slots.at[reference.slot]);
        break;
    case REF_DERIVE:
        asm__load_derive(asm_, l->derives.at[reference.derive]);
        break;
    case REF_RESOURCE:
        asm__load_resource(asm_, l->resources.at[reference.resource]);
        break;
    case REF_MUTATION:
        asm__load_slot(asm_, l->mutation_slots.at[reference.mutation]);
        break;
    case REF_PARAM: {
        struct param_operand_context context = {name, reference.param};
        TRY(error_operand(reference.param, span, param_operand_what, &context, error));
        asm__load_param(asm_, (uint16_t)reference.param);
        break;
    }
    case REF_ITEM:
        asm__load_item(asm_, (uint16_t)reference.item);
        break;
    case REF_INDEX:
        asm__load_index(asm_, (uint16_t)reference.index);
        break;
    case REF_BOUND:
        asm__load_bound(asm_, (uint16_t)reference.bound);
        break;
    case REF_LOCAL:
        asm__load_local(asm_, (uint16_t)reference.local);
        break;
    case REF_PROP: {
        struct u32_option id = {};
        if (reference.prop < l->components.active_props.count)
            id = l->components.active_props.at[reference.prop];
        if (!id.some)
            return error_err(TEXT("lower-prop-in-root"),
                             format("`{}` is a prop; props are inlined away", name), span, error);
        asm__load_derive(asm_, id.value);
        break;
    }
    case REF_ACTION:
        return error_err(TEXT("lower-action-as-value"),
                         format("`{}` is an action, not a value", calls_shown(name)), span, error);
    }
    *out = types_ty_clone(found.value.second);
    return true;
}

// expr.rs:500-548
bool expr_compile_template(struct lower_lowerer *l, struct asm_ *asm_, struct template_part_list parts,
                           const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                           struct lower_error *error) {
    // Expanded component props can leave a wholly literal template. Use
    // the evaluator's number spelling so it links as the same static text.
    if (template_all_literal(parts)) {
        struct builder text = {};
        EACH (part, parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                put(&text, part->text);
            else if (part->expr.kind == EXPR_STR)
                put(&text, part->expr.str.text);
            else if (part->expr.kind == EXPR_NUMBER)
                js_push_js(part->expr.number.value, &text);
            else
                UNREACHABLE("entered unreachable code");
        }
        asm__str(asm_, plan_builder_str(&l->b, built(&text)));
        *out = (struct types_ty){.kind = TYPES_TY_STRING};
        return true;
    }
    bool first = true;
    EACH (p, parts) {
        if (p->kind == TEMPLATE_PART_TEXT) {
            struct str_id id = plan_builder_str(&l->b, p->text);
            asm__str(asm_, id);
        } else {
            struct types_ty x;
            TRY(expr_compile(l, asm_, &p->expr, scope, locals, &x, error));
            if (!types_ty_is_string(&x))
                asm__call(asm_, STDLIB_TO_STRING);
        }
        if (!first)
            asm__simple(asm_, OPCODE_CONCAT);
        first = false;
    }
    if (parts.count == 0) {
        struct str_id id = plan_builder_str(&l->b, TEXT(""));
        asm__str(asm_, id);
    }
    *out = (struct types_ty){.kind = TYPES_TY_STRING};
    return true;
}

// expr.rs:550-565
struct ref_types_ty_ref_pair_option expr_immutable_binding(struct lower_lowerer *l, const struct expr *arg,
                                                           const struct types_scope *scope, uint16_t locals) {
    if (arg->kind != EXPR_IDENT)
        return (struct ref_types_ty_ref_pair_option){};
    struct ref_types_ty_ref_pair_option binding = types_scope_lookup(scope, arg->ident.name);
    if (!binding.some)
        return (struct ref_types_ty_ref_pair_option){};
    const struct ref *reference = &binding.value.first;
    if (reference->kind == REF_PARAM && l->origin == nullptr && reference->param <= UINT16_MAX)
        return binding;
    if (reference->kind == REF_LOCAL && reference->local < locals)
        return binding;
    return (struct ref_types_ty_ref_pair_option){};
}

// expr.rs:567-590
bool expr_argument_local(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *arg,
                         const struct types_ty *want, const struct types_scope *scope, uint16_t *locals,
                         struct ref *out, struct lower_error *error) {
    struct types_ty have;
    struct types_ty_option prepared;
    TRY(expr_prepare_value(l, asm_, arg, scope, &prepared, error));
    if (prepared.some) {
        have = prepared.value;
    } else {
        // Reading a slot or changing an ID carrier still needs a binding.
        struct ref_types_ty_ref_pair_option binding = expr_immutable_binding(l, arg, scope, *locals);
        if (binding.some && types_ty_equal(binding.value.second, want)) {
            *out = binding.value.first;
            return true;
        }
        TRY(expr_emit(l, asm_, arg, scope, locals, false, &have, error));
    }
    tagged_enums_coerce_id(asm_, &have, want);
    asm__bind_local(asm_);
    uint16_t i;
    TRY(error_next_local(locals, expr_span(arg), &i, error));
    *out = (struct ref){.kind = REF_LOCAL, .local = i};
    return true;
}
