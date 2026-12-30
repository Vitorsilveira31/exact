// contract/lower/src/selection.rs
#include "lower.h"

static struct attribute_arms_u8_list_pair_option authored_admit_attribute(
    struct authored *self, const struct plan *plan, struct bindings_row binding,
    const struct sites_origin *origin, struct bindings_row_list bindings, struct sites_origin_list origins,
    struct u16_set competing, struct u8_bindings_row_list_pair_list looks, const struct ast_attr *class,
    struct slice_ast_attr_list_map styles);
static struct size_option selection_jump_target(struct bytes_reader *code, enum opcode expected);

// selection.rs:32-66
struct expr selection_leaves(const struct expr *e, struct expr (*f)(void *context, const struct expr *),
                             void *context) {
    switch (e->kind) {
    case EXPR_TERNARY: {
        struct expr condition = expr_clone(e->ternary.condition);
        struct expr yes = selection_leaves(e->ternary.yes, f, context);
        struct expr no = selection_leaves(e->ternary.no, f, context);
        return (struct expr){.kind = EXPR_TERNARY,
                             .ternary = {BOX(condition), BOX(yes), BOX(no), e->ternary.span}};
    }
    case EXPR_MATCH: {
        struct expr subject = expr_clone(e->match.subject);
        struct expr some = selection_leaves(e->match.some, f, context);
        struct expr none = selection_leaves(e->match.none, f, context);
        return (struct expr){.kind = EXPR_MATCH,
                             .match = {BOX(subject), e->match.var, BOX(some), BOX(none), e->match.span}};
    }
    case EXPR_LET: {
        struct expr value = expr_clone(e->let.value);
        struct expr body = selection_leaves(e->let.body, f, context);
        return (struct expr){.kind = EXPR_LET, .let = {e->let.name, BOX(value), BOX(body), e->let.span}};
    }
    default:
        return f(context, e);
    }
}

// selection.rs:68-74
struct selection_choice selection_choice_unwritten(struct syntax_span span) {
    return (struct selection_choice){.value = {.kind = EXPR_NONE, .none = span}};
}

static struct expr selection_row_leaf(void *context, const struct expr *e) {
    const struct syntax_span *span = context;
    if (e->kind == EXPR_NONE)
        return expr_clone(e);
    return (struct expr){.kind = EXPR_NUMBER, .number = {0.0, *span}};
}

// selection.rs:75-84
struct selection_choice selection_choice_row(const struct expr *value, struct syntax_span span) {
    struct syntax_span_list candidates = {};
    PUSH(&candidates, span);
    return (struct selection_choice){.candidates = candidates,
                                     .value = selection_leaves(value, selection_row_leaf, &span)};
}

struct selection_shift {
    double offset;
};

static struct expr selection_shift_number(void *context, const struct expr *e) {
    const struct selection_shift *shift = context;
    if (e->kind == EXPR_NUMBER)
        return (struct expr){.kind = EXPR_NUMBER,
                             .number = {e->number.value + shift->offset, e->number.span}};
    return expr_clone(e);
}

// selection.rs:85-123
bool selection_choice_choose(struct expr condition, struct selection_choice yes, struct selection_choice no,
                             struct slice_option name, struct syntax_span_syntax_span_pair_option class,
                             struct selection_choice *out, struct lower_error *error) {
    struct selection_shift shift = {(double)yes.candidates.count};
    no.value = selection_leaves(&no.value, selection_shift_number, &shift);
    EXTEND(&yes.candidates, no.candidates);
    struct syntax_span span = expr_span(&condition);
    struct expr value = {};
    if (class.some) {
        value = (struct expr){.kind = EXPR_TERNARY,
                              .ternary = {BOX(expr_clone(&condition)), BOX(yes.value), BOX(no.value), span}};
    } else if (!states_choose(expr_clone(&condition), yes.value, no.value, span, &value, error)) {
        return false;
    }
    struct selection_input_list inputs = {};
    PUSH(&inputs, ((struct selection_input){.name = name, .condition = condition, .class = class}));
    EXTEND(&inputs, yes.inputs);
    EXTEND(&inputs, no.inputs);
    *out = (struct selection_choice){.candidates = yes.candidates, .value = value, .inputs = inputs};
    return true;
}

struct selection_declaration {
    struct selection_pending p;
    struct authored *authored;
};

static bool selection_declaration_lower(void *context, struct lower_lowerer *l, struct selection *out,
                                        struct lower_error *error) {
    const struct selection_declaration *step = context;
    return lower_lowerer_selection(l, step->p, step->authored, out, error);
}

// selection.rs:149-187
bool lower_lowerer_selection_program(struct lower_lowerer *self, const struct plan *plan,
                                     const struct ast_file *file, struct lower_error *error) {
    if (!self->sites)
        return true;
    struct selection_pending_list pending = TAKE(&self->sites->pending);
    if (!pending.count)
        return true;
    struct authored authored = authored_new(file);
    self->b = plan_builder_from_plan(plan_clone(plan));
    struct selection_list out = {};
    for (uint32_t i = 0; i < pending.count; i++) {
        struct selection_declaration step = {pending.at[i], &authored};
        struct selection selection = {};
        if (!lower_lowerer_in_declaration(self, pending.at[i].def, selection_declaration_lower, &step,
                                          &selection, error))
            return false;
        PUSH(&out, selection);
    }
    struct plan_builder builder = TAKE(&self->b);
    struct plan program = {};
    struct plan_error failure = {};
    if (!plan_builder_finish(builder, &program, &failure)) {
        *error = (struct lower_error){TEXT("lower-selection"), plan_error_text(&failure), self->root->span};
        return false;
    }
    self->sites->selections = out;
    self->sites->selection_program = (struct plan_option){true, program};
    return true;
}

// Compile one expression of a choice as the lowerer's code, with the locals in force at the choice.
static bool selection_compile(struct lower_lowerer *l, const struct expr *value,
                              const struct types_scope *scope, uint16_t locals, struct plan_code *out,
                              struct lower_error *error) {
    struct asm_ a = asm__new();
    struct types_ty ty = {};
    if (!expr_compile(l, &a, value, scope, &locals, &ty, error))
        return false;
    *out = plan_builder_code(&l->b, a);
    return true;
}

struct selection_guard {
    uint32_t index;
    struct syntax_span span;
};

static struct expr selection_guard_leaf(void *context, const struct expr *e) {
    const struct selection_guard *guard = context;
    bool matches = e->kind == EXPR_NUMBER && e->number.value == (double)guard->index;
    return (struct expr){.kind = EXPR_BOOL, .bool_ = {matches, guard->span}};
}

struct selection_class_scan {
    struct syntax_span guard;
    struct authored *source;
    struct syntax_span_syntax_span_pair_option range;
};

static void selection_class_cond(void *context, const struct expr *cond) {
    struct selection_class_scan *scan = context;
    if (syntax_span_equal(expr_span(cond), scan->guard))
        scan->range = name_spans_expression(&scan->source->file->names, cond);
}

// The source range of a class condition, when the authored attribute has it.
static struct syntax_span_syntax_span_pair_option selection_class_range(
    struct authored *source, struct syntax_span_syntax_span_pair_option class) {
    if (!class.some)
        return (struct syntax_span_syntax_span_pair_option){};
    const struct authored_attribute *site = authored_get(source, class.value.first);
    if (!site)
        return (struct syntax_span_syntax_span_pair_option){};
    struct selection_class_scan scan = {.guard = class.value.second, .source = source};
    class_for_each_cond(&authored_attribute_attribute(site)->value, selection_class_cond, &scan);
    return scan.range;
}

// selection.rs:190-242
bool lower_lowerer_selection(struct lower_lowerer *self, struct selection_pending p,
                             struct authored *authored, struct selection *out, struct lower_error *error) {
    struct syntax_span guard_span = self->root->span;
    struct plan_code winner = {};
    if (!selection_compile(self, &p.choice.value, &p.scope, p.locals, &winner, error))
        return false;
    struct plan_code_list guards = {};
    for (uint32_t i = 0; i < p.choice.candidates.count; i++) {
        struct selection_guard guard = {i, guard_span};
        struct expr leaf = selection_leaves(&p.choice.value, selection_guard_leaf, &guard);
        struct plan_code code = {};
        if (!selection_compile(self, &leaf, &p.scope, p.locals, &code, error))
            return false;
        PUSH(&guards, code);
    }
    struct slice_option_syntax_span_syntax_span_pair_plan_code_triple_list inputs = {};
    for (uint32_t i = 0; i < p.choice.inputs.count; i++) {
        struct selection_input *input = &p.choice.inputs.at[i];
        struct authored *source = self->authored_choices.some ? &self->authored_choices.value : authored;
        struct syntax_span_syntax_span_pair_option range = selection_class_range(source, input->class);
        if (!range.some) {
            struct syntax_span span = expr_span(&input->condition);
            struct syntax_span *extent = syntax_span_syntax_span_map_get(self->sites->extents, span);
            range = (struct syntax_span_syntax_span_pair_option){true, {span, extent ? *extent : span}};
        }
        struct plan_code code = {};
        if (!selection_compile(self, &input->condition, &p.scope, p.locals, &code, error))
            return false;
        PUSH(&inputs, ((struct slice_option_syntax_span_syntax_span_pair_plan_code_triple){
                          input->name, range.value, code}));
    }
    *out = (struct selection){.key = p.key,
                              .candidates = p.choice.candidates,
                              .winner = winner,
                              .guards = guards,
                              .inputs = inputs};
    return true;
}

// selection.rs:268-273
struct authored authored_new(const struct ast_file *file) {
    return (struct authored){.file = file};
}

// selection.rs:275-284
const struct authored_attribute *authored_get(struct authored *self, struct syntax_span span) {
    if (!self->attrs.some) {
        struct syntax_span_authored_attribute_map attrs = {};
        struct authored_attribute_list sites = ast_file_authored_attributes(self->file);
        EACH (site, sites)
            syntax_span_authored_attribute_map_put(&attrs, authored_attribute_attribute(site)->span, *site);
        self->attrs = (struct syntax_span_authored_attribute_map_option){true, attrs};
    }
    return syntax_span_authored_attribute_map_get(self->attrs.value, span);
}

// selection.rs:292-318
void authored_record(struct authored *self, struct sites *sites, uint32_t node, const struct plan *plan,
                     struct bindings_row_list bindings, struct sites_origin_list origins,
                     struct u16_set competing, struct u8_bindings_row_list_pair_list looks,
                     const struct ast_attr *class, struct slice_ast_attr_list_map styles) {
    for (uint32_t i = 0; i < bindings.count && i < origins.count; i++) {
        struct attribute_arms_u8_list_pair_option admitted = authored_admit_attribute(
            self, plan, bindings.at[i], &origins.at[i], bindings, origins, competing, looks, class, styles);
        if (!admitted.some)
            continue;
        struct attribute_arms arms = admitted.value.first;
        struct u8_list code = admitted.value.second;
        arms.key = ((uint64_t)node << 32) | bindings.at[i].id;
        arms.winner = (struct plan_code){.offset = sites->arm_program.count, .len = code.count};
        EXTEND(&sites->arm_program, code);
        PUSH(&sites->attribute_arms, arms);
    }
}

// Whether a style row's name, with `_` read as `-`, is the attribute's name.
static bool style_row_matches_name(enum generated_style_id row, struct slice name) {
    struct slice row_name = generated_style_id_name(row);
    if (row_name.length != name.length)
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        char b = row_name.at[i] == '_' ? '-' : row_name.at[i];
        if (b != name.at[i])
            return false;
    }
    return true;
}

static bool style_rows_contain(struct generated_style_id_list rows, enum generated_style_id id) {
    EACH (row, rows)
        if (*row == id)
            return true;
    return false;
}

// Whether a class style that the attribute's row can come from also writes one of its rows.
static bool class_styles_write_rows(const struct ast_attr *class, struct slice_ast_attr_list_map styles,
                                    struct generated_style_id_list rows) {
    EACH (pair, class_style_names(&class->value)) {
        struct ast_attr_list *attrs = slice_ast_attr_list_map_get(styles, pair->first);
        if (attrs)
            EACH (a, *attrs)
                EACH (row, anatomy_rows_of(a))
                    if (style_rows_contain(rows, *row))
                        return true;
    }
    return false;
}

// Whether a binding of the same node writes column-gap from the same expression and the same attribute.
static bool paired_column_gap(struct bindings_row binding, struct bindings_row_list bindings,
                              struct sites_origin_list origins, const struct sites_written *written) {
    for (uint32_t i = 0; i < bindings.count && i < origins.count; i++) {
        const struct bindings_row *b = &bindings.at[i];
        const struct sites_origin *origin = &origins.at[i];
        if (b->kind == BINDING_KIND_STYLE && b->id == GENERATED_STYLE_ID_COLUMN_GAP
            && plan_code_equal(b->expr, binding.expr) && origin->kind == SITES_ORIGIN_OWN && origin->own.some
            && syntax_span_equal(origin->own.value.span, written->span))
            return true;
    }
    return false;
}

// selection.rs:327-468
// Admit a node's own authored attribute when it has no competing binding from any source. It must
// lower under its authored name as one logical row (the two gap axes share one value and one
// record). Its value must be a single ternary, optionally parenthesized. The condition must be a
// bare Boolean state, component property, derive, or parameter name in scope, or its negation.
// Both arms must be signed or unsigned number literals.
static struct attribute_arms_u8_list_pair_option authored_admit_attribute(
    struct authored *self, const struct plan *plan, struct bindings_row binding,
    const struct sites_origin *origin, struct bindings_row_list bindings, struct sites_origin_list origins,
    struct u16_set competing, struct u8_bindings_row_list_pair_list looks, const struct ast_attr *class,
    struct slice_ast_attr_list_map styles) {
    if (origin->kind != SITES_ORIGIN_OWN || !origin->own.some)
        return (struct attribute_arms_u8_list_pair_option){};
    const struct sites_written *written = &origin->own.value;
    if (binding.kind != BINDING_KIND_STYLE)
        return (struct attribute_arms_u8_list_pair_option){};
    const struct authored_attribute *site = authored_get(self, written->span);
    if (!site)
        return (struct attribute_arms_u8_list_pair_option){};
    const struct ast_attr *attr = authored_attribute_attribute(site);
    if (!attr->written || !slice_equal(attr->name, written->name))
        return (struct attribute_arms_u8_list_pair_option){};
    if (attr->value.kind != EXPR_TERNARY)
        return (struct attribute_arms_u8_list_pair_option){};
    const struct expr *condition = attr->value.ternary.condition;
    bool bare_state = condition->kind == EXPR_IDENT;
    bool negated_state = condition->kind == EXPR_UNARY && condition->unary.op == UN_OP_NOT
                         && condition->unary.operand->kind == EXPR_IDENT;
    if (!bare_state && !negated_state)
        return (struct attribute_arms_u8_list_pair_option){};
    struct syntax_span_syntax_span_pair_option condition_range = authored_attribute_condition_range(site);
    if (!condition_range.some)
        return (struct attribute_arms_u8_list_pair_option){};
    struct number_arm_option yes_arm = number_arm_new(attr->value.ternary.yes);
    if (!yes_arm.some)
        return (struct attribute_arms_u8_list_pair_option){};
    struct number_arm_option no_arm = number_arm_new(attr->value.ternary.no);
    if (!no_arm.some)
        return (struct attribute_arms_u8_list_pair_option){};
    struct attr_target_option target = valued_attr_valued(attr->name, &attr->value);
    if (!target.some || target.value.kind != ATTR_TARGET_STYLES)
        return (struct attribute_arms_u8_list_pair_option){};
    struct generated_style_id_list rows = target.value.styles;
    enum generated_style_id row;
    if (rows.count == 1 && rows.at[0] != GENERATED_STYLE_ID_TRANSFORM
        && rows.at[0] != GENERATED_STYLE_ID_SCALE && rows.at[0] != GENERATED_STYLE_ID_ANIMATION
        && style_row_matches_name(rows.at[0], attr->name)) {
        row = rows.at[0];
    } else if (rows.count == 2 && rows.at[0] == GENERATED_STYLE_ID_ROW_GAP
               && rows.at[1] == GENERATED_STYLE_ID_COLUMN_GAP && slice_is(attr->name, "gap")) {
        row = GENERATED_STYLE_ID_ROW_GAP;
    } else {
        return (struct attribute_arms_u8_list_pair_option){};
    }
    if (binding.id != row)
        return (struct attribute_arms_u8_list_pair_option){};
    EACH (r, rows)
        if (u16_set_has(competing, *r))
            return (struct attribute_arms_u8_list_pair_option){};
    EACH (look, looks)
        EACH (b, look->second)
            if (b->kind == BINDING_KIND_STYLE && style_rows_contain(rows, b->id))
                return (struct attribute_arms_u8_list_pair_option){};
    // A same-name class binding is removed by class expansion before it
    // reaches the deduplicator. Check every style the class may apply.
    if (class && class_styles_write_rows(class, styles, rows))
        return (struct attribute_arms_u8_list_pair_option){};
    if (rows.count == 2 && !paired_column_gap(binding, bindings, origins, written))
        return (struct attribute_arms_u8_list_pair_option){};

    // Reuse the load that painting selected. An inlined prop or derive
    // can read an existing at-read row; its body belongs to the plan.
    struct plan_error ignored = {};
    struct bytes_reader painted = bytes_reader_new(plan_code(plan, binding.expr));
    struct asm_ out_asm = asm__new();
    uint8_t wire;
    if (!bytes_reader_u8(&painted, &wire, &ignored))
        return (struct attribute_arms_u8_list_pair_option){};
    struct opcode_option opcode = opcode_from_wire(wire);
    if (!opcode.some)
        return (struct attribute_arms_u8_list_pair_option){};
    switch (opcode.value) {
    case OPCODE_LOAD_SLOT:
    case OPCODE_LOAD_DERIVE: {
        uint32_t idx;
        if (!bytes_reader_u32(&painted, &idx, &ignored))
            return (struct attribute_arms_u8_list_pair_option){};
        asm__op(&out_asm, opcode.value,
                LIST_OF(struct asm_arg_list, ((struct asm_arg){.kind = ASM_ARG_IDX, .idx = idx})));
        break;
    }
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_BOUND: {
        uint16_t n;
        if (!bytes_reader_u16(&painted, &n, &ignored))
            return (struct attribute_arms_u8_list_pair_option){};
        asm__op(&out_asm, opcode.value,
                LIST_OF(struct asm_arg_list, ((struct asm_arg){.kind = ASM_ARG_U16, .u16 = n})));
        asm__simple(&out_asm, OPCODE_NOT);
        asm__simple(&out_asm, OPCODE_NOT);
        break;
    }
    case OPCODE_BOOL: {
        uint8_t b;
        if (!bytes_reader_u8(&painted, &b, &ignored))
            return (struct attribute_arms_u8_list_pair_option){};
        asm__bool(&out_asm, b != 0);
        asm__bool(&out_asm, true);
        asm__simple(&out_asm, OPCODE_EQ);
        break;
    }
    default:
        return (struct attribute_arms_u8_list_pair_option){};
    }
    bool inverted = false;
    struct u8_option next = bytes_reader_peek(&painted);
    if (next.some && next.value == OPCODE_NOT) {
        uint8_t not_op;
        if (!bytes_reader_u8(&painted, &not_op, &ignored))
            return (struct attribute_arms_u8_list_pair_option){};
        inverted = true;
    }
    struct size_option else_jump = selection_jump_target(&painted, OPCODE_JUMP_IF_FALSE);
    if (!else_jump.some)
        return (struct attribute_arms_u8_list_pair_option){};
    struct number_arm yes = yes_arm.value;
    if (!number_arm_read(&yes, &painted))
        return (struct attribute_arms_u8_list_pair_option){};
    struct size_option end_jump = selection_jump_target(&painted, OPCODE_JUMP);
    if (!end_jump.some)
        return (struct attribute_arms_u8_list_pair_option){};
    if (else_jump.value != bytes_reader_position(&painted))
        return (struct attribute_arms_u8_list_pair_option){};
    struct number_arm no = no_arm.value;
    if (!number_arm_read(&no, &painted))
        return (struct attribute_arms_u8_list_pair_option){};
    uint8_t ret;
    if (end_jump.value != bytes_reader_position(&painted) || !bytes_reader_u8(&painted, &ret, &ignored)
        || ret != OPCODE_RETURN || !bytes_reader_is_empty(&painted))
        return (struct attribute_arms_u8_list_pair_option){};

    struct label else_label = asm__label(&out_asm);
    struct label end_label = asm__label(&out_asm);
    asm__jump_if_false(&out_asm, else_label);
    asm__number(&out_asm, inverted ? 1.0 : 0.0);
    asm__jump(&out_asm, end_label);
    asm__place(&out_asm, else_label);
    asm__number(&out_asm, inverted ? 0.0 : 1.0);
    asm__place(&out_asm, end_label);
    struct syntax_span first = condition_range.value.first;
    struct syntax_span last = condition_range.value.second;
    return (struct attribute_arms_u8_list_pair_option){true,
                                                       {
                                                           .first = {.key = 0,
                                                                     .attribute = attr->name,
                                                                     .winner = {},
                                                                     .leaves = {.at = {yes.range, no.range}},
                                                                     .condition = {.at = {first, last}}},
                                                           .second = asm__finish(out_asm),
                                                       }};
}

// selection.rs:471-474
static struct size_option selection_jump_target(struct bytes_reader *code, enum opcode expected) {
    struct plan_error ignored = {};
    uint8_t op;
    if (!bytes_reader_u8(code, &op, &ignored) || op != expected)
        return (struct size_option){};
    uint32_t target;
    if (!bytes_reader_u32(code, &target, &ignored))
        return (struct size_option){};
    return (struct size_option){true, target};
}

// selection.rs:482-496
struct number_arm_option number_arm_new(const struct expr *expr) {
    double value;
    bool negated;
    struct syntax_span_x2 range;
    if (expr->kind == EXPR_NUMBER) {
        value = expr->number.value;
        negated = false;
        range = (struct syntax_span_x2){.at = {expr->number.span, expr->number.span}};
    } else if (expr->kind == EXPR_UNARY && expr->unary.op == UN_OP_NEG
               && expr->unary.operand->kind == EXPR_NUMBER) {
        value = expr->unary.operand->number.value;
        negated = true;
        range = (struct syntax_span_x2){.at = {expr->unary.span, expr->unary.operand->number.span}};
    } else {
        return (struct number_arm_option){};
    }
    return (struct number_arm_option){true, {.value = value, .negated = negated, .range = range}};
}

// The same bit pattern, so that -0 and 0 or two NaNs differ as they do in Rust's `to_bits`.
static bool same_double_bits(double a, double b) {
    uint64_t x, y;
    memcpy(&x, &a, sizeof x);
    memcpy(&y, &b, sizeof y);
    return x == y;
}

// selection.rs:498-506
bool number_arm_read(const struct number_arm *self, struct bytes_reader *code) {
    struct plan_error ignored = {};
    uint8_t op;
    if (!bytes_reader_u8(code, &op, &ignored) || op != OPCODE_NUMBER)
        return false;
    double value;
    if (!bytes_reader_f64(code, &value, &ignored) || !same_double_bits(value, self->value))
        return false;
    if (self->negated) {
        uint8_t neg;
        if (!bytes_reader_u8(code, &neg, &ignored) || neg != OPCODE_NEG)
            return false;
    }
    return true;
}
