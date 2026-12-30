// kernel/style/src/style/calc/substitute.rs
#include "../../style.h"

static bool substitute_walk_text(struct slice text, const struct env_env *env, struct substitute_sink *sink);

// substitute.rs:21-30
void substitute_sink_push(struct substitute_sink *self, struct slice token) {
    if (self->prev.some) {
        struct builder scratch = {};
        struct slice previous = slice_range(self->out, self->prev.value.first, self->prev.value.second);
        if (!substitute_apart(previous, token, &scratch))
            self->out = format("{}/**/", self->out);
    }
    size_t start = self->out.length;
    self->out = format("{}{}", self->out, token);
    self->prev = (struct size_size_pair_option){true, {start, self->out.length}};
}

// substitute.rs:36-44
struct slice_option calc_substitute_substitute(struct slice text, const struct env_env *env) {
    struct substitute_sink sink = {};
    if (!substitute_walk_text(text, env, &sink))
        return (struct slice_option){};
    return (struct slice_option){true, sink.out};
}

// substitute.rs:46-49
static bool substitute_walk_text(struct slice text, const struct env_env *env, struct substitute_sink *sink) {
    struct css_parser p = css_parser_new(text);
    struct css_error ignored;
    return substitute_walk(&p, env, sink, &ignored);
}

// substitute.rs:54-97
bool substitute_walk(struct css_parser *p, const struct env_env *env, struct substitute_sink *sink,
                     struct css_error *error) {
    for (;;) {
        size_t start = css_position(p);
        struct css_token token;
        struct css_error ignored;
        if (!css_next_including_whitespace_and_comments(p, &token, &ignored))
            return true;
        if (token.kind == CSS_COMMENT)
            continue;
        if (token.kind == CSS_FUNCTION && env && slice_equal_ignore_case(token.text, TEXT("env"))) {
            struct css_parser inner = css_enter(p);
            struct env_term_slice_option_pair parts = {};
            struct fail why;
            bool ok = parse_env_parts(&inner, 0, &parts, &why);
            if (!ok)
                *error = css_custom(nullptr);
            if (!css_leave(p, &inner, ok, error))
                return false;
            struct env_term term = parts.first;
            bool done;
            if (env_term_value(term, env).some) {
                // Defined: the variable itself, its fallback unused
                struct builder text = {};
                text_env(term, &text);
                done = substitute_walk_text(built(&text), nullptr, sink);
            } else if (parts.second.some) {
                // The fallback's own `env()` may need substituting too
                done = substitute_walk_text(parts.second.value, env, sink);
            } else {
                done = false;
            }
            if (!done) {
                *error = css_custom(nullptr);
                return false;
            }
            continue;
        }
        struct slice close;
        if (token.kind == CSS_FUNCTION || token.kind == CSS_PARENTHESIS_BLOCK) {
            close = TEXT(")");
        } else if (token.kind == CSS_SQUARE_BRACKET_BLOCK) {
            close = TEXT("]");
        } else if (token.kind == CSS_CURLY_BRACKET_BLOCK) {
            close = TEXT("}");
        } else {
            substitute_sink_push(sink, css_slice_from(p, start));
            continue;
        }
        substitute_sink_push(sink, css_slice_from(p, start));
        struct css_parser inner = css_enter(p);
        bool ok = substitute_walk(&inner, env, sink, error);
        if (!css_leave(p, &inner, ok, error))
            return false;
        substitute_sink_push(sink, close);
    }
}

static bool substitute_white(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        unsigned char c = text.at[i];
        if (c != '\t' && c != '\n' && c != 0x0c && c != '\r' && c != ' ')
            return false;
    }
    return true;
}

// substitute.rs:103-130
bool substitute_apart(struct slice a, struct slice b, struct builder *scratch) {
    if (substitute_white(a) && substitute_white(b))
        return true;
    *scratch = (struct builder){};
    put(scratch, a);
    put(scratch, b);
    struct css_parser p = css_parser_new(built(scratch));
    struct css_token token;
    struct css_error ignored;
    return css_next_including_whitespace_and_comments(&p, &token, &ignored) && css_position(&p) == a.length;
}

// substitute.rs:133-141
struct f64_option substitute_value(struct dimension d, const struct env_env *env, struct f64_option basis) {
    struct dimension r = dimension_resolve(&d, env);
    switch (r.kind) {
    case DIMENSION_POINTS:
        return (struct f64_option){true, r.points};
    case DIMENSION_PERCENT:
        if (!basis.some)
            return (struct f64_option){};
        return (struct f64_option){true, basis.value * r.percent / 100.0};
    case DIMENSION_CALC:
        if (!basis.some)
            return (struct f64_option){};
        return (struct f64_option){true, basis.value * r.calc.percent / 100.0 + r.calc.pixels};
    case DIMENSION_COMPARE:
        return calc_comparison_wide(&r.compare, env, basis);
    default:
        return (struct f64_option){};
    }
}
