// contract/syntax/src/parser/sequence.rs
#include "../syntax.h"

// `mount`, or a gate: `when cond`, `key=expr` or both in either order (a key alone means `when true`),
// spelled as `for` spells its key. `out` is none when the next word is none of them, for the caller to refuse.
// sequence.rs:13-31
bool parser_gate(struct parser *self, struct expr_option_expr_option_pair_option *out,
                 struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("mount"))) {
        parser_next(self);
        *out = (struct expr_option_expr_option_pair_option){true, {}};
        return true;
    }
    struct expr_option gate = {}, key = {};
    for (;;) {
        if (!gate.some && parser_at_ident(self, TEXT("when"))) {
            parser_next(self);
            struct expr value;
            TRY(parser_expr(self, &value, error));
            gate = (struct expr_option){true, value};
        } else if (!key.some && parser_at_ident(self, TEXT("key"))) {
            parser_next(self);
            struct syntax_span equals;
            TRY(parser_expect_punct(self, TEXT("="), &equals, error));
            struct expr value;
            TRY(parser_expr(self, &value, error));
            key = (struct expr_option){true, value};
        } else {
            *out = (struct expr_option_expr_option_pair_option){gate.some || key.some, {gate, key}};
            return true;
        }
    }
}

// The `play` call of a sequence body, once the block has read it.
struct play_body {
    bool some;
    struct expr_list args;
    struct syntax_span at;
};

static bool sequence_body_line(void *context, struct parser *p, struct syntax_error *error) {
    struct play_body *play = context;
    struct syntax_span at = parser_peek(p)->span;
    if (play->some)
        return parser_err(p, TEXT("contract-sequence-body"), SEQUENCE_BODY, error);
    struct expr call;
    TRY(parser_expr(p, &call, error));
    if (call.kind != EXPR_CALL) {
        *error = (struct syntax_error){TEXT("contract-sequence-body"), SEQUENCE_BODY, at};
        return false;
    }
    if (!slice_is(call.call.name, "play")) {
        *error = (struct syntax_error){
            TEXT("contract-sequence-body"),
            format("`{}(…)` is not `play`: {}", call.call.name, SEQUENCE_BODY),
            at,
        };
        return false;
    }
    TRY(parser_newline(p, error));
    *play = (struct play_body){true, call.call.args, at};
    return true;
}

// sequence.rs:33-118
bool parser_sequence(struct parser *self, struct sequence *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("sequence"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct expr_option_expr_option_pair_option head;
    TRY(parser_gate(self, &head, error));
    if (!head.some)
        return parser_err(self, TEXT("syntax-task-start"),
                          format("`sequence {}` plays from `mount`, or while a condition holds: `when cond`, "
                                 "`when cond key=expr` or `key=expr`",
                                 name),
                          error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct play_body play = {};
    TRY(parser_block(self, sequence_body_line, &play, error));
    if (!play.some) {
        *error = (struct syntax_error){TEXT("contract-sequence-body"), SEQUENCE_BODY, span};
        return false;
    }

    struct expr_list args = play.args;
    if (!args.count || args.at[0].kind == EXPR_NAMED_ARG) {
        *error = (struct syntax_error){
            TEXT("contract-sequence-body"),
            format("`play` takes the tracks first: {}", SEQUENCE_BODY),
            play.at,
        };
        return false;
    }
    struct expr tracks = args.at[0];
    struct slice_expr_syntax_span_triple_list options = {};
    struct slice_syntax_span_pair_option ended = {};
    for (uint32_t i = 1; i < args.count; i++) {
        struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG) {
            *error = (struct syntax_error){
                TEXT("contract-sequence-body"),
                format("after the tracks, each argument is named: {}", SEQUENCE_BODY),
                expr_span(arg),
            };
            return false;
        }
        struct slice option = arg->named_arg.name;
        struct expr *value = arg->named_arg.value;
        struct syntax_span option_span = arg->named_arg.span;
        if (!slice_is(option, "ended")) {
            PUSH(&options, {option, *value, option_span});
            continue;
        }
        if (value->kind != EXPR_IDENT) {
            *error = (struct syntax_error){
                TEXT("contract-sequence-body"),
                TEXT("`ended=` names an action: `ended=finished`"),
                expr_span(value),
            };
            return false;
        }
        if (ended.some)
            return parser_duplicate(TEXT("play option"), TEXT("ended"), option_span, option_span, error);
        ended = (struct slice_syntax_span_pair_option){true, {value->ident.name, value->ident.span}};
    }

    *out = (struct sequence){
        .name = name,
        .gate = head.value.first,
        .key = head.value.second,
        .tracks = tracks,
        .options = options,
        .ended = ended,
        .span = span,
    };
    return true;
}
