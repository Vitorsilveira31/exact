// contract/lower/src/warnings/counts.rs
#include "../lower.h"

static const struct slice_slice_pair IRREGULAR_1[] = {
    {TEXT("people"), TEXT("person")},  {TEXT("children"), TEXT("child")},   {TEXT("men"), TEXT("man")},
    {TEXT("women"), TEXT("woman")},    {TEXT("feet"), TEXT("foot")},        {TEXT("teeth"), TEXT("tooth")},
    {TEXT("mice"), TEXT("mouse")},     {TEXT("geese"), TEXT("goose")},      {TEXT("movies"), TEXT("movie")},
    {TEXT("cookies"), TEXT("cookie")}, {TEXT("calories"), TEXT("calorie")}, {TEXT("lives"), TEXT("life")},
    {TEXT("sizes"), TEXT("size")},     {TEXT("prizes"), TEXT("prize")},     {TEXT("quizzes"), TEXT("quiz")},
    {TEXT("bonuses"), TEXT("bonus")},
};
static const struct slice_slice_pair_list IRREGULAR = {(void *)IRREGULAR_1, 16, 0};
static const struct slice NOT_PLURAL_1[] = {
    TEXT("was"),    TEXT("has"),          TEXT("does"),       TEXT("yes"),      TEXT("its"),
    TEXT("always"), TEXT("perhaps"),      TEXT("whereas"),    TEXT("thus"),     TEXT("lbs"),
    TEXT("hrs"),    TEXT("mins"),         TEXT("secs"),       TEXT("yrs"),      TEXT("pts"),
    TEXT("fps"),    TEXT("kbps"),         TEXT("mbps"),       TEXT("gbps"),     TEXT("ozs"),
    TEXT("kgs"),    TEXT("pcs"),          TEXT("species"),    TEXT("series"),   TEXT("means"),
    TEXT("news"),   TEXT("headquarters"), TEXT("crossroads"), TEXT("aircraft"),
};
static const struct slice_list NOT_PLURAL = {(void *)NOT_PLURAL_1, 29, 0};
static const struct slice LABELS_1[] = {
    TEXT("#"),    TEXT("No."),  TEXT("Ch."),   TEXT("Chapter"), TEXT("Page"),  TEXT("Day"),
    TEXT("Week"), TEXT("Step"), TEXT("Round"), TEXT("Part"),    TEXT("Level"),
};
static const struct slice_list LABELS = {(void *)LABELS_1, 11, 0};

static struct slice_slice_pair_option counts_plural_after(struct slice text);
static bool counts_acronym(struct slice word, struct slice text);
static struct expr_list counts_never_one(const struct expr *cond, bool holds);

static bool counts_all_upper(struct slice word) {
    for (uint32_t i = 0; i < word.length; i++)
        if (!is_ascii_upper(word.at[i]))
            return false;
    return true;
}

// counts.rs:82-117
// The plural noun a template's text opens with after a space, and its singular: `" cards left"`
// is `cards`, `card`.
static struct slice_slice_pair_option counts_plural_after(struct slice text) {
    struct slice rest;
    if (!slice_strip_prefix(text, TEXT(" "), &rest))
        return (struct slice_slice_pair_option){};
    uint32_t letters = 0;
    while (letters < rest.length && is_ascii_letter(rest.at[letters]))
        letters++;
    struct slice word = slice_to(rest, letters);
    struct slice lower = slice_ascii_lower(word);
    EACH (pair, IRREGULAR)
        if (slice_equal(pair->first, lower)) {
            struct slice one = pair->second;
            if (counts_all_upper(word))
                one = slice_ascii_upper(one);
            else if (is_ascii_upper(word.at[0]))
                one = format("{}{}", slice_ascii_upper(slice_to(one, 1)), slice_from(one, 1));
            return (struct slice_slice_pair_option){true, {word, one}};
        }
    bool plural = lower.length >= 3 && slice_ends(lower, TEXT("s")) && !slice_ends(lower, TEXT("ss"))
                  && !slice_ends(lower, TEXT("us")) && !slice_ends(lower, TEXT("is"))
                  && !slice_list_has(NOT_PLURAL, lower) && !counts_acronym(word, text);
    if (!plural)
        return (struct slice_slice_pair_option){};
    struct slice stem;
    struct slice one;
    if (slice_strip_suffix(word, TEXT("ies"), &stem))
        one = format("{}y", stem);
    else if (slice_ends(lower, TEXT("ches")) || slice_ends(lower, TEXT("shes"))
             || slice_ends(lower, TEXT("sses")) || slice_ends(lower, TEXT("xes"))
             || slice_ends(lower, TEXT("zes")))
        one = slice_to(word, word.length - 2);
    else
        one = slice_to(word, word.length - 1);
    return (struct slice_slice_pair_option){true, {word, one}};
}

// counts.rs:121-125
// Whether `word` is an acronym, as in `3 GPS points`: capitals beside words that are not, or that
// no vowel makes a word. In `3 CARDS LEFT` the whole text is in capitals.
static bool counts_acronym(struct slice word, struct slice text) {
    if (!counts_all_upper(word))
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (is_ascii_lower(text.at[i]))
            return true;
    bool vowel = false;
    for (uint32_t i = 0; i < word.length; i++) {
        char c = word.at[i];
        vowel |= c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U' || c == 'Y';
    }
    return !vowel;
}

// counts.rs:128-130
bool counts_next(const struct expr *e) {
    return e->kind == EXPR_BINARY && e->binary.op == BIN_OP_ADD && e->binary.right->kind == EXPR_NUMBER
           && e->binary.right->number.value == 1.0;
}

// The number literal `e` is `v`.
static bool counts_is_number(const struct expr *e, double v) {
    return e->kind == EXPR_NUMBER && e->number.value == v;
}

// counts.rs:134-153
bool counts_on_one(const struct expr *cond) {
    if (cond->kind == EXPR_BINARY) {
        enum bin_op op = cond->binary.op;
        const struct expr *a = cond->binary.left;
        const struct expr *b = cond->binary.right;
        if (op == BIN_OP_AND || op == BIN_OP_OR)
            return counts_on_one(a) || counts_on_one(b);
        if (op < BIN_OP_EQ || op > BIN_OP_GE)
            return false;
        return counts_is_number(a, 1) || counts_is_number(b, 1)
               || ((op == BIN_OP_LT || op == BIN_OP_GE) && counts_is_number(b, 2))
               || ((op == BIN_OP_GT || op == BIN_OP_LE) && counts_is_number(a, 2));
    }
    if (cond->kind == EXPR_UNARY && cond->unary.op == UN_OP_NOT)
        return counts_on_one(cond->unary.operand);
    if (cond->kind == EXPR_TYPED)
        return counts_on_one(cond->typed.value);
    if (cond->kind == EXPR_LET)
        return counts_on_one(cond->let.body);
    return false;
}

// counts.rs:157-179
// The counts that are never one where `cond` is `holds`: `n` for `n > 12` and `12 <= n`, and `-n`
// and `0 - n` for `n < -1` and `n != -1`.
static struct expr_list counts_never_one(const struct expr *cond, bool holds) {
    struct expr_list out = {};
    if (cond->kind != EXPR_BINARY)
        return out;
    enum bin_op op = cond->binary.op;
    const struct expr *a = cond->binary.left;
    const struct expr *b = cond->binary.right;
    if (op == BIN_OP_AND && holds) {
        struct expr_list left = counts_never_one(a, true);
        struct expr_list right = counts_never_one(b, true);
        EXTEND(&out, left);
        EXTEND(&out, right);
        return out;
    }
    if ((op == BIN_OP_EQ && !holds) || (op == BIN_OP_NE && holds)) {
        struct f64_option literal = expr_numeric_literal(b);
        return literal.some && literal.value == -1.0 ? counts_negated(a) : out;
    }
    const struct expr *low;
    const struct expr *high;
    double limit;
    if (holds && op == BIN_OP_GT) {
        low = b, high = a, limit = 1;
    } else if (holds && op == BIN_OP_LT) {
        low = a, high = b, limit = 1;
    } else if (holds && op == BIN_OP_GE) {
        low = b, high = a, limit = 2;
    } else if (holds && op == BIN_OP_LE) {
        low = a, high = b, limit = 2;
    } else {
        return out;
    }
    struct f64_option low_value = expr_numeric_literal(low);
    if (low_value.some && low_value.value >= limit) {
        PUSH(&out, expr_clone(high));
        return out;
    }
    struct f64_option high_value = expr_numeric_literal(high);
    if (high_value.some && high_value.value <= -limit)
        return counts_negated(low);
    return out;
}

// counts.rs:182-189
struct expr_list counts_negated(const struct expr *n) {
    struct syntax_span at = expr_span(n);
    struct expr *zero = BOX(((struct expr){EXPR_NUMBER, .number = {0.0, at}}));
    struct expr_list out = {};
    PUSH(&out, ((struct expr){EXPR_UNARY, .unary = {UN_OP_NEG, BOX(expr_clone(n)), at}}));
    PUSH(&out, ((struct expr){EXPR_BINARY, .binary = {BIN_OP_SUB, zero, BOX(expr_clone(n)), at}}));
    return out;
}

// counts.rs:202-207
void counts_under(struct counts *self, const struct expr *cond, bool holds,
                  void (*visit)(void *context, struct counts *), void *context) {
    uint32_t outside = self->past.count;
    struct expr_list never = counts_never_one(cond, holds);
    EXTEND(&self->past, never);
    visit(context, self);
    self->past.count = outside;
}

// counts.rs:209-211
bool counts_number(const struct counts *self, const struct expr *e, const struct types_scope *scope) {
    struct types_ty ty = {};
    struct type_error error = {};
    return inference_infer(e, scope, self->shapes, &ty, &error) && ty.kind == TYPES_TY_NUMBER;
}

// counts.rs:213-250
void counts_template(struct counts *self, struct template_part_list parts, struct syntax_span span,
                     const struct types_scope *scope) {
    for (uint32_t i = 0; i + 1 < parts.count; i++) {
        if (parts.at[i].kind != TEMPLATE_PART_EXPR || parts.at[i + 1].kind != TEMPLATE_PART_TEXT)
            continue;
        const struct expr *x = &parts.at[i].expr;
        struct slice text = parts.at[i + 1].text;
        if (i >= 1 && parts.at[i - 1].kind == TEMPLATE_PART_TEXT) {
            struct slice before = parts.at[i - 1].text;
            // In `${wide} × ${tall} patches` the noun counts the product.
            if (i > 1 && slice_in(slice_trim(before), "×", "x", "by"))
                continue;
            struct slice_list pieces = slice_split_whitespace(before);
            struct slice *last = LAST(pieces);
            struct slice word = last ? *last : (struct slice){};
            uint32_t first = slice_first(word);
            bool capital = first != NONE && is_uppercase(first);
            if (slice_list_has(LABELS, word) || (counts_next(x) && capital))
                continue;
        }
        struct slice_slice_pair_option plural = counts_plural_after(text);
        if (!plural.some)
            continue;
        struct slice many = plural.value.first;
        struct slice one = plural.value.second;
        bool counted = false;
        EACH (count, self->past)
            if (screens_same(count, x)) {
                counted = true;
                break;
            }
        if (counted || !counts_number(self, x, scope)
            || !u32_u32_u32_u32_tuple_set_add(
                &self->seen,
                (struct u32_u32_u32_u32_tuple){span.source_id, span.line, span.col, span.end_col}))
            continue;
        struct syntax_span at = expr_span(x);
        PUSH(&self->out, ((struct lower_error){
                             TEXT("lower-count-plural"),
                             format("this count reads \"1 {}\" when it is 1: choose the noun by the number, "
                                    "`${{n}} ${{n == 1 ? \"{}\" : \"{}\"}}` with the count as `n`, or a `fn` "
                                    "that words every "
                                    "count (`contract vocab plural`)",
                                    many, one, many),
                             // An argument put in its place keeps the span of where it was passed.
                             (at.source_id == span.source_id && at.line == span.line) ? at : span,
                         }));
    }
}

// The branch of a condition that `counts_under` visits, with what it needs.
struct counts_branch {
    const struct expr *e;
    const struct types_scope *scope;
    bool chosen;
};

static void counts_visit_branch(void *context, struct counts *self) {
    const struct counts_branch *branch = context;
    counts_expr(self, branch->e, branch->scope, branch->chosen);
}

// The type of `e`, or unknown when it does not infer.
static struct types_ty counts_type_or_unknown(const struct expr *e, const struct types_scope *scope,
                                              const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (inference_infer(e, scope, shapes, &ty, &error))
        return ty;
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// counts.rs:253-313
void counts_expr(struct counts *self, const struct expr *e, const struct types_scope *scope, bool chosen) {
    switch (e->kind) {
    case EXPR_TEMPLATE:
        if (!chosen)
            counts_template(self, e->template.parts, e->template.span, scope);
        EACH (part, e->template.parts)
            if (part->kind == TEMPLATE_PART_EXPR)
                counts_expr(self, &part->expr, scope, chosen);
        return;
    case EXPR_TERNARY: {
        const struct expr *cond = e->ternary.condition;
        counts_expr(self, cond, scope, chosen);
        bool inner_chosen = chosen || counts_on_one(cond);
        struct counts_branch yes = {e->ternary.yes, scope, inner_chosen};
        struct counts_branch no = {e->ternary.no, scope, inner_chosen};
        counts_under(self, cond, true, counts_visit_branch, &yes);
        counts_under(self, cond, false, counts_visit_branch, &no);
        return;
    }
    case EXPR_MATCH: {
        counts_expr(self, e->match.subject, scope, chosen);
        struct types_ty subject = counts_type_or_unknown(e->match.subject, scope, self->shapes);
        struct types_ty bound =
            subject.kind == TYPES_TY_OPTION ? *subject.option : (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_region(&inner,
                                (struct slice_ref_types_ty_triple_option){
                                    true, {e->match.var, (struct ref){REF_BOUND, .bound = 0}, bound}});
        counts_expr(self, e->match.some, &inner, chosen);
        counts_expr(self, e->match.none, scope, chosen);
        return;
    }
    case EXPR_LET: {
        counts_expr(self, e->let.value, scope, chosen);
        struct types_scope inner = types_scope_clone(scope);
        struct types_ty ty = counts_type_or_unknown(e->let.value, scope, self->shapes);
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names,
             ((struct slice_ref_types_ty_triple){e->let.name, (struct ref){REF_BOUND, .bound = 0}, ty}));
        types_scope_push(&inner, names);
        counts_expr(self, e->let.body, &inner, chosen);
        return;
    }
    case EXPR_ARROW: {
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list names = {};
        EACH (param, e->arrow.params)
            PUSH(&names, ((struct slice_ref_types_ty_triple){*param, (struct ref){REF_BOUND, .bound = 0},
                                                             (struct types_ty){.kind = TYPES_TY_UNKNOWN}}));
        types_scope_push(&inner, names);
        counts_expr(self, e->arrow.body, &inner, chosen);
        return;
    }
    default:
        EACH (operand, expr_operands(e))
            counts_expr(self, *operand, scope, chosen);
        return;
    }
}
