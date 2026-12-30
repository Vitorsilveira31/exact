// contract/syntax/src/parser/drag.rs
#include "../syntax.h"

static bool parser_drag_observations(struct parser *self, struct during_op_list *out,
                                     struct syntax_error *error);
static bool drag_during_read(struct slice op);

// drag.rs:6-57
bool parser_offer_step(struct parser *self, struct slice target, struct syntax_span span,
                       struct test_steps_step *out, struct syntax_error *error) {
    bool drop = parser_at_ident(self, TEXT("drop"));
    parser_next(self);
    struct drag_offer offer = {};
    for (;;) {
        if (parser_at_ident(self, TEXT("item"))) {
            parser_next(self);
            struct slice item_type = {}, item_data = {};
            TRY(parser_str_lit(self, TEXT("the item type"), &item_type, error));
            TRY(parser_str_lit(self, TEXT("the item data"), &item_data, error));
            struct slice_slice_pair item = {item_type, item_data};
            PUSH(&offer.items, item);
        } else if (parser_at_ident(self, TEXT("file"))) {
            parser_next(self);
            struct slice file = {};
            TRY(parser_str_lit(self, TEXT("a file path"), &file, error));
            if (!file.length)
                return parser_err(self, TEXT("syntax-expected-step"), TEXT("an offered file needs a path"),
                                  error);
            PUSH(&offer.files, file);
        } else if (parser_at_ident(self, TEXT("text")) && !offer.text.some) {
            parser_next(self);
            struct slice text = {};
            TRY(parser_str_lit(self, TEXT("the offered text"), &text, error));
            offer.text = (struct slice_option){true, text};
        } else if (parser_at_ident(self, TEXT("url")) && !offer.url.some) {
            parser_next(self);
            struct slice url = {};
            TRY(parser_str_lit(self, TEXT("the offered URL"), &url, error));
            offer.url = (struct slice_option){true, url};
        } else {
            break;
        }
    }
    if (drag_offer_equal(&offer, &(const struct drag_offer){}))
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("offer at least one item, file, text or url"), error);
    struct drag_offer *boxed = BOX(offer);
    struct tap_form form = {};
    if (drop) {
        bool refused = parser_at_ident(self, TEXT("refused"));
        if (refused)
            parser_next(self);
        form = (struct tap_form){.kind = TAP_FORM_DROP, .drop = {.offer = boxed, .refused = refused}};
    } else {
        form = (struct tap_form){.kind = TAP_FORM_DRAG_ENTER, .drag_enter = boxed};
    }
    TRY(parser_newline(self, error));
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_TAP,
                                    .tap = {.target = target, .form = form, .modifiers = {}, .span = span}};
    return true;
}

// drag.rs:59-144
bool parser_drag_step(struct parser *self, struct slice target, struct syntax_span span,
                      struct test_steps_step *out, struct syntax_error *error) {
    parser_next(self);
    // `drag to "B" [at x y]` (LLP 1094 D12) or `drag dx dy`.
    double dx = 0, dy = 0;
    struct slice_f64_f64_pair_option_pair_option to = {};
    if (parser_at_ident(self, TEXT("to"))) {
        parser_next(self);
        struct slice end = {};
        TRY(parser_str_lit(self, TEXT("the testId the drag ends on"), &end, error));
        struct f64_f64_pair_option at = {};
        if (parser_at_ident(self, TEXT("at"))) {
            parser_next(self);
            double x = 0, y = 0;
            TRY(parser_step_number(self, TEXT("the end's x in the node's box"), &x, error));
            TRY(parser_step_number(self, TEXT("the end's y in the node's box"), &y, error));
            at = (struct f64_f64_pair_option){true, {x, y}};
        }
        to = (struct slice_f64_f64_pair_option_pair_option){true, {end, at}};
    } else {
        TRY(parser_step_number(self, TEXT("the drag's dx in points"), &dx, error));
        TRY(parser_step_number(self, TEXT("the drag's dy in points"), &dy, error));
    }
    struct drag_leg first = {};
    struct drag_leg_list path = {};

    struct f64_option press = {};
    struct f64_f64_pair_option from = {};
    bool mouse = false;
    struct slice_option into = {};
    for (;;) {
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind != TOKEN_KIND_IDENT)
            break;
        struct slice word = kind->ident;
        parser_next(self);
        if (slice_is(word, "then") && !to.some && path.count < 7) {
            struct drag_leg next = {};
            TRY(parser_step_number(self, TEXT("the next horizontal displacement"), &next.dx, error));
            TRY(parser_step_number(self, TEXT("the next vertical displacement"), &next.dy, error));
            PUSH(&path, next);
            continue;
        }
        bool initial = path.count == 0;
        struct drag_leg *leg = path.count ? LAST(path) : &first;
        if (leg->during.count)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("`during` ends a move, followed only by `then`"), error);
        if (slice_is(word, "mouse") && initial && !mouse) {
            mouse = true;
        } else if (slice_is(word, "into") && initial && !into.some) {
            struct syntax_span keyboard_span = {};
            TRY(parser_expect_word(self, TEXT("keyboard"), &keyboard_span, error));
            into = (struct slice_option){true, TEXT("keyboard")};
        } else if (slice_is(word, "from") && initial && !from.some) {
            double x = 0, y = 0;
            TRY(parser_step_number(self, TEXT("the start's x in the node's box"), &x, error));
            TRY(parser_step_number(self, TEXT("the start's y in the node's box"), &y, error));
            from = (struct f64_f64_pair_option){true, {x, y}};
        } else if (slice_is(word, "press") && initial && !press.some) {
            double ms = 0;
            TRY(parser_step_number(self, TEXT("milliseconds"), &ms, error));
            press = (struct f64_option){true, ms};
        } else if (slice_is(word, "hold") && !leg->hold.some) {
            double ms = 0;
            TRY(parser_step_number(self, TEXT("milliseconds"), &ms, error));
            leg->hold = (struct f64_option){true, ms};
        } else if (slice_is(word, "over") && !leg->over.some) {
            double ms = 0;
            TRY(parser_step_number(self, TEXT("milliseconds"), &ms, error));
            leg->over = (struct f64_option){true, ms};
        } else if (slice_is(word, "during")) {
            struct during_op_list ops = {};
            TRY(parser_drag_observations(self, &ops, error));
            leg->during = ops;
        } else {
            return parser_err(self, TEXT("syntax-expected-step"),
                              format("unexpected or repeated `{}` in this drag move", word), error);
        }
    }
    TRY(parser_newline(self, error));
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_DRAG,
                                    .drag = {.target = target,
                                             .dx = dx,
                                             .dy = dy,
                                             .to = to,
                                             .from = from,
                                             .mouse = mouse,
                                             .into = into,
                                             .press = press,
                                             .over = first.over,
                                             .hold = first.hold,
                                             .during = first.during,
                                             .path = path,
                                             .span = span}};
    return true;
}

static void drag_observation_span(void *context, struct syntax_span *span) {
    *span = *(const struct syntax_span *)context;
}

// drag.rs:146-193
static bool parser_drag_observations(struct parser *self, struct during_op_list *out,
                                     struct syntax_error *error) {
    struct during_op_list ops = {};
    uint32_t assertions = 0;
    for (;;) {
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind != TOKEN_KIND_STR)
            break;
        struct slice op = kind->str;
        struct syntax_span span = parser_next(self).span;
        if (slice_find(op, TEXT("\n"), 0) != NONE || slice_find(op, TEXT("\r"), 0) != NONE)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("each drag observation takes one line"), error);
        if (drag_during_read(op)) {
            struct during_op item = {.kind = DURING_OP_READ, .read = op};
            PUSH(&ops, item);
            continue;
        }
        struct slice_list words = slice_split_whitespace(op);
        if (!(words.count && slice_is(words.at[0], "expect")) || assertions == 32)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("use a read, clock or up to 32 expectations per move"), error);
        struct slice input = slice_trim(op);
        struct lexer_token_list tokens = {};
        struct lex_error lex = {};
        if (!lexer_lexer_tokenize(input, 1, &tokens, &lex)) {
            *error = (struct syntax_error){lex.id, lex.message, span};
            return false;
        }
        struct parser nested = parser_for_file(tokens, input);
        struct test_steps_step step = {};
        struct syntax_error nested_error = {};
        if (!parser_step(&nested, &step, &nested_error)) {
            nested_error.span = span;
            *error = nested_error;
            return false;
        }
        if (parser_peek_kind(&nested)->kind != TOKEN_KIND_EOF
            || (step.kind != TEST_STEPS_STEP_EXPECT_STATE && step.kind != TEST_STEPS_STEP_EXPECT_TREE
                && step.kind != TEST_STEPS_STEP_EXPECT_TEXT))
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("expected one state, tree or text assertion"), error);
        test_steps_step_visit_spans(&step, drag_observation_span, &span);
        struct during_op item = {.kind = DURING_OP_EXPECT, .expect = BOX(step)};
        PUSH(&ops, item);
        assertions++;
    }
    if (!ops.count)
        return parser_err(self, TEXT("syntax-expected-step"), TEXT("`during` needs a quoted observation"),
                          error);
    *out = ops;
    return true;
}

// drag.rs:198-207
// A drag's `during` op is a read or the clock, not a second finger. A filmed screenshot (`over …
// every`) loops on the clock.
static bool drag_during_read(struct slice op) {
    struct slice_list words = slice_split_whitespace(op);
    if (!words.count)
        return false;
    struct slice head = words.at[0];
    return slice_in(head, "tree", "layout", "state", "logs", "screenshot", "clock")
           && !(slice_is(head, "screenshot") && words.count > 2 && slice_is(words.at[2], "over"));
}
