// contract/syntax/src/inline/use_node/refusals.rs
#include "../../syntax.h"

// The names of the injects that `absent` holds, each followed by `suffix`, joined with `, `.
static struct slice refusals_inject_names(const struct ast_component *c, struct size_set absent,
                                          struct slice suffix) {
    struct slice_list names = {};
    EACH (i, absent)
        PUSH(&names, format("`{}{}`", c->injects.at[*i].name, suffix));
    return slice_join(names, TEXT(", "));
}

// refusals.rs:5-60
void refusals_refuse_missing_injects(const struct ast_component *c, struct syntax_span span, struct ctx *ctx,
                                     struct size_list missing) {
    struct syntax_span_slice_pair key = {span, c->name};
    bool fresh;
    struct size_size_set_pair *entry =
        syntax_span_slice_pair_size_size_set_pair_map_entry(&ctx->missing_injects, key, &fresh);
    if (fresh) {
        entry->first = ctx->errors.count;
        PUSH(&ctx->errors, {TEXT("syntax-missing-provide"), {}, span});
    }
    size_t at = entry->first;
    struct size_set *absent = &entry->second;
    uint32_t previous = absent->count;
    EACH (i, missing)
        size_set_add(absent, *i);
    if (previous == absent->count)
        return;
    struct slice names = refusals_inject_names(c, *absent, TEXT(""));
    struct slice bindings = refusals_inject_names(c, *absent, TEXT(" = …"));
    if (previous > 0) {
        ctx->errors.at[at].message =
            format("`{}` injects {}. Each is missing on at least one path to this use. "
                   "Supply {} in a `provide` section on every path.",
                   c->name, names, bindings);
        return;
    }
    struct slice them = absent->count == 1 ? TEXT("it") : TEXT("them");
    if (c == ctx->file->components.at) {
        ctx->errors.at[at].message =
            format("`{}` injects {}, and no component is above the app's root: "
                   "write a default after the type, or use `{}` in a component that provides {}",
                   c->name, names, c->name, them);
        return;
    }
    ctx->errors.at[at].message =
        format("`{}` injects {}, and no component above this use provides {}: "
               "in this component or one that uses it, write a `provide` section with "
               "{} indented under it",
               c->name, names, them, bindings);
}

// refusals.rs:62-81
void refusals_refuse_recursion(struct ctx *ctx, struct slice name, size_t at, struct syntax_span span) {
    struct slice_list through = SUBLIST(ctx->path, at + 1, ctx->path.count);
    struct slice via = {};
    if (through.count) {
        struct slice_list quoted = {};
        EACH (n, through)
            PUSH(&quoted, format("`{}`", *n));
        via = format(" (through {})", slice_join(quoted, TEXT(", ")));
    }
    ctx_refuse(ctx, TEXT("syntax-inline-depth"),
               format("component `{}` uses itself{}: a component cannot recurse; draw a tree's levels as "
                      "rows of a `for` "
                      "over its flattened list",
                      name, via),
               span);
}

// refusals.rs:85-98
void refusals_refuse_missing_props(const struct ast_component *c, struct ast_attr_list args,
                                   struct syntax_span span, struct ctx *ctx) {
    struct ast_attr_list effective = ast_attr_list_clone(args);
    use_node_fill_prop_defaults(ctx->file, c, &effective);
    ctx_refuse(ctx, TEXT("syntax-missing-prop"), ast_component_missing_props_message(c, effective), span);
}
