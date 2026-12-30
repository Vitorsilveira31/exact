// contract/lower/src/warnings.rs
#include "lower.h"

struct one_scheme_frame {
    const struct ast_node *node;
    struct slice_list locals;
    bool on_accent;
};
LIST(one_scheme_frame_list, struct one_scheme_frame);

// A site's place and name: one line for a site, however many times it is inlined.
struct warnings_site_key {
    uint32_t source_id, line, col, end_col;
    struct slice name;
};

static int warnings_site_key_order(const void *a, const void *b) {
    const struct warnings_site_key *x = a, *y = b;
    if (x->source_id != y->source_id)
        return x->source_id < y->source_id ? -1 : 1;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    if (x->end_col != y->end_col)
        return x->end_col < y->end_col ? -1 : 1;
    return slice_order(&x->name, &y->name);
}

SET(warnings_site_key_set, struct warnings_site_key, warnings_site_key_order);

// warnings.rs:756-764
static struct slice_list warnings_token_colours(const struct warnings_tokens *tokens, struct slice name) {
    // A token's colour when it is one in light and dark, by any spelling.
    struct slice bare = name;
    slice_strip_prefix(name, TEXT("-exact-"), &bare);
    struct slice_list colours = {};
    EACH (t, tokens->one)
        if (slice_equal(t->first, name) || slice_equal(t->first, bare)) {
            PUSH(&colours, t->second);
            return colours;
        }
    return colours;
}

// warnings.rs:768-786
static bool warnings_entry_paints(struct slice name, enum warnings_paints *paints) {
    if (slice_in(name, "CanvasText", "label", "secondary-label", "FieldText"))
        *paints = WARNINGS_PAINTS_TEXT;
    else if (slice_in(name, "Canvas", "background", "grouped-background", "secondary-background",
                      "secondary-grouped-background", "Field"))
        *paints = WARNINGS_PAINTS_SURFACE;
    else if (slice_in(name, "separator", "opaque-separator"))
        *paints = WARNINGS_PAINTS_LINE;
    else
        return false;
    return true;
}

// warnings.rs:934-949
static struct slice warnings_quoted(struct slice_list colours, uint32_t n) {
    struct slice_list quoted = {};
    for (uint32_t i = 0; i < colours.count && i < n; i++)
        PUSH(&quoted, format("`{}`", colours.at[i]));
    return slice_join(quoted, TEXT(", "));
}

// warnings.rs:917-928
static struct slice warnings_shown(const struct warnings_site *s) {
    struct slice more = s->colours.count > 3 ? TEXT(", …") : TEXT("");
    struct slice stay = s->colours.count == 1 ? TEXT("stays") : TEXT("stay");
    return format("{}{} on `{}` {}", warnings_quoted(s->colours, 3), more, s->name, stay);
}

// warnings.rs:934-949
static struct slice warnings_token_line(const struct warnings_tokens *tokens, const struct warnings_site *s) {
    // Marked only where it is one colour in every app mode.
    bool every = false;
    EACH (t, tokens->one)
        if (t->third && slice_equal(t->first, s->name)) {
            every = true;
            break;
        }
    if (!every)
        return format("`{}` is the same colour in light and dark in some app modes ({}): give it a "
                      "`light-dark(light, dark)` pair in those (`scheme=fixed` is for a token one colour in "
                      "every mode)",
                      s->name, warnings_quoted(s->colours, s->colours.count));
    struct slice mark = tokens->design ? TEXT("mark it `scheme=fixed` in the design if one colour is "
                                              "deliberate (an ink on a fixed fill, a ground "
                                              "under media)")
                                       : TEXT("an inline `theme` cannot mark one deliberate: move it to "
                                              "`app.forma` and mark it `scheme=fixed`");
    return format(
        "`{}` is the same colour in light and dark ({}): give it a `light-dark(light, dark)` pair, or {}",
        s->name, warnings_quoted(s->colours, 3), mark);
}

static bool warnings_site_first(struct warnings_site_key_set *seen, const struct warnings_site *s) {
    return warnings_site_key_set_add(seen, (struct warnings_site_key){
                                               .source_id = s->span.source_id,
                                               .line = s->span.line,
                                               .col = s->span.col,
                                               .end_col = s->span.end_col,
                                               .name = s->name,
                                           });
}

static struct ast_attr_ref_list warnings_attr_refs(struct ast_attr_list attrs) {
    struct ast_attr_ref_list refs = {};
    EACH (a, attrs)
        PUSH(&refs, a);
    return refs;
}

// Pushes `nodes` so that the first of them is the next to pop.
static void one_scheme_push(struct one_scheme_frame_list *stack, struct ast_node_list nodes,
                            struct slice_list locals, bool on_accent) {
    for (uint32_t i = nodes.count; i-- > 0;)
        PUSH(stack, ((struct one_scheme_frame){&nodes.at[i], locals, on_accent}));
}

// warnings.rs:727-1008
void warnings_one_scheme(const struct ast_component *root, struct style_decl_list styles,
                         struct fn_decl_list fns, const struct theme_decl *theme,
                         const struct warnings_tokens *tokens, struct lower_error_list *out) {
    // A game (LLP 1046) reads its world through `exactSurface`: its HUD and
    // title screen are its art, over a world no scheme repaints.
    EACH (r, root->resources)
        if (slice_is(r->source, "exactSurface"))
            return;
    struct ast_attr_list entries = theme ? theme->entries : (struct ast_attr_list){};
    struct slice_slice_pair_list spelled = {};
    EACH (e, entries) {
        if (e->value.kind != EXPR_STR)
            continue;
        PUSH(&spelled, {e->name, e->value.str.text});
        PUSH(&spelled, {format("-exact-{}", e->name), e->value.str.text});
    }
    struct leaves leaves = {.fns = fns, .derives = root->derives, .theme = spelled};

    // An entry that replaces a role the page paints with no row naming it
    // (its text, its ground) is a site of its own.
    struct warnings_site_list sites = {};
    EACH (e, entries) {
        struct u8_option role = roles_role(e->name);
        if (!role.some)
            role = roles_role(format("-exact-{}", e->name));
        const struct color_role *colour_role = role.some ? roles_role_of(role.value) : nullptr;
        enum warnings_paints paints = WARNINGS_PAINTS_TEXT;
        if (!colour_role || !warnings_entry_paints(colour_role->name, &paints))
            continue;
        struct slice_list colours = warnings_token_colours(tokens, e->name);
        if (colours.count)
            PUSH(&sites,
                 ((struct warnings_site){
                     .span = e->span, .name = e->name, .paints = paints, .colours = colours, .token = true}));
    }

    EACH (s, styles) {
        uint32_t first = sites.count;
        warnings_colour_sites(s->attrs, &leaves, (struct slice_list){}, &sites);
        const struct ast_attr *fill = width_last(warnings_attr_refs(s->attrs), TEXT("background-color"));
        if (fill && contrast_dark_accent_fill(&fill->value))
            warnings_on_accent_fill(&sites, first);
    }

    // Each node with whether the nearest fill over it (its own included)
    // can be the accent.
    struct one_scheme_frame_list stack = {};
    one_scheme_push(&stack, root->view, (struct slice_list){}, false);
    struct one_scheme_frame *top;
    while ((top = POP(&stack))) {
        const struct ast_node *node = top->node;
        struct slice_list locals = top->locals;
        bool accent = top->on_accent;
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            if (slice_is(node->element.tag, "svg"))
                continue;
            // The fill its class gives it counts, as its own does.
            struct ast_attr_list attrs = node->element.attrs;
            struct ast_attr_ref_list_option found = width_rows(attrs, styles);
            struct ast_attr_ref_list rows = found.some ? found.value : warnings_attr_refs(attrs);
            const struct ast_attr *fill = width_last(rows, TEXT("background-color"));
            bool paired = false;
            if (fill) {
                accent = contrast_dark_accent_fill(&fill->value);
                const struct ast_attr *label = width_last(rows, TEXT("color"));
                paired = label && contrast_paired_label(&label->value, &fill->value);
            }
            uint32_t first = sites.count;
            warnings_colour_sites(attrs, &leaves, locals, &sites);
            if (accent || paired)
                warnings_on_accent_fill(&sites, first);
            one_scheme_push(&stack, node->element.children, locals, accent);
            break;
        }
        case AST_NODE_WHEN:
            one_scheme_push(&stack, node->when.otherwise, locals, accent);
            one_scheme_push(&stack, node->when.then, locals, accent);
            break;
        case AST_NODE_EACH: {
            struct slice_list inner = slice_list_clone(locals);
            PUSH(&inner, node->each.var);
            if (node->each.index.some)
                PUSH(&inner, node->each.index.value);
            one_scheme_push(&stack, node->each.body, inner, accent);
            break;
        }
        case AST_NODE_MATCH: {
            // The `none` arm cannot see the `some` arm's name; a name
            // bound in either is the benefit of the doubt in both.
            struct slice_list inner = slice_list_clone(locals);
            PUSH(&inner, node->match.some.first);
            one_scheme_push(&stack, node->match.none, inner, accent);
            one_scheme_push(&stack, node->match.some.second, inner, accent);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct slice_list inner = slice_list_clone(locals);
            EACH (arm, node->match_arms.arms) {
                struct slice_list names = match_pattern_bindings(&arm->pattern);
                EACH (b, names)
                    if (!slice_is(*b, "_"))
                        PUSH(&inner, *b);
            }
            for (uint32_t i = node->match_arms.arms.count; i-- > 0;)
                one_scheme_push(&stack, node->match_arms.arms.at[i].body, inner, accent);
            break;
        }
        case AST_NODE_LET: {
            struct slice_list inner = slice_list_clone(locals);
            PUSH(&inner, node->let.name);
            one_scheme_push(&stack, node->let.body, inner, accent);
            break;
        }
        case AST_NODE_WITH_STYLE:
            one_scheme_push(&stack, node->with_style.body, locals, accent);
            break;
        case AST_NODE_SECTION:
            one_scheme_push(&stack, node->section.body, locals, accent);
            break;
        case AST_NODE_USE:
            one_scheme_push(&stack, node->use.children, locals, accent);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }

    // A token a row names that is one colour in every scheme: one line, at
    // its declaration, however many rows name it (LLP 1121 D3).
    struct slice_list named = leaves.named;
    EACH (e, entries) {
        struct slice exact = format("-exact-{}", e->name);
        if (!slice_list_has(named, e->name) && !slice_list_has(named, exact))
            continue;
        struct slice_list colours = warnings_token_colours(tokens, e->name);
        if (colours.count)
            PUSH(&sites, ((struct warnings_site){.span = e->span,
                                                 .name = e->name,
                                                 .paints = WARNINGS_PAINTS_TEXT,
                                                 .colours = colours,
                                                 .token = true}));
    }

    // A component used twice is inlined twice: one line for its source.
    struct warnings_site_key_set seen = {};
    RETAIN(s, &sites, warnings_site_first(&seen, s));

    struct slice why = TEXT(
        "Leave the accent unsaid (the platform's; a brand is an `app.forma`), or write it as a role or one "
        "`light-dark(light, dark)` pair on `accent-color`. For one colour on purpose, name an `app.forma` "
        "token such "
        "as `paper = #ffffff  scheme=fixed`. A forced `color-scheme` is no repair: the app then has no dark "
        "mode "
        "(docs/site/pages/styles.md)");
    struct slice id = TEXT("lower-colour-one-scheme");

    if (sites.count == 1) {
        const struct warnings_site *s = &sites.at[0];
        if (s->token) {
            PUSH(out, ((struct lower_error){
                          .id = id, .message = warnings_token_line(tokens, s), .span = s->span}));
            return;
        }
        PUSH(out, ((struct lower_error){
                      .id = id,
                      .message = format(
                          "{} the same in dark mode while the platform's text and controls change: {}. {}",
                          warnings_shown(s), warnings_paints_repair(s->paints), why),
                      .span = s->span,
                  }));
        return;
    }
    EACH (s, sites) {
        struct slice message = s->token ? warnings_token_line(tokens, s)
                                        : format("{} the same in dark mode: {}", warnings_shown(s),
                                                 warnings_paints_repair(s->paints));
        PUSH(out, ((struct lower_error){.id = id, .message = message, .span = s->span}));
    }
    // Every line a token's: their closer is a token's repair.
    bool all_tokens = true;
    EACH (s, sites)
        all_tokens = all_tokens && s->token;
    if (sites.count && all_tokens) {
        PUSH(out,
             ((struct lower_error){
                 .id = id,
                 .message = format(
                     "these {} tokens are the same colour in light and dark: each line above says how to "
                     "repair it",
                     sites.count),
                 .span = sites.at[0].span,
             }));
        return;
    }
    if (sites.count) {
        bool any_token = false;
        EACH (s, sites)
            any_token = any_token || s->token;
        PUSH(out,
             ((struct lower_error){
                 .id = id,
                 .message = format(
                     "these {} {}colours stay the same in dark mode while the platform's text and controls "
                     "change, so a light card keeps its colour under the platform's white text: name a role "
                     "for each{} or leave it unsaid. {}",
                     sites.count, any_token ? TEXT("") : TEXT("literal "),
                     any_token ? TEXT(" literal (each token's line says its own repair)") : TEXT(""), why),
                 .span = sites.at[0].span,
             }));
    }
}
