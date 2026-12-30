// The `{:?}` text of types of syntax.h: what messages and tests show.
#include "syntax.h"

void part_decl_list_debug(struct builder *b, struct part_decl_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        part_decl_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void mark_list_debug(struct builder *b, struct mark_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        mark_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void anatomy_debug(struct builder *b, const struct anatomy *x) {
    put(b, TEXT("Anatomy { "));
    put(b, TEXT("parts: "));
    part_decl_list_debug(b, x->parts);
    put(b, TEXT(", marks: "));
    mark_list_debug(b, x->marks);
    put(b, TEXT(" }"));
}

void slice_syntax_span_pair_list_debug(struct builder *b, struct slice_syntax_span_pair_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        slice_syntax_span_pair_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void syntax_span_debug(struct builder *b, struct syntax_span x) {
    put(b, TEXT("Span { "));
    put(b, TEXT("line: "));
    put_format(b, "{}", x.line);
    put(b, TEXT(", col: "));
    put_format(b, "{}", x.col);
    put(b, TEXT(", end_col: "));
    put_format(b, "{}", x.end_col);
    put(b, TEXT(", source_id: "));
    put_format(b, "{}", x.source_id);
    put(b, TEXT(", expression: "));
    u32_option_debug(b, x.expression);
    put(b, TEXT(" }"));
}

void part_decl_debug(struct builder *b, const struct part_decl *x) {
    put(b, TEXT("PartDecl { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", groups: "));
    slice_syntax_span_pair_list_debug(b, x->groups);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void mark_debug(struct builder *b, const struct mark *x) {
    put(b, TEXT("Mark { "));
    put(b, TEXT("part: "));
    put_text_debug(b, x->part);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(", node: "));
    syntax_span_debug(b, x->node);
    put(b, TEXT(", own: "));
    put(b, x->own ? TEXT("true") : TEXT("false"));
    put(b, TEXT(" }"));
}

void ast_attr_list_debug(struct builder *b, struct ast_attr_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        ast_attr_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void property_decl_list_debug(struct builder *b, struct property_decl_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        property_decl_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void syntax_ast_param_list_debug(struct builder *b, struct syntax_ast_param_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        syntax_ast_param_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void ast_binding_list_debug(struct builder *b, struct ast_binding_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        ast_binding_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void persist_list_debug(struct builder *b, struct persist_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        persist_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void resource_decl_list_debug(struct builder *b, struct resource_decl_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        resource_decl_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void mutation_decl_list_debug(struct builder *b, struct mutation_decl_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        mutation_decl_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void ast_action_list_debug(struct builder *b, struct ast_action_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        ast_action_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void task_list_debug(struct builder *b, struct task_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        task_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void sequence_list_debug(struct builder *b, struct sequence_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        sequence_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void tool_list_debug(struct builder *b, struct tool_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        tool_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void requires_clause_list_debug(struct builder *b, struct requires_clause_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        requires_clause_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void ast_node_list_debug(struct builder *b, struct ast_node_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        ast_node_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void component_param_list_debug(struct builder *b, struct component_param_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        component_param_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void syntax_params_params_debug(struct builder *b, const struct syntax_params_params *x) {
    put(b, TEXT("Params { "));
    put(b, TEXT("identity: "));
    slice_option_debug(b, x->identity);
    put(b, TEXT(", package: "));
    slice_option_debug(b, x->package);
    put(b, TEXT(", root: "));
    slice_option_debug(b, x->root);
    put(b, TEXT(", list: "));
    component_param_list_debug(b, x->list);
    put(b, TEXT(" }"));
}

void members_line_list_debug(struct builder *b, struct members_line_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        members_line_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void members_members_debug(struct builder *b, const struct members_members *x) {
    put(b, TEXT("Members { "));
    put(b, TEXT("lines: "));
    members_line_list_debug(b, x->lines);
    put(b, TEXT(", props: "));
    slice_list_debug(b, x->props);
    put(b, TEXT(", outer: "));
    slice_bool_pair_list_debug(b, x->outer);
    put(b, TEXT(" }"));
}

void ast_component_debug(struct builder *b, const struct ast_component *x) {
    put(b, TEXT("Component { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", props: "));
    syntax_ast_param_list_debug(b, x->props);
    put(b, TEXT(", binding: "));
    if (x->binding) { put(b, TEXT("Some(")); binding_pair_debug(b, x->binding); put(b, TEXT(")")); } else put(b, TEXT("None"));
    put(b, TEXT(", injects: "));
    syntax_ast_param_list_debug(b, x->injects);
    put(b, TEXT(", provides: "));
    ast_binding_list_debug(b, x->provides);
    put(b, TEXT(", slot: "));
    put(b, x->slot ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", unnamed_slot: "));
    put(b, x->unnamed_slot ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", exposes: "));
    ast_binding_list_debug(b, x->exposes);
    put(b, TEXT(", states: "));
    ast_binding_list_debug(b, x->states);
    put(b, TEXT(", persist: "));
    persist_list_debug(b, x->persist);
    put(b, TEXT(", derives: "));
    ast_binding_list_debug(b, x->derives);
    put(b, TEXT(", resources: "));
    resource_decl_list_debug(b, x->resources);
    put(b, TEXT(", mutations: "));
    mutation_decl_list_debug(b, x->mutations);
    put(b, TEXT(", actions: "));
    ast_action_list_debug(b, x->actions);
    put(b, TEXT(", tasks: "));
    task_list_debug(b, x->tasks);
    put(b, TEXT(", sequences: "));
    sequence_list_debug(b, x->sequences);
    put(b, TEXT(", tools: "));
    tool_list_debug(b, x->tools);
    put(b, TEXT(", requires: "));
    requires_clause_list_debug(b, x->requires);
    put(b, TEXT(", properties: "));
    property_decl_list_debug(b, x->properties);
    put(b, TEXT(", view: "));
    ast_node_list_debug(b, x->view);
    put(b, TEXT(", params: "));
    syntax_params_params_debug(b, &x->params);
    put(b, TEXT(", anatomy: "));
    anatomy_debug(b, &x->anatomy);
    put(b, TEXT(", members: "));
    members_members_debug(b, &x->members);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void id_carrier_debug(struct builder *b, enum id_carrier x) {
    switch (x) {
    case ID_CARRIER_STRING:
        put(b, TEXT("String"));
        break;
    case ID_CARRIER_NUMBER:
        put(b, TEXT("Number"));
        break;
    }
}

void type_expr_list_debug(struct builder *b, struct type_expr_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        type_expr_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void type_expr_list_option_debug(struct builder *b, struct type_expr_list_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    type_expr_list_debug(b, x.value);
    put(b, TEXT(")"));
}

void type_expr_debug(struct builder *b, const struct type_expr *x) {
    switch (x->kind) {
    case TYPE_EXPR_ENUM:
        put(b, TEXT("Enum("));
        slice_list_debug(b, x->enum_.values);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->enum_.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_ID:
        put(b, TEXT("Id("));
        put_text_debug(b, x->id.entity);
        put(b, TEXT(", "));
        id_carrier_debug(b, x->id.carrier);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->id.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_NAMED:
        put(b, TEXT("Named("));
        put_text_debug(b, x->named.name);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->named.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_OPTION:
        put(b, TEXT("Option("));
        type_expr_debug(b, x->option.item);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->option.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_LIST:
        put(b, TEXT("List("));
        type_expr_debug(b, x->list.item);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->list.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_BOUNDED_LIST:
        put(b, TEXT("BoundedList("));
        type_expr_debug(b, x->bounded_list.item);
        put(b, TEXT(", "));
        put_format(b, "{}", x->bounded_list.maximum);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->bounded_list.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_ACTION:
        put(b, TEXT("Action("));
        type_expr_list_option_debug(b, x->action.params);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->action.span);
        put(b, TEXT(")"));
        break;
    case TYPE_EXPR_INFER:
        put(b, TEXT("Infer("));
        syntax_span_debug(b, x->infer);
        put(b, TEXT(")"));
        break;
    }
}

void template_part_list_debug(struct builder *b, struct template_part_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        template_part_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void expr_list_debug(struct builder *b, struct expr_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        expr_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void un_op_debug(struct builder *b, enum un_op x) {
    switch (x) {
    case UN_OP_NEG:
        put(b, TEXT("Neg"));
        break;
    case UN_OP_NOT:
        put(b, TEXT("Not"));
        break;
    }
}

void bin_op_debug(struct builder *b, enum bin_op x) {
    switch (x) {
    case BIN_OP_ADD:
        put(b, TEXT("Add"));
        break;
    case BIN_OP_SUB:
        put(b, TEXT("Sub"));
        break;
    case BIN_OP_MUL:
        put(b, TEXT("Mul"));
        break;
    case BIN_OP_DIV:
        put(b, TEXT("Div"));
        break;
    case BIN_OP_REM:
        put(b, TEXT("Rem"));
        break;
    case BIN_OP_EQ:
        put(b, TEXT("Eq"));
        break;
    case BIN_OP_NE:
        put(b, TEXT("Ne"));
        break;
    case BIN_OP_LT:
        put(b, TEXT("Lt"));
        break;
    case BIN_OP_LE:
        put(b, TEXT("Le"));
        break;
    case BIN_OP_GT:
        put(b, TEXT("Gt"));
        break;
    case BIN_OP_GE:
        put(b, TEXT("Ge"));
        break;
    case BIN_OP_AND:
        put(b, TEXT("And"));
        break;
    case BIN_OP_OR:
        put(b, TEXT("Or"));
        break;
    }
}

void enum_match_arm_list_debug(struct builder *b, struct enum_match_arm_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        enum_match_arm_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void outcome_variant_debug(struct builder *b, enum outcome_variant x) {
    switch (x) {
    case OUTCOME_VARIANT_OK:
        put(b, TEXT("Ok"));
        break;
    case OUTCOME_VARIANT_PENDING:
        put(b, TEXT("Pending"));
        break;
    case OUTCOME_VARIANT_FAILED:
        put(b, TEXT("Failed"));
        break;
    case OUTCOME_VARIANT_IDLE:
        put(b, TEXT("Idle"));
        break;
    }
}

void expr_debug(struct builder *b, const struct expr *x) {
    switch (x->kind) {
    case EXPR_NUMBER:
        put(b, TEXT("Number("));
        put_f64_debug(b, x->number.value);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->number.span);
        put(b, TEXT(")"));
        break;
    case EXPR_STR:
        put(b, TEXT("Str("));
        put_text_debug(b, x->str.text);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->str.span);
        put(b, TEXT(")"));
        break;
    case EXPR_TEMPLATE:
        put(b, TEXT("Template("));
        template_part_list_debug(b, x->template.parts);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->template.span);
        put(b, TEXT(")"));
        break;
    case EXPR_BOOL:
        put(b, TEXT("Bool("));
        put(b, x->bool_.value ? TEXT("true") : TEXT("false"));
        put(b, TEXT(", "));
        syntax_span_debug(b, x->bool_.span);
        put(b, TEXT(")"));
        break;
    case EXPR_NONE:
        put(b, TEXT("None("));
        syntax_span_debug(b, x->none);
        put(b, TEXT(")"));
        break;
    case EXPR_LIST:
        put(b, TEXT("List("));
        expr_list_debug(b, x->list.items);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->list.span);
        put(b, TEXT(")"));
        break;
    case EXPR_SOME:
        put(b, TEXT("Some("));
        expr_debug(b, x->some.value);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->some.span);
        put(b, TEXT(")"));
        break;
    case EXPR_IDENT:
        put(b, TEXT("Ident("));
        put_text_debug(b, x->ident.name);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->ident.span);
        put(b, TEXT(")"));
        break;
    case EXPR_MEMBER:
        put(b, TEXT("Member("));
        expr_debug(b, x->member.base);
        put(b, TEXT(", "));
        put_text_debug(b, x->member.field);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->member.span);
        put(b, TEXT(")"));
        break;
    case EXPR_RECORD_UPDATE:
        put(b, TEXT("RecordUpdate { "));
        put(b, TEXT("base: "));
        expr_debug(b, x->record_update.base);
        put(b, TEXT(", fields: "));
        expr_list_debug(b, x->record_update.fields);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->record_update.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_CALL:
        put(b, TEXT("Call("));
        put_text_debug(b, x->call.name);
        put(b, TEXT(", "));
        expr_list_debug(b, x->call.args);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->call.span);
        put(b, TEXT(")"));
        break;
    case EXPR_NAMED_ARG:
        put(b, TEXT("NamedArg("));
        put_text_debug(b, x->named_arg.name);
        put(b, TEXT(", "));
        expr_debug(b, x->named_arg.value);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->named_arg.span);
        put(b, TEXT(")"));
        break;
    case EXPR_UNARY:
        put(b, TEXT("Unary("));
        un_op_debug(b, x->unary.op);
        put(b, TEXT(", "));
        expr_debug(b, x->unary.operand);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->unary.span);
        put(b, TEXT(")"));
        break;
    case EXPR_BINARY:
        put(b, TEXT("Binary("));
        bin_op_debug(b, x->binary.op);
        put(b, TEXT(", "));
        expr_debug(b, x->binary.left);
        put(b, TEXT(", "));
        expr_debug(b, x->binary.right);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->binary.span);
        put(b, TEXT(")"));
        break;
    case EXPR_TERNARY:
        put(b, TEXT("Ternary("));
        expr_debug(b, x->ternary.condition);
        put(b, TEXT(", "));
        expr_debug(b, x->ternary.yes);
        put(b, TEXT(", "));
        expr_debug(b, x->ternary.no);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->ternary.span);
        put(b, TEXT(")"));
        break;
    case EXPR_MATCH:
        put(b, TEXT("Match { "));
        put(b, TEXT("subject: "));
        expr_debug(b, x->match.subject);
        put(b, TEXT(", var: "));
        put_text_debug(b, x->match.var);
        put(b, TEXT(", some: "));
        expr_debug(b, x->match.some);
        put(b, TEXT(", none: "));
        expr_debug(b, x->match.none);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->match.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_PARSE_ID:
        put(b, TEXT("ParseId { "));
        put(b, TEXT("entity: "));
        put_text_debug(b, x->parse_id.entity);
        put(b, TEXT(", carrier: "));
        id_carrier_debug(b, x->parse_id.carrier);
        put(b, TEXT(", expr: "));
        expr_debug(b, x->parse_id.expr);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->parse_id.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_ENUM_VARIANT:
        put(b, TEXT("EnumVariant { "));
        put(b, TEXT("enum_name: "));
        put_text_debug(b, x->enum_variant.enum_name);
        put(b, TEXT(", variant: "));
        put_text_debug(b, x->enum_variant.variant);
        put(b, TEXT(", args: "));
        expr_list_debug(b, x->enum_variant.args);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->enum_variant.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_ENUM_MATCH:
        put(b, TEXT("EnumMatch { "));
        put(b, TEXT("subject: "));
        expr_debug(b, x->enum_match.subject);
        put(b, TEXT(", outcome: "));
        if (x->enum_match.outcome) { put(b, TEXT("Some(")); outcome_subject_debug(b, x->enum_match.outcome); put(b, TEXT(")")); } else put(b, TEXT("None"));
        put(b, TEXT(", arms: "));
        enum_match_arm_list_debug(b, x->enum_match.arms);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->enum_match.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_HOLE:
        put(b, TEXT("Hole("));
        syntax_span_debug(b, x->hole);
        put(b, TEXT(")"));
        break;
    case EXPR_OUTCOME_IS:
        put(b, TEXT("OutcomeIs { "));
        put(b, TEXT("subject: "));
        expr_debug(b, x->outcome_is.subject);
        put(b, TEXT(", variant: "));
        outcome_variant_debug(b, x->outcome_is.variant);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->outcome_is.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_ARROW:
        put(b, TEXT("Arrow { "));
        put(b, TEXT("params: "));
        slice_list_debug(b, x->arrow.params);
        put(b, TEXT(", body: "));
        expr_debug(b, x->arrow.body);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->arrow.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_LET:
        put(b, TEXT("Let { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->let.name);
        put(b, TEXT(", value: "));
        expr_debug(b, x->let.value);
        put(b, TEXT(", body: "));
        expr_debug(b, x->let.body);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->let.span);
        put(b, TEXT(" }"));
        break;
    case EXPR_TYPED:
        put(b, TEXT("Typed("));
        expr_debug(b, x->typed.value);
        put(b, TEXT(", "));
        type_expr_debug(b, &x->typed.type);
        put(b, TEXT(", "));
        syntax_span_debug(b, x->typed.span);
        put(b, TEXT(")"));
        break;
    }
}

void persist_debug(struct builder *b, const struct persist *x) {
    put(b, TEXT("Persist { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void ast_binding_debug(struct builder *b, const struct ast_binding *x) {
    put(b, TEXT("Binding { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", expr: "));
    expr_debug(b, &x->expr);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void placeholder_debug(struct builder *b, const struct placeholder *x) {
    put(b, TEXT("Placeholder { "));
    put(b, TEXT("source: "));
    put_text_debug(b, x->source);
    put(b, TEXT(", args: "));
    expr_list_debug(b, x->args);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void placeholder_option_debug(struct builder *b, struct placeholder_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    placeholder_debug(b, &x.value);
    put(b, TEXT(")"));
}

void expr_option_debug(struct builder *b, struct expr_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    expr_debug(b, &x.value);
    put(b, TEXT(")"));
}

void resource_each_debug(struct builder *b, const struct resource_each *x) {
    put(b, TEXT("ResourceEach { "));
    put(b, TEXT("item: "));
    put_text_debug(b, x->item);
    put(b, TEXT(", list: "));
    expr_debug(b, &x->list);
    put(b, TEXT(", key: "));
    expr_option_debug(b, x->key);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void resource_each_option_debug(struct builder *b, struct resource_each_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    resource_each_debug(b, &x.value);
    put(b, TEXT(")"));
}

void syntax_span_list_debug(struct builder *b, struct syntax_span_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        syntax_span_debug(b, x.at[i]);
    }
    put(b, TEXT("]"));
}

void resource_pages_debug(struct builder *b, const struct resource_pages *x) {
    put(b, TEXT("ResourcePages { "));
    put(b, TEXT("cursor: "));
    put_text_debug(b, x->cursor);
    put(b, TEXT(", cursor_ty: "));
    type_expr_debug(b, &x->cursor_ty);
    put(b, TEXT(", page: "));
    put_text_debug(b, x->page);
    put(b, TEXT(", params: "));
    syntax_span_list_debug(b, x->params);
    put(b, TEXT(", prev: "));
    slice_option_debug(b, x->prev);
    put(b, TEXT(", next: "));
    expr_debug(b, &x->next);
    put(b, TEXT(", max_pages: "));
    put_format(b, "{}", x->max_pages);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void resource_pages_option_debug(struct builder *b, struct resource_pages_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    resource_pages_debug(b, &x.value);
    put(b, TEXT(")"));
}

void resource_decl_debug(struct builder *b, const struct resource_decl *x) {
    put(b, TEXT("ResourceDecl { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", source: "));
    put_text_debug(b, x->source);
    put(b, TEXT(", args: "));
    expr_list_debug(b, x->args);
    put(b, TEXT(", identity: "));
    size_option_debug(b, x->identity);
    put(b, TEXT(", shape: "));
    type_expr_debug(b, &x->shape);
    put(b, TEXT(", placeholder: "));
    placeholder_option_debug(b, x->placeholder);
    put(b, TEXT(", each: "));
    resource_each_option_debug(b, x->each);
    put(b, TEXT(", pages: "));
    resource_pages_option_debug(b, x->pages);
    put(b, TEXT(", transient: "));
    put(b, x->transient ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", keep: "));
    put(b, x->keep ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", gate: "));
    expr_option_debug(b, x->gate);
    put(b, TEXT(", tests_idle: "));
    put(b, x->tests_idle ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void ast_mutation_mode_debug(struct builder *b, enum ast_mutation_mode x) {
    switch (x) {
    case AST_MUTATION_MODE_NEWEST:
        put(b, TEXT("Newest"));
        break;
    case AST_MUTATION_MODE_QUEUE:
        put(b, TEXT("Queue"));
        break;
    case AST_MUTATION_MODE_PARALLEL:
        put(b, TEXT("Parallel"));
        break;
    }
}

void slice_syntax_span_pair_debug(struct builder *b, const struct slice_syntax_span_pair *x) {
    put(b, TEXT("("));
    put_text_debug(b, x->first);
    put(b, TEXT(", "));
    syntax_span_debug(b, x->second);
    put(b, TEXT(")"));
}

void slice_syntax_span_pair_option_debug(struct builder *b, struct slice_syntax_span_pair_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    slice_syntax_span_pair_debug(b, &x.value);
    put(b, TEXT(")"));
}

void mutation_decl_debug(struct builder *b, const struct mutation_decl *x) {
    put(b, TEXT("MutationDecl { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", shape: "));
    type_expr_debug(b, &x->shape);
    put(b, TEXT(", mode: "));
    ast_mutation_mode_debug(b, x->mode);
    put(b, TEXT(", refreshes: "));
    slice_syntax_span_pair_list_debug(b, x->refreshes);
    put(b, TEXT(", then: "));
    slice_syntax_span_pair_option_debug(b, x->then);
    put(b, TEXT(", failed: "));
    slice_syntax_span_pair_option_debug(b, x->failed);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void type_expr_option_debug(struct builder *b, struct type_expr_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    type_expr_debug(b, &x.value);
    put(b, TEXT(")"));
}

void syntax_ast_param_debug(struct builder *b, const struct syntax_ast_param *x) {
    put(b, TEXT("Param { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", ty: "));
    type_expr_option_debug(b, x->ty);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void stmt_list_debug(struct builder *b, struct stmt_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        stmt_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void ast_action_debug(struct builder *b, const struct ast_action *x) {
    put(b, TEXT("Action { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", params: "));
    syntax_ast_param_list_debug(b, x->params);
    put(b, TEXT(", requires: "));
    requires_clause_list_debug(b, x->requires);
    put(b, TEXT(", body: "));
    stmt_list_debug(b, x->body);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void slice_stmt_list_pair_debug(struct builder *b, const struct slice_stmt_list_pair *x) {
    put(b, TEXT("("));
    put_text_debug(b, x->first);
    put(b, TEXT(", "));
    stmt_list_debug(b, x->second);
    put(b, TEXT(")"));
}

void stmt_match_arm_list_debug(struct builder *b, struct stmt_match_arm_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        stmt_match_arm_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void syntax_span_option_debug(struct builder *b, struct syntax_span_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    syntax_span_debug(b, x.value);
    put(b, TEXT(")"));
}

void stmt_debug(struct builder *b, const struct stmt *x) {
    switch (x->kind) {
    case STMT_LET:
        put(b, TEXT("Let { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->let.name);
        put(b, TEXT(", expr: "));
        expr_debug(b, &x->let.expr);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->let.span);
        put(b, TEXT(" }"));
        break;
    case STMT_ASSIGN:
        put(b, TEXT("Assign { "));
        put(b, TEXT("target: "));
        put_text_debug(b, x->assign.target);
        put(b, TEXT(", expr: "));
        expr_debug(b, &x->assign.expr);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->assign.span);
        put(b, TEXT(" }"));
        break;
    case STMT_COMMAND:
        put(b, TEXT("Command { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->command.name);
        put(b, TEXT(", args: "));
        expr_list_debug(b, x->command.args);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->command.span);
        put(b, TEXT(" }"));
        break;
    case STMT_SEND:
        put(b, TEXT("Send { "));
        put(b, TEXT("target: "));
        put_text_debug(b, x->send.target);
        put(b, TEXT(", source: "));
        put_text_debug(b, x->send.source);
        put(b, TEXT(", args: "));
        expr_list_debug(b, x->send.args);
        put(b, TEXT(", key: "));
        expr_option_debug(b, x->send.key);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->send.span);
        put(b, TEXT(" }"));
        break;
    case STMT_REFRESH:
        put(b, TEXT("Refresh { "));
        put(b, TEXT("target: "));
        put_text_debug(b, x->refresh.target);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->refresh.span);
        put(b, TEXT(" }"));
        break;
    case STMT_MORE:
        put(b, TEXT("More { "));
        put(b, TEXT("target: "));
        put_text_debug(b, x->more.target);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->more.span);
        put(b, TEXT(" }"));
        break;
    case STMT_RETRY:
        put(b, TEXT("Retry { "));
        put(b, TEXT("target: "));
        put_text_debug(b, x->retry.target);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->retry.span);
        put(b, TEXT(" }"));
        break;
    case STMT_IF:
        put(b, TEXT("If { "));
        put(b, TEXT("cond: "));
        expr_debug(b, &x->if_.cond);
        put(b, TEXT(", then: "));
        stmt_list_debug(b, x->if_.then);
        put(b, TEXT(", otherwise: "));
        stmt_list_debug(b, x->if_.otherwise);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->if_.span);
        put(b, TEXT(" }"));
        break;
    case STMT_MATCH:
        put(b, TEXT("Match { "));
        put(b, TEXT("subject: "));
        expr_debug(b, &x->match.subject);
        put(b, TEXT(", some: "));
        slice_stmt_list_pair_debug(b, &x->match.some);
        put(b, TEXT(", none: "));
        stmt_list_debug(b, x->match.none);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->match.span);
        put(b, TEXT(" }"));
        break;
    case STMT_MATCH_ARMS:
        put(b, TEXT("MatchArms { "));
        put(b, TEXT("subject: "));
        expr_debug(b, &x->match_arms.subject);
        put(b, TEXT(", outcome: "));
        if (x->match_arms.outcome) { put(b, TEXT("Some(")); outcome_subject_debug(b, x->match_arms.outcome); put(b, TEXT(")")); } else put(b, TEXT("None"));
        put(b, TEXT(", arms: "));
        stmt_match_arm_list_debug(b, x->match_arms.arms);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->match_arms.span);
        put(b, TEXT(" }"));
        break;
    case STMT_CALL:
        put(b, TEXT("Call { "));
        put(b, TEXT("action: "));
        put_text_debug(b, x->call.action);
        put(b, TEXT(", args: "));
        expr_list_debug(b, x->call.args);
        put(b, TEXT(", body: "));
        stmt_list_debug(b, x->call.body);
        put(b, TEXT(", authored: "));
        put_format(b, "{}", x->call.authored);
        put(b, TEXT(", curried: "));
        put_format(b, "{}", x->call.curried);
        put(b, TEXT(", binding: "));
        syntax_span_option_debug(b, x->call.binding);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->call.span);
        put(b, TEXT(" }"));
        break;
    }
}

void task_kind_debug(struct builder *b, enum task_kind x) {
    switch (x) {
    case TASK_KIND_EVERY:
        put(b, TEXT("Every"));
        break;
    case TASK_KIND_AFTER:
        put(b, TEXT("After"));
        break;
    case TASK_KIND_FRAME:
        put(b, TEXT("Frame"));
        break;
    case TASK_KIND_CHANGE:
        put(b, TEXT("Change"));
        break;
    }
}

void expr_slice_syntax_span_triple_debug(struct builder *b, const struct expr_slice_syntax_span_triple *x) {
    put(b, TEXT("("));
    expr_debug(b, &x->first);
    put(b, TEXT(", "));
    put_text_debug(b, x->second);
    put(b, TEXT(", "));
    syntax_span_debug(b, x->third);
    put(b, TEXT(")"));
}

void slice_expr_syntax_span_triple_list_debug(struct builder *b, struct slice_expr_syntax_span_triple_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        slice_expr_syntax_span_triple_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void task_debug(struct builder *b, const struct task *x) {
    put(b, TEXT("Task { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", kind: "));
    task_kind_debug(b, x->kind);
    put(b, TEXT(", gate: "));
    expr_option_debug(b, x->gate);
    put(b, TEXT(", key: "));
    expr_option_debug(b, x->key);
    put(b, TEXT(", timer: "));
    expr_slice_syntax_span_triple_debug(b, &x->timer);
    put(b, TEXT(", options: "));
    slice_expr_syntax_span_triple_list_debug(b, x->options);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void slice_ast_node_list_pair_debug(struct builder *b, const struct slice_ast_node_list_pair *x) {
    put(b, TEXT("("));
    put_text_debug(b, x->first);
    put(b, TEXT(", "));
    ast_node_list_debug(b, x->second);
    put(b, TEXT(")"));
}

void view_match_arm_list_debug(struct builder *b, struct view_match_arm_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        view_match_arm_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void ast_node_debug(struct builder *b, const struct ast_node *x) {
    switch (x->kind) {
    case AST_NODE_ELEMENT:
        put(b, TEXT("Element { "));
        put(b, TEXT("tag: "));
        put_text_debug(b, x->element.tag);
        put(b, TEXT(", positional: "));
        expr_list_debug(b, x->element.positional);
        put(b, TEXT(", attrs: "));
        ast_attr_list_debug(b, x->element.attrs);
        put(b, TEXT(", children: "));
        ast_node_list_debug(b, x->element.children);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->element.span);
        put(b, TEXT(", instance: "));
        put_format(b, "{}", x->element.instance);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_USE:
        put(b, TEXT("Use { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->use.name);
        put(b, TEXT(", args: "));
        ast_attr_list_debug(b, x->use.args);
        put(b, TEXT(", children: "));
        ast_node_list_debug(b, x->use.children);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->use.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_CHILDREN:
        put(b, TEXT("Children { "));
        put(b, TEXT("span: "));
        syntax_span_debug(b, x->children.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_WHEN:
        put(b, TEXT("When { "));
        put(b, TEXT("tag: "));
        put_format(b, "{}", x->when.tag);
        put(b, TEXT(", cond: "));
        expr_debug(b, &x->when.cond);
        put(b, TEXT(", then: "));
        ast_node_list_debug(b, x->when.then);
        put(b, TEXT(", otherwise: "));
        ast_node_list_debug(b, x->when.otherwise);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->when.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_EACH:
        put(b, TEXT("Each { "));
        put(b, TEXT("tag: "));
        put_format(b, "{}", x->each.tag);
        put(b, TEXT(", var: "));
        put_text_debug(b, x->each.var);
        put(b, TEXT(", index: "));
        slice_option_debug(b, x->each.index);
        put(b, TEXT(", list: "));
        expr_debug(b, &x->each.list);
        put(b, TEXT(", key: "));
        expr_debug(b, &x->each.key);
        put(b, TEXT(", body: "));
        ast_node_list_debug(b, x->each.body);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->each.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_MATCH:
        put(b, TEXT("Match { "));
        put(b, TEXT("tag: "));
        put_format(b, "{}", x->match.tag);
        put(b, TEXT(", subject: "));
        expr_debug(b, &x->match.subject);
        put(b, TEXT(", some: "));
        slice_ast_node_list_pair_debug(b, &x->match.some);
        put(b, TEXT(", none: "));
        ast_node_list_debug(b, x->match.none);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->match.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_MATCH_ARMS:
        put(b, TEXT("MatchArms { "));
        put(b, TEXT("tag: "));
        put_format(b, "{}", x->match_arms.tag);
        put(b, TEXT(", subject: "));
        expr_debug(b, &x->match_arms.subject);
        put(b, TEXT(", outcome: "));
        if (x->match_arms.outcome) { put(b, TEXT("Some(")); outcome_subject_debug(b, x->match_arms.outcome); put(b, TEXT(")")); } else put(b, TEXT("None"));
        put(b, TEXT(", arms: "));
        view_match_arm_list_debug(b, x->match_arms.arms);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->match_arms.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_EMPTY:
        put(b, TEXT("Empty("));
        syntax_span_debug(b, x->empty);
        put(b, TEXT(")"));
        break;
    case AST_NODE_HOLE:
        put(b, TEXT("Hole("));
        syntax_span_debug(b, x->hole);
        put(b, TEXT(")"));
        break;
    case AST_NODE_LET:
        put(b, TEXT("Let { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->let.name);
        put(b, TEXT(", value: "));
        expr_debug(b, &x->let.value);
        put(b, TEXT(", body: "));
        ast_node_list_debug(b, x->let.body);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->let.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_WITH_STYLE:
        put(b, TEXT("WithStyle { "));
        put(b, TEXT("attrs: "));
        ast_attr_list_debug(b, x->with_style.attrs);
        put(b, TEXT(", body: "));
        ast_node_list_debug(b, x->with_style.body);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->with_style.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_SECTION:
        put(b, TEXT("Section { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->section.name);
        put(b, TEXT(", attrs: "));
        ast_attr_list_debug(b, x->section.attrs);
        put(b, TEXT(", when: "));
        expr_option_debug(b, x->section.when);
        put(b, TEXT(", body: "));
        ast_node_list_debug(b, x->section.body);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->section.span);
        put(b, TEXT(" }"));
        break;
    case AST_NODE_SLOT:
        put(b, TEXT("Slot { "));
        put(b, TEXT("name: "));
        slice_option_debug(b, x->slot.name);
        put(b, TEXT(", span: "));
        syntax_span_debug(b, x->slot.span);
        put(b, TEXT(" }"));
        break;
    }
}

void ast_attr_debug(struct builder *b, const struct ast_attr *x) {
    put(b, TEXT("Attr { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", value: "));
    expr_debug(b, &x->value);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(", written: "));
    put(b, x->written ? TEXT("true") : TEXT("false"));
    put(b, TEXT(" }"));
}

void property_kind_debug(struct builder *b, const struct property_kind *x) {
    switch (x->kind) {
    case PROPERTY_KIND_ALWAYS:
        put(b, TEXT("Always"));
        break;
    case PROPERTY_KIND_AFTER:
        put(b, TEXT("After("));
        put_text_debug(b, x->after);
        put(b, TEXT(")"));
        break;
    case PROPERTY_KIND_CLOCK:
        put(b, TEXT("Clock"));
        break;
    case PROPERTY_KIND_NEVER_REFUSES:
        put(b, TEXT("NeverRefuses"));
        break;
    }
}

void property_line_list_debug(struct builder *b, struct property_line_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        property_line_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void property_decl_debug(struct builder *b, const struct property_decl *x) {
    put(b, TEXT("PropertyDecl { "));
    put(b, TEXT("span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(", kind: "));
    property_kind_debug(b, &x->kind);
    put(b, TEXT(", name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", lines: "));
    property_line_list_debug(b, x->lines);
    put(b, TEXT(" }"));
}

void property_value_debug(struct builder *b, const struct property_value *x) {
    switch (x->kind) {
    case PROPERTY_VALUE_NUMBER:
        put(b, TEXT("Number("));
        put_f64_debug(b, x->number);
        put(b, TEXT(")"));
        break;
    case PROPERTY_VALUE_STRING:
        put(b, TEXT("String("));
        put_text_debug(b, x->string);
        put(b, TEXT(")"));
        break;
    case PROPERTY_VALUE_BOOL:
        put(b, TEXT("Bool("));
        put(b, x->bool_ ? TEXT("true") : TEXT("false"));
        put(b, TEXT(")"));
        break;
    case PROPERTY_VALUE_NONE:
        put(b, TEXT("None"));
        break;
    case PROPERTY_VALUE_SOME:
        put(b, TEXT("Some"));
        break;
    case PROPERTY_VALUE_EMPTY_LIST:
        put(b, TEXT("EmptyList"));
        break;
    }
}

void property_value_list_debug(struct builder *b, struct property_value_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        property_value_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void property_test_debug(struct builder *b, const struct property_test *x) {
    switch (x->kind) {
    case PROPERTY_TEST_EQUAL:
        put(b, TEXT("Equal("));
        property_value_debug(b, &x->equal);
        put(b, TEXT(")"));
        break;
    case PROPERTY_TEST_OLD:
        put(b, TEXT("Old"));
        break;
    case PROPERTY_TEST_ADD:
        put(b, TEXT("Add("));
        put_f64_debug(b, x->add);
        put(b, TEXT(")"));
        break;
    case PROPERTY_TEST_SUBTRACT:
        put(b, TEXT("Subtract("));
        put_f64_debug(b, x->subtract);
        put(b, TEXT(")"));
        break;
    case PROPERTY_TEST_NOT_OLD:
        put(b, TEXT("NotOld"));
        break;
    case PROPERTY_TEST_IN:
        put(b, TEXT("In("));
        property_value_list_debug(b, x->in);
        put(b, TEXT(")"));
        break;
    case PROPERTY_TEST_AT_LEAST:
        put(b, TEXT("AtLeast("));
        put_f64_debug(b, x->at_least);
        put(b, TEXT(")"));
        break;
    case PROPERTY_TEST_AT_MOST:
        put(b, TEXT("AtMost("));
        put_f64_debug(b, x->at_most);
        put(b, TEXT(")"));
        break;
    case PROPERTY_TEST_WHOLE:
        put(b, TEXT("Whole"));
        break;
    case PROPERTY_TEST_STAYS:
        put(b, TEXT("Stays("));
        property_value_debug(b, &x->stays);
        put(b, TEXT(")"));
        break;
    }
}

void property_form_debug(struct builder *b, const struct property_form *x) {
    switch (x->kind) {
    case PROPERTY_FORM_HOLD:
        put(b, TEXT("Hold { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->hold.name);
        put(b, TEXT(", test: "));
        property_test_debug(b, &x->hold.test);
        put(b, TEXT(" }"));
        break;
    case PROPERTY_FORM_EXPR:
        put(b, TEXT("Expr("));
        expr_debug(b, &x->expr);
        put(b, TEXT(")"));
        break;
    case PROPERTY_FORM_ONLY_WRITES:
        put(b, TEXT("OnlyWrites("));
        slice_list_debug(b, x->only_writes);
        put(b, TEXT(")"));
        break;
    case PROPERTY_FORM_COMMAND:
        put(b, TEXT("Command { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->command.name);
        put(b, TEXT(", args: "));
        property_value_list_debug(b, x->command.args);
        put(b, TEXT(" }"));
        break;
    }
}

void property_line_debug(struct builder *b, const struct property_line *x) {
    put(b, TEXT("PropertyLine { "));
    put(b, TEXT("span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(", form: "));
    property_form_debug(b, &x->form);
    put(b, TEXT(" }"));
}

void requires_clause_debug(struct builder *b, const struct requires_clause *x) {
    put(b, TEXT("RequiresClause { "));
    put(b, TEXT("expr: "));
    expr_debug(b, &x->expr);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void template_part_debug(struct builder *b, const struct template_part *x) {
    switch (x->kind) {
    case TEMPLATE_PART_TEXT:
        put(b, TEXT("Text("));
        put_text_debug(b, x->text);
        put(b, TEXT(")"));
        break;
    case TEMPLATE_PART_EXPR:
        put(b, TEXT("Expr("));
        expr_debug(b, &x->expr);
        put(b, TEXT(")"));
        break;
    }
}

void outcome_subject_debug(struct builder *b, const struct outcome_subject *x) {
    put(b, TEXT("OutcomeSubject { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", is_mutation: "));
    put(b, x->is_mutation ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", gate: "));
    if (x->gate) { put(b, TEXT("Some(")); expr_debug(b, x->gate); put(b, TEXT(")")); } else put(b, TEXT("None"));
    put(b, TEXT(" }"));
}

void match_pattern_debug(struct builder *b, const struct match_pattern *x) {
    switch (x->kind) {
    case MATCH_PATTERN_VARIANT:
        put(b, TEXT("Variant { "));
        put(b, TEXT("qualifier: "));
        slice_option_debug(b, x->variant.qualifier);
        put(b, TEXT(", variant: "));
        put_text_debug(b, x->variant.variant);
        put(b, TEXT(", bindings: "));
        slice_list_debug(b, x->variant.bindings);
        put(b, TEXT(" }"));
        break;
    case MATCH_PATTERN_STR_LITS:
        put(b, TEXT("StrLits("));
        slice_list_debug(b, x->str_lits);
        put(b, TEXT(")"));
        break;
    case MATCH_PATTERN_WILDCARD:
        put(b, TEXT("Wildcard"));
        break;
    }
}

void enum_match_arm_debug(struct builder *b, const struct enum_match_arm *x) {
    put(b, TEXT("EnumMatchArm { "));
    put(b, TEXT("pattern: "));
    match_pattern_debug(b, &x->pattern);
    put(b, TEXT(", body: "));
    expr_debug(b, &x->body);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void view_match_arm_debug(struct builder *b, const struct view_match_arm *x) {
    put(b, TEXT("ViewMatchArm { "));
    put(b, TEXT("pattern: "));
    match_pattern_debug(b, &x->pattern);
    put(b, TEXT(", body: "));
    ast_node_list_debug(b, x->body);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void stmt_match_arm_debug(struct builder *b, const struct stmt_match_arm *x) {
    put(b, TEXT("StmtMatchArm { "));
    put(b, TEXT("pattern: "));
    match_pattern_debug(b, &x->pattern);
    put(b, TEXT(", body: "));
    stmt_list_debug(b, x->body);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void binding_pair_debug(struct builder *b, const struct binding_pair *x) {
    put(b, TEXT("BindingPair { "));
    put(b, TEXT("value: "));
    put_format(b, "{}", x->value);
    put(b, TEXT(", edit: "));
    put_format(b, "{}", x->edit);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void splice_debug(struct builder *b, const struct splice *x) {
    put(b, TEXT("Splice { "));
    put(b, TEXT("states: "));
    put_format(b, "{}", x->states);
    put(b, TEXT(", persist: "));
    put_format(b, "{}", x->persist);
    put(b, TEXT(", derives: "));
    put_format(b, "{}", x->derives);
    put(b, TEXT(", resources: "));
    put_format(b, "{}", x->resources);
    put(b, TEXT(", mutations: "));
    put_format(b, "{}", x->mutations);
    put(b, TEXT(", actions: "));
    put_format(b, "{}", x->actions);
    put(b, TEXT(", tasks: "));
    put_format(b, "{}", x->tasks);
    put(b, TEXT(", sequences: "));
    put_format(b, "{}", x->sequences);
    put(b, TEXT(" }"));
}

void members_line_debug(struct builder *b, const struct members_line *x) {
    put(b, TEXT("MembersLine { "));
    put(b, TEXT("path: "));
    put_text_debug(b, x->path);
    put(b, TEXT(", at: "));
    splice_debug(b, &x->at);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void param_attr_list_debug(struct builder *b, struct param_attr_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        param_attr_debug(b, &x.at[i]);
    }
    put(b, TEXT("]"));
}

void component_param_debug(struct builder *b, const struct component_param *x) {
    put(b, TEXT("ComponentParam { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", kind: "));
    put_text_debug(b, x->kind);
    put(b, TEXT(", default: "));
    put_text_debug(b, x->default_);
    put(b, TEXT(", default_span: "));
    syntax_span_debug(b, x->default_span);
    put(b, TEXT(", attrs: "));
    param_attr_list_debug(b, x->attrs);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void param_value_debug(struct builder *b, const struct param_value *x) {
    switch (x->kind) {
    case PARAM_VALUE_STR:
        put(b, TEXT("Str("));
        put_text_debug(b, x->str);
        put(b, TEXT(")"));
        break;
    case PARAM_VALUE_NUMBER:
        put(b, TEXT("Number("));
        put_f64_debug(b, x->number);
        put(b, TEXT(")"));
        break;
    }
}

void param_attr_debug(struct builder *b, const struct param_attr *x) {
    put(b, TEXT("ParamAttr { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", value: "));
    param_value_debug(b, &x->value);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void sequence_debug(struct builder *b, const struct sequence *x) {
    put(b, TEXT("Sequence { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", gate: "));
    expr_option_debug(b, x->gate);
    put(b, TEXT(", key: "));
    expr_option_debug(b, x->key);
    put(b, TEXT(", tracks: "));
    expr_debug(b, &x->tracks);
    put(b, TEXT(", options: "));
    slice_expr_syntax_span_triple_list_debug(b, x->options);
    put(b, TEXT(", ended: "));
    slice_syntax_span_pair_option_debug(b, x->ended);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void consequence_debug(struct builder *b, enum consequence x) {
    switch (x) {
    case CONSEQUENCE_READS:
        put(b, TEXT("Reads"));
        break;
    case CONSEQUENCE_WRITES:
        put(b, TEXT("Writes"));
        break;
    case CONSEQUENCE_DESTROYS:
        put(b, TEXT("Destroys"));
        break;
    }
}

void tool_debug(struct builder *b, const struct tool *x) {
    put(b, TEXT("Tool { "));
    put(b, TEXT("name: "));
    put_text_debug(b, x->name);
    put(b, TEXT(", consequence: "));
    consequence_debug(b, x->consequence);
    put(b, TEXT(", additive: "));
    put(b, x->additive ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", idempotent: "));
    put(b, x->idempotent ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", closed: "));
    put(b, x->closed ? TEXT("true") : TEXT("false"));
    put(b, TEXT(", description: "));
    put_text_debug(b, x->description);
    put(b, TEXT(", action: "));
    slice_syntax_span_pair_debug(b, &x->action);
    put(b, TEXT(", returns: "));
    expr_option_debug(b, x->returns);
    put(b, TEXT(", fails: "));
    expr_option_debug(b, x->fails);
    put(b, TEXT(", available: "));
    expr_option_debug(b, x->available);
    put(b, TEXT(", span: "));
    syntax_span_debug(b, x->span);
    put(b, TEXT(" }"));
}

void slice_expr_syntax_span_triple_debug(struct builder *b, const struct slice_expr_syntax_span_triple *x) {
    put(b, TEXT("("));
    put_text_debug(b, x->first);
    put(b, TEXT(", "));
    expr_debug(b, &x->second);
    put(b, TEXT(", "));
    syntax_span_debug(b, x->third);
    put(b, TEXT(")"));
}
