// forma/src/component.rs
#include "forma.h"

// component.rs:36-38
struct forma_diagnostic component_refused(const struct lex_line *l, struct slice message) {
    return forma_diagnostic_new(TEXT("forma-component"), message, l->line, l->col);
}

struct component_block_context {
    struct forma_component_param_list *out;
    struct slice name;
    struct slice shape;
};

static bool component_block_param(void *context, const struct lex_line *l,
                                  struct forma_diagnostic_list *errors) {
    struct component_block_context *c = context;
    struct forma_component_param_option parsed = syntax_ranged(l, errors, c->shape, TEXT("param"));
    if (!parsed.some)
        return false;
    struct forma_component_param p = parsed.value;
    EACH (o, *c->out)
        if (slice_equal(o->name.value, p.name.value)) {
            PUSH(errors, component_refused(
                             l, format("a second param `{}` in `component {}`", p.name.value, c->name)));
            return false;
        }
    PUSH(c->out, p);
    return true;
}

// component.rs:42-125
struct component_component_option component_block(const struct lex_line *head, struct lex_line_list body,
                                                  struct component_component_list known,
                                                  struct forma_diagnostic_list *errors) {
    struct slice name = slice_trim(slice_from(head->text, sizeof "component" - 1));
    if (!slice_starts(head->text, TEXT("component ")) || !lex_is_ident(name)) {
        PUSH(errors, syntax(head, TEXT("a component is `component Name`, its `params` under it")));
        return (struct component_component_option){};
    }
    EACH (c, known)
        if (slice_equal(c->name.value, name)) {
            PUSH(errors,
                 component_refused(
                     head, format("a second `component {}`: a design declares a component once", name)));
            return (struct component_component_option){};
        }
    const struct lex_line *params = FIRST(body);
    if (!params || !slice_is(params->text, "params")) {
        const struct lex_line *at = params ? params : head;
        PUSH(errors, component_refused(at, format("`component {}` holds one `params` block", name)));
        return (struct component_component_option){};
    }
    // The params' lines, deeper than `params`; anything at its indent after
    // it is a second block, which a component has not.
    struct lex_line_list under = SUBLIST(body, 1, body.count);
    uint32_t end = under.count;
    for (uint32_t i = 0; i < under.count; i++)
        if (under.at[i].indent <= params->indent) {
            end = i;
            break;
        }
    if (end < under.count) {
        const struct lex_line *l = &under.at[end];
        PUSH(errors,
             component_refused(l, format("`{}`: `component {}` holds one `params` block", l->text, name)));
    }
    // A param has one value in its component: the app's, with `when` lines,
    // is its own design's (D15).
    struct lex_line_list lines = SUBLIST(under, 0, end);
    size_t first = lines.count ? lines.at[0].indent : 0;
    struct lex_line_list whens = {};
    struct lex_line_list kept = {};
    EACH (l, lines)
        if (l->indent > first && slice_starts(l->text, TEXT("when ")))
            PUSH(&whens, *l);
        else
            PUSH(&kept, *l);
    EACH (l, whens)
        PUSH(errors,
             component_refused(
                 l, TEXT("a param's default has no `when`: the app's design sets it per mode, by name")));
    struct forma_component_param_list out = {};
    struct component_block_context context = {
        &out, name, TEXT("a param is `name: kind = value [in low..high] [meta=…]`")};
    syntax_entries(kept, errors, component_block_param, &context);
    if (!out.count && end == 0)
        PUSH(errors, component_refused(params, format("`component {}` declares no params", name)));
    return (struct component_component_option){true, {.name = {name, head->line, head->col}, .params = out}};
}
