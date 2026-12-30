// contract/lower/src/warnings/transform.rs
#include "../lower.h"

static void transform_walk_collect_dependencies(const struct transform_walk *self, const struct expr *value,
                                                struct u32_set *out);

// The last local of `name` in scope, which shadows the earlier ones.
static const struct transform_local *transform_walk_local(const struct transform_walk *self,
                                                          struct slice name) {
    EACH_BACK (local, self->locals) {
        if (slice_equal(local->name, name))
            return local;
    }
    return nullptr;
}

// transform.rs:361-369
static struct expr_option transform_walk_resolve(void *context, struct slice name) {
    const struct transform_walk *self = context;
    const struct transform_local *local = transform_walk_local(self, name);
    if (!local)
        return (struct expr_option){};
    struct expr ident = {EXPR_IDENT, .ident = {local->symbol, {}}};
    return (struct expr_option){true, ident};
}

// transform.rs:361-369
struct expr_option transform_walk_read(const struct transform_walk *self, const struct expr *value) {
    return transform_read(value, transform_walk_resolve, (void *)self);
}

// transform.rs:371-374
struct expr_option transform_walk_name(const struct transform_walk *self, const struct expr *value) {
    struct expr_option resolved = transform_walk_read(self, value);
    if (!resolved.some || !transform_simple(&resolved.value))
        return (struct expr_option){};
    return resolved;
}

// transform.rs:379-383
bool transform_walk_varies(const struct transform_walk *self, const struct expr *value) {
    struct u32_set tags = transform_walk_dependencies(self, value);
    EACH (tag, tags) {
        if (transform_walk_multiple(self, *tag))
            return true;
    }
    return false;
}

// transform.rs:385-389
struct u32_set transform_walk_dependencies(const struct transform_walk *self, const struct expr *value) {
    struct u32_set out = {};
    transform_walk_collect_dependencies(self, value, &out);
    return out;
}

// transform.rs:391-474
static void transform_walk_collect_dependencies(const struct transform_walk *self, const struct expr *value,
                                                struct u32_set *out) {
    switch (value->kind) {
    case EXPR_IDENT: {
        const struct transform_local *local = transform_walk_local(self, value->ident.name);
        if (local) {
            EACH (tag, local->dependencies)
                u32_set_add(out, *tag);
            return;
        }
        EACH (scoped, self->scoped) {
            if (!slice_equal(scoped->first, value->ident.name))
                continue;
            EACH (region, self->regions) {
                if (region->first != scoped->second)
                    continue;
                EACH (loop, region->second)
                    u32_set_add(out, *loop);
                break;
            }
        }
        return;
    }
    case EXPR_MEMBER:
        transform_walk_collect_dependencies(self, value->member.base, out);
        return;
    case EXPR_UNARY:
        transform_walk_collect_dependencies(self, value->unary.operand, out);
        return;
    case EXPR_SOME:
        transform_walk_collect_dependencies(self, value->some.value, out);
        return;
    case EXPR_NAMED_ARG:
        transform_walk_collect_dependencies(self, value->named_arg.value, out);
        return;
    case EXPR_TYPED:
        transform_walk_collect_dependencies(self, value->typed.value, out);
        return;
    case EXPR_PARSE_ID:
        transform_walk_collect_dependencies(self, value->parse_id.expr, out);
        return;
    case EXPR_BINARY:
        transform_walk_collect_dependencies(self, value->binary.left, out);
        transform_walk_collect_dependencies(self, value->binary.right, out);
        return;
    case EXPR_LET:
        transform_walk_collect_dependencies(self, value->let.value, out);
        transform_walk_collect_dependencies(self, value->let.body, out);
        return;
    case EXPR_TERNARY:
        transform_walk_collect_dependencies(self, value->ternary.condition, out);
        transform_walk_collect_dependencies(self, value->ternary.yes, out);
        transform_walk_collect_dependencies(self, value->ternary.no, out);
        return;
    case EXPR_CALL:
        EACH (arg, value->call.args)
            transform_walk_collect_dependencies(self, arg, out);
        return;
    case EXPR_LIST:
        EACH (item, value->list.items)
            transform_walk_collect_dependencies(self, item, out);
        return;
    case EXPR_ENUM_VARIANT:
        EACH (arg, value->enum_variant.args)
            transform_walk_collect_dependencies(self, arg, out);
        return;
    case EXPR_RECORD_UPDATE:
        transform_walk_collect_dependencies(self, value->record_update.base, out);
        EACH (field, value->record_update.fields)
            transform_walk_collect_dependencies(self, field, out);
        return;
    case EXPR_TEMPLATE:
        EACH (part, value->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR)
                transform_walk_collect_dependencies(self, &part->expr, out);
        }
        return;
    case EXPR_MATCH:
        transform_walk_collect_dependencies(self, value->match.subject, out);
        transform_walk_collect_dependencies(self, value->match.some, out);
        transform_walk_collect_dependencies(self, value->match.none, out);
        return;
    case EXPR_ENUM_MATCH:
        transform_walk_collect_dependencies(self, value->enum_match.subject, out);
        if (value->enum_match.outcome && value->enum_match.outcome->gate)
            transform_walk_collect_dependencies(self, value->enum_match.outcome->gate, out);
        EACH (arm, value->enum_match.arms)
            transform_walk_collect_dependencies(self, &arm->body, out);
        return;
    case EXPR_OUTCOME_IS:
        transform_walk_collect_dependencies(self, value->outcome_is.subject, out);
        return;
    case EXPR_ARROW:
        transform_walk_collect_dependencies(self, value->arrow.body, out);
        return;
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        return;
    }
}

// transform.rs:476-495
const struct ancestor *transform_walk_target(const struct transform_walk *self, const struct expr *value) {
    struct expr_option name = transform_walk_name(self, value);
    if (!name.some)
        return nullptr;
    if (name.value.kind == EXPR_STR && name.value.str.text.length == 0)
        return nullptr;
    const struct ancestor *target = nullptr;
    EACH (ancestor, self->ancestors) {
        if (!ancestor->name.some)
            return nullptr;
        const struct expr *id = &ancestor->name.value;
        if (expr_equal(id, &name.value)) {
            if (target)
                return nullptr;
            target = ancestor;
        } else if (miswiring_names_may_match(id, &name.value)) {
            // Different computed names might still name the same ancestor.
            return nullptr;
        }
    }
    return target;
}

// transform.rs:498-500
const struct ast_attr *transform_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (candidate, attrs) {
        if (slice_equal(candidate->name, name))
            return candidate;
    }
    return nullptr;
}

// transform.rs:502-509
struct bool_option transform_match_arm(const struct expr *subject) {
    switch (subject->kind) {
    case EXPR_SOME:
        return (struct bool_option){true, false};
    case EXPR_NONE:
        return (struct bool_option){true, true};
    case EXPR_TYPED:
        return transform_match_arm(subject->typed.value);
    default:
        return (struct bool_option){};
    }
}

// transform.rs:512-518
struct bool_option transform_taken(enum transform_test test, struct expr_option value) {
    if (!value.some)
        return (struct bool_option){};
    if (test == TRANSFORM_TEST_COND && value.value.kind == EXPR_BOOL)
        return (struct bool_option){true, !value.value.bool_.value};
    if (test == TRANSFORM_TEST_SUBJECT)
        return transform_match_arm(&value.value);
    return (struct bool_option){};
}

// transform.rs:521-532
struct expr_bool_pair transform_polarity(const struct expr *guard, bool arm) {
    if (guard->kind == EXPR_UNARY && guard->unary.op == UN_OP_NOT) {
        struct expr_bool_pair inner = transform_polarity(guard->unary.operand, arm);
        return (struct expr_bool_pair){inner.first, !inner.second};
    }
    if (guard->kind == EXPR_BINARY && guard->binary.op == BIN_OP_NE) {
        struct expr equal = {EXPR_BINARY,
                             .binary = {BIN_OP_EQ, BOX(expr_clone(guard->binary.left)),
                                        BOX(expr_clone(guard->binary.right)), guard->binary.span}};
        return (struct expr_bool_pair){equal, !arm};
    }
    return (struct expr_bool_pair){expr_clone(guard), arm};
}

// transform.rs:535-553
struct size_option transform_unique_index(const struct expr *guard, struct slice_option index, bool arm) {
    if (guard->kind != EXPR_BINARY)
        return (struct size_option){};
    bool wanted = (guard->binary.op == BIN_OP_EQ && !arm) || (guard->binary.op == BIN_OP_NE && arm);
    if (!wanted)
        return (struct size_option){};
    const struct expr *a = guard->binary.left;
    const struct expr *b = guard->binary.right;
    const struct slice *name;
    double value;
    if (a->kind == EXPR_IDENT && b->kind == EXPR_NUMBER) {
        name = &a->ident.name;
        value = b->number.value;
    } else if (a->kind == EXPR_NUMBER && b->kind == EXPR_IDENT) {
        name = &b->ident.name;
        value = a->number.value;
    } else {
        return (struct size_option){};
    }
    bool same = index.some && slice_equal(index.value, *name);
    if (!same || !(value >= 0.0 && value < (double)SIZE_MAX && trunc(value) == value))
        return (struct size_option){};
    return (struct size_option){true, (size_t)value};
}

// transform.rs:556-566
bool transform_simple(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
    case EXPR_IDENT:
        return true;
    case EXPR_MEMBER:
        return transform_simple(value->member.base);
    case EXPR_TEMPLATE:
        EACH (part, value->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR && !transform_simple(&part->expr))
                return false;
        }
        return true;
    default:
        return false;
    }
}

static struct expr_option transform_some(struct expr value) {
    return (struct expr_option){true, value};
}

static bool transform_is_literal(const struct expr *value) {
    return value->kind == EXPR_NUMBER || value->kind == EXPR_STR || value->kind == EXPR_BOOL
           || value->kind == EXPR_NONE;
}

// The value of `a op b` when both sides are known: literals compare, numbers order, and `and` / `or`
// decide on one known side.
static struct bool_option transform_fold(enum bin_op op, const struct expr *a, const struct expr *b) {
    if ((op == BIN_OP_EQ || op == BIN_OP_NE) && transform_is_literal(a) && transform_is_literal(b))
        return (struct bool_option){true, expr_equal(a, b) == (op == BIN_OP_EQ)};
    if (a->kind == EXPR_NUMBER && b->kind == EXPR_NUMBER) {
        double x = a->number.value;
        double y = b->number.value;
        switch (op) {
        case BIN_OP_LT:
            return (struct bool_option){true, x < y};
        case BIN_OP_LE:
            return (struct bool_option){true, x <= y};
        case BIN_OP_GT:
            return (struct bool_option){true, x > y};
        case BIN_OP_GE:
            return (struct bool_option){true, x >= y};
        default:
            break;
        }
    }
    if (op == BIN_OP_AND
        && ((a->kind == EXPR_BOOL && !a->bool_.value) || (b->kind == EXPR_BOOL && !b->bool_.value)))
        return (struct bool_option){true, false};
    if (op == BIN_OP_OR
        && ((a->kind == EXPR_BOOL && a->bool_.value) || (b->kind == EXPR_BOOL && b->bool_.value)))
        return (struct bool_option){true, true};
    if ((op == BIN_OP_AND || op == BIN_OP_OR) && a->kind == EXPR_BOOL && b->kind == EXPR_BOOL) {
        bool value =
            op == BIN_OP_AND ? (a->bool_.value && b->bool_.value) : (a->bool_.value || b->bool_.value);
        return (struct bool_option){true, value};
    }
    return (struct bool_option){};
}

static struct expr_option transform_read_template(const struct expr *value,
                                                  struct expr_option (*resolve)(void *context, struct slice),
                                                  void *context) {
    struct syntax_span span = {};
    struct template_part_list result = {};
    struct builder text = {};
    EACH (part, value->template.parts) {
        if (part->kind == TEMPLATE_PART_TEXT) {
            put(&text, part->text);
            continue;
        }
        struct expr_option piece_option = transform_read(&part->expr, resolve, context);
        if (!piece_option.some)
            return (struct expr_option){};
        struct expr piece = piece_option.value;
        switch (piece.kind) {
        case EXPR_STR:
            put(&text, piece.str.text);
            break;
        case EXPR_NUMBER:
            js_push_js(piece.number.value, &text);
            break;
        case EXPR_BOOL:
            put(&text, piece.bool_.value ? TEXT("true") : TEXT("false"));
            break;
        default: {
            if (built(&text).length) {
                struct template_part literal = {TEMPLATE_PART_TEXT, .text = built(&text)};
                PUSH(&result, literal);
                text = (struct builder){};
            }
            struct template_part expr_part = {TEMPLATE_PART_EXPR, .expr = piece};
            PUSH(&result, expr_part);
            break;
        }
        }
    }
    if (!result.count)
        return transform_some((struct expr){EXPR_STR, .str = {built(&text), span}});
    if (built(&text).length) {
        struct template_part literal = {TEMPLATE_PART_TEXT, .text = built(&text)};
        PUSH(&result, literal);
    }
    return transform_some((struct expr){EXPR_TEMPLATE, .template = {result, span}});
}

static struct expr_option transform_read_ternary(const struct expr *value,
                                                 struct expr_option (*resolve)(void *context, struct slice),
                                                 void *context) {
    struct syntax_span span = {};
    struct expr_option condition = transform_read(value->ternary.condition, resolve, context);
    if (!condition.some)
        return (struct expr_option){};
    if (condition.value.kind == EXPR_BOOL)
        return transform_read(condition.value.bool_.value ? value->ternary.yes : value->ternary.no, resolve,
                              context);
    struct expr_option yes = transform_read(value->ternary.yes, resolve, context);
    if (!yes.some)
        return (struct expr_option){};
    struct expr_option no = transform_read(value->ternary.no, resolve, context);
    if (!no.some)
        return (struct expr_option){};
    return transform_some(
        (struct expr){EXPR_TERNARY, .ternary = {BOX(condition.value), BOX(yes.value), BOX(no.value), span}});
}

static struct expr_option transform_read_unary(const struct expr *value,
                                               struct expr_option (*resolve)(void *context, struct slice),
                                               void *context) {
    struct syntax_span span = {};
    struct expr_option operand_option = transform_read(value->unary.operand, resolve, context);
    if (!operand_option.some)
        return (struct expr_option){};
    struct expr operand = operand_option.value;
    if (value->unary.op == UN_OP_NEG && operand.kind == EXPR_NUMBER)
        return transform_some((struct expr){EXPR_NUMBER, .number = {-operand.number.value, span}});
    if (value->unary.op == UN_OP_NOT && operand.kind == EXPR_BOOL)
        return transform_some((struct expr){EXPR_BOOL, .bool_ = {!operand.bool_.value, span}});
    return transform_some((struct expr){EXPR_UNARY, .unary = {value->unary.op, BOX(operand), span}});
}

static struct expr_option transform_read_binary(const struct expr *value,
                                                struct expr_option (*resolve)(void *context, struct slice),
                                                void *context) {
    struct syntax_span span = {};
    struct expr_option left = transform_read(value->binary.left, resolve, context);
    if (!left.some)
        return (struct expr_option){};
    struct expr_option right = transform_read(value->binary.right, resolve, context);
    if (!right.some)
        return (struct expr_option){};
    struct bool_option known = transform_fold(value->binary.op, &left.value, &right.value);
    if (known.some)
        return transform_some((struct expr){EXPR_BOOL, .bool_ = {known.value, span}});
    return transform_some(
        (struct expr){EXPR_BINARY, .binary = {value->binary.op, BOX(left.value), BOX(right.value), span}});
}

// transform.rs:570-662
struct expr_option transform_read(const struct expr *value,
                                  struct expr_option (*resolve)(void *context, struct slice), void *context) {
    struct syntax_span span = {};
    switch (value->kind) {
    case EXPR_IDENT: {
        struct expr_option resolved = resolve(context, value->ident.name);
        if (resolved.some)
            return resolved;
        return transform_some((struct expr){EXPR_IDENT, .ident = {value->ident.name, span}});
    }
    case EXPR_STR:
        return transform_some((struct expr){EXPR_STR, .str = {value->str.text, span}});
    case EXPR_NUMBER:
        return transform_some((struct expr){EXPR_NUMBER, .number = {value->number.value, span}});
    case EXPR_BOOL:
        return transform_some((struct expr){EXPR_BOOL, .bool_ = {value->bool_.value, span}});
    case EXPR_NONE:
        return transform_some((struct expr){EXPR_NONE, .none = span});
    case EXPR_SOME: {
        struct expr_option inner = transform_read(value->some.value, resolve, context);
        if (!inner.some)
            return (struct expr_option){};
        return transform_some((struct expr){EXPR_SOME, .some = {BOX(inner.value), span}});
    }
    case EXPR_TYPED:
        return transform_read(value->typed.value, resolve, context);
    case EXPR_MEMBER: {
        struct expr_option base = transform_read(value->member.base, resolve, context);
        if (!base.some)
            return (struct expr_option){};
        return transform_some(
            (struct expr){EXPR_MEMBER, .member = {BOX(base.value), value->member.field, span}});
    }
    case EXPR_TEMPLATE:
        return transform_read_template(value, resolve, context);
    case EXPR_TERNARY:
        return transform_read_ternary(value, resolve, context);
    case EXPR_UNARY:
        return transform_read_unary(value, resolve, context);
    case EXPR_BINARY:
        return transform_read_binary(value, resolve, context);
    default:
        return (struct expr_option){};
    }
}
