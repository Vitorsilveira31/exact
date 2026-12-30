// contract/lower/src/motion.rs
#include "lower.h"

// motion.rs:18-20
bool motion_is_row(struct slice name) {
    return motion_row(name);
}

// motion.rs:24-44
bool motion_row(struct slice name) {
    return slice_in(name, "transition", "animation", "-exact-exit-animation", "-exact-layout-transition",
                    "transition-duration", "transitionDuration", "transition-delay", "transitionDelay",
                    "transition-timing-function", "transitionTimingFunction", "animation-duration",
                    "animationDuration", "animation-delay", "animationDelay", "animation-timing-function",
                    "animationTimingFunction");
}

// motion.rs:105-110, the tokens of a checked design that a motion row can name
static struct slice_slice_pair_list motion_fold_tokens(struct forma_check_checked_list tokens) {
    struct slice_slice_pair_list out = {};
    EACH (t, tokens) {
        if ((t->kind == MEASURE_KIND_DURATION || t->kind == MEASURE_KIND_EASING) && t->values.count)
            PUSH(&out, {t->name, forma_measure_value_css(&t->values.at[0])});
    }
    return out;
}

// motion.rs:77-152
struct slice_slice_pair_list_var_tokens_tokens_pair motion_tokens_and_var_tokens(
    struct slice_option design, struct design_source_list packages, struct param_token_list params,
    struct slice_list components, const struct theme_decl *theme) {
    struct design_option parsed = {};
    bool design_parsed = true;
    if (design.some) {
        struct forma_diagnostic_list diagnostics = {};
        parsed.some = syntax_parse(design.value, &parsed.value, &diagnostics);
        design_parsed = parsed.some;
    }
    bool unparsed = design.some && !design_parsed;
    struct design_option merged = {};
    if (!unparsed)
        merged = packages_merge(design_option_clone(parsed), packages).first;

    struct slice_slice_pair_list motion_tokens = {};
    struct folding folded = {};
    bool folded_some = false;
    if (unparsed) {
        // No motion tokens: the design is broken.
    } else if (merged.some) {
        struct design checked_design = merged.value;
        params_add_to(&checked_design, params, components);
        theme_stand_in_profiles(&checked_design);
        struct forma_diagnostic_list diagnostics = {};
        if (forma_check_design(checked_design, theme_vocab_ref(), &folded, &diagnostics)) {
            motion_tokens = motion_fold_tokens(folded.tokens);
            folded_some = true;
        }
    } else if (params.count) {
        struct design checked_design = {};
        params_add_to(&checked_design, params, components);
        theme_stand_in_profiles(&checked_design);
        struct folding checked = {};
        struct forma_diagnostic_list diagnostics = {};
        if (forma_check_design(checked_design, theme_vocab_ref(), &checked, &diagnostics))
            motion_tokens = motion_fold_tokens(checked.tokens);
    }
    // Reuse the motion fold directly for `var_tokens::Tokens` when the effective design
    // is identical (app design or packages without an overriding inline theme and no params
    // that could perturb token checking).
    bool reuse = folded_some && params.count == 0 && (design.some || !theme);
    struct var_tokens_tokens var_tokens =
        var_tokens_tokens_from_parsed(design.some, parsed.some ? &parsed.value : nullptr, design_parsed,
                                      packages, theme, reuse ? &folded : nullptr);
    return (struct slice_slice_pair_list_var_tokens_tokens_pair){motion_tokens, var_tokens};
}

// motion.rs:159-213
static bool motion_word(uint32_t c) {
    return is_ascii_alphanumeric(c) || c == '-' || c == '_' || c == '.';
}

// motion.rs:159-213
struct slice_slice_list_pair_option motion_text(struct slice text, struct slice_slice_pair_list tokens,
                                                struct bool_bool_pair glued, struct scalar_option *quote) {
    struct builder out = {};
    struct slice_list named = {};
    uint32_t at = 0;
    while (at < text.length) {
        struct slice rest = slice_from(text, at);
        // A quoted name (`animation="'fade.in' 1s"`) is a name.
        if (quote->some) {
            uint32_t end = rest.length;
            for (uint32_t i = 0; i < rest.length; i++) {
                if (rest.at[i] == (char)quote->value) {
                    end = i + 1;
                    quote->some = false;
                    break;
                }
            }
            put(&out, slice_to(rest, end));
            at += end;
            continue;
        }
        uint32_t width = 0;
        uint32_t c = next_code_point(rest, &width);
        if (c == '"' || c == '\'') {
            *quote = (struct scalar_option){true, c};
            put_code_point(&out, c);
            at += 1;
            continue;
        }
        if (!motion_word(c)) {
            put_code_point(&out, c);
            at += width;
            continue;
        }
        uint32_t end = rest.length;
        for (uint32_t i = 0; i < rest.length;) {
            uint32_t start = i;
            if (!motion_word(next_code_point(rest, &i))) {
                end = start;
                break;
            }
        }
        struct slice word = slice_to(rest, end);
        bool whole = !(at == 0 && glued.first) && !(at + end == text.length && glued.second);
        const struct slice_slice_pair *hit = nullptr;
        if (whole && slice_contains(word, TEXT("."))) {
            EACH (token, tokens) {
                if (slice_equal(token->first, word)) {
                    hit = token;
                    break;
                }
            }
        }
        if (hit) {
            put(&out, hit->second);
            if (!slice_list_has(named, hit->first))
                PUSH(&named, hit->first);
        } else {
            put(&out, word);
        }
        at += end;
    }
    if (!named.count)
        return (struct slice_slice_list_pair_option){};
    return (struct slice_slice_list_pair_option){true, {built(&out), named}};
}

// motion.rs:221-278
void motion_rewrite(struct expr *e, struct slice_slice_pair_list tokens,
                    struct syntax_span_slice_list_pair_list *sites) {
    switch (e->kind) {
    case EXPR_STR: {
        struct scalar_option no_quote = {};
        struct slice_slice_list_pair_option named =
            motion_text(e->str.text, tokens, (struct bool_bool_pair){false, false}, &no_quote);
        if (named.some) {
            e->str.text = named.value.first;
            PUSH(sites, {e->str.span, named.value.second});
        }
        return;
    }
    case EXPR_TEMPLATE: {
        struct slice_list all = {};
        struct scalar_option quote = {};
        struct template_part_list parts = e->template.parts;
        uint32_t n = parts.count;
        for (uint32_t i = 0; i < n; i++) {
            // A hole's own value: a prop an expansion made a literal.
            bool glued_before = i > 0 && parts.at[i - 1].kind == TEMPLATE_PART_EXPR;
            bool glued_after = i + 1 < n && parts.at[i + 1].kind == TEMPLATE_PART_EXPR;
            struct template_part *part = &parts.at[i];
            if (part->kind == TEMPLATE_PART_EXPR) {
                if (!quote.some)
                    motion_rewrite(&part->expr, tokens, sites);
            } else {
                struct slice_slice_list_pair_option named = motion_text(
                    part->text, tokens, (struct bool_bool_pair){glued_before, glued_after}, &quote);
                if (named.some) {
                    part->text = named.value.first;
                    EACH (t, named.value.second) {
                        if (!slice_list_has(all, *t))
                            PUSH(&all, *t);
                    }
                }
            }
        }
        if (all.count)
            PUSH(sites, {e->template.span, all});
        return;
    }
    case EXPR_TERNARY:
        motion_rewrite(e->ternary.yes, tokens, sites);
        motion_rewrite(e->ternary.no, tokens, sites);
        return;
    case EXPR_MATCH:
        motion_rewrite(e->match.some, tokens, sites);
        motion_rewrite(e->match.none, tokens, sites);
        return;
    case EXPR_LET:
        motion_rewrite(e->let.value, tokens, sites);
        motion_rewrite(e->let.body, tokens, sites);
        return;
    case EXPR_BINARY:
        // A concatenation's strings (`"opacity " + "duration.fast"`).
        if (e->binary.op == BIN_OP_ADD) {
            motion_rewrite(e->binary.left, tokens, sites);
            motion_rewrite(e->binary.right, tokens, sites);
        }
        return;
    default:
        return;
    }
}

// motion.rs:282-298
struct expr_option motion_helper_literal(const struct expr *e, struct slice_slice_pair_list tokens) {
    if (!tokens.count)
        return (struct expr_option){};
    if (e->kind == EXPR_STR) {
        if (!slice_contains(e->str.text, TEXT(".")))
            return (struct expr_option){};
        struct scalar_option no_quote = {};
        struct slice_slice_list_pair_option named =
            motion_text(e->str.text, tokens, (struct bool_bool_pair){false, false}, &no_quote);
        if (!named.some)
            return (struct expr_option){};
        return (struct expr_option){true, (struct expr){EXPR_STR, .str = {named.value.first, e->str.span}}};
    }
    if (e->kind == EXPR_TEMPLATE) {
        struct expr value = expr_clone(e);
        struct syntax_span_slice_list_pair_list sites = {};
        motion_rewrite(&value, tokens, &sites);
        if (sites.count)
            return (struct expr_option){true, value};
    }
    return (struct expr_option){};
}

// motion.rs:302-310
struct ast_attr_syntax_span_slice_list_pair_list_pair_option motion_attr(
    const struct ast_attr *a, struct slice_slice_pair_list tokens) {
    if (!motion_row(a->name) || !tokens.count)
        return (struct ast_attr_syntax_span_slice_list_pair_list_pair_option){};
    struct ast_attr out = ast_attr_clone(a);
    struct syntax_span_slice_list_pair_list sites = {};
    motion_rewrite(&out.value, tokens, &sites);
    if (!sites.count)
        return (struct ast_attr_syntax_span_slice_list_pair_list_pair_option){};
    return (struct ast_attr_syntax_span_slice_list_pair_list_pair_option){true, {out, sites}};
}

// motion.rs:315-320
struct slice_option motion_folded(struct slice name, struct slice value,
                                  struct slice_slice_pair_list tokens) {
    if (!motion_row(name))
        return (struct slice_option){};
    struct scalar_option no_quote = {};
    struct slice_slice_list_pair_option out =
        motion_text(value, tokens, (struct bool_bool_pair){false, false}, &no_quote);
    if (!out.some)
        return (struct slice_option){};
    return (struct slice_option){true, out.value.first};
}

// motion.rs:325-336
struct ast_attr_list_option motion_attrs(struct ast_attr_list list, struct slice_slice_pair_list tokens) {
    bool any_row = false;
    EACH (a, list) {
        if (motion_row(a->name))
            any_row = true;
    }
    if (!tokens.count || !any_row)
        return (struct ast_attr_list_option){};
    struct ast_attr_list out = {};
    bool changed = false;
    for (uint32_t i = 0; i < list.count; i++) {
        struct ast_attr_syntax_span_slice_list_pair_list_pair_option found = motion_attr(&list.at[i], tokens);
        if (!found.some)
            continue;
        if (!changed) {
            out = ast_attr_list_clone(list);
            changed = true;
        }
        out.at[i] = found.value.first;
    }
    if (!changed)
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, out};
}

// motion.rs:342-423, the closure `rows`: writes the tokens into a list of motion rows
static void motion_rows(struct ast_attr_list list, struct slice_slice_pair_list tokens,
                        struct motion_site_list *sites) {
    for (uint32_t i = 0; i < list.count; i++) {
        struct ast_attr_syntax_span_slice_list_pair_list_pair_option found = motion_attr(&list.at[i], tokens);
        if (!found.some)
            continue;
        list.at[i] = found.value.first;
        EACH (site, found.value.second) {
            struct motion_site made = {site->first, list.at[i].name, (struct slice_option){}, site->second};
            PUSH(sites, made);
        }
    }
}

// motion.rs:342-423, the function `nodes`
static void motion_nodes(struct ast_node_list list, struct slice_slice_pair_list tokens,
                         const struct var_tokens_tokens *vars, struct motion_site_list *sites) {
    EACH (node, list) {
        if (node->kind == AST_NODE_ELEMENT) {
            motion_rows(node->element.attrs, tokens, sites);
            motion_nodes(node->element.children, tokens, vars, sites);
        } else if (node->kind == AST_NODE_USE) {
            // Read, not written: the argument may be no motion row's.
            EACH (a, node->use.args) {
                struct expr value = expr_clone(&a->value);
                if (vars)
                    var_tokens_write_names(&value, vars);
                struct syntax_span_slice_list_pair_list found = {};
                motion_rewrite(&value, tokens, &found);
                EACH (site, found) {
                    struct motion_site made = {site->first, a->name,
                                               (struct slice_option){true, node->use.name}, site->second};
                    PUSH(sites, made);
                }
            }
            motion_nodes(node->use.children, tokens, vars, sites);
        } else {
            EACH (kids, ast_node_child_lists_mut(node))
                motion_nodes(**kids, tokens, vars, sites);
        }
    }
}

// motion.rs:338-423
struct motion_site_list motion_substitute(struct ast_file *file, struct slice_slice_pair_list tokens,
                                          const struct var_tokens_tokens *vars) {
    struct motion_site_list sites = {};
    if (!tokens.count)
        return sites;
    EACH (s, file->styles)
        motion_rows(s->attrs, tokens, &sites);
    // A keyframe's own timing (`animation-timing-function` in a step).
    EACH (k, file->keyframes) {
        EACH (frame, k->frames)
            motion_rows(frame->attrs, tokens, &sites);
    }
    EACH (c, file->components)
        motion_nodes(c->view, tokens, vars, &sites);
    return sites;
}

// motion.rs:430-444
static const char MOTION_ROW[] = "border-radius=22 -exact-layout-transition=\"300ms ease\"";
static const char MOTION_INSET[] = "an inset needs `position=\"absolute\"` or `\"relative\"`";

// motion.rs:430-444
struct slice_option motion_layout_property_refusal(struct slice property, struct slice supported) {
    struct slice example = {};
    if (slice_in(property, "right", "left")) {
        const char *other = slice_is(property, "right") ? "left" : "right";
        example = format(
            "{}; with the opposite inset fixed and `width` automatic, `box position=\"absolute\" {}=16 "
            "{}=(small ? 286 : 16) height=44 {}` narrows a capsule from the {}",
            MOTION_INSET, other, property, MOTION_ROW, property);
    } else if (slice_in(property, "top", "bottom")) {
        example = format("{}, and moves the box: `box position=\"absolute\" left=16 {}=(small ? 120 : 16) "
                         "width=88 height=44 {}` slides a pill, carrying its children",
                         MOTION_INSET, property, MOTION_ROW);
    } else if (slice_in(property, "width", "min-width", "max-width", "min-height", "max-height", "margin",
                        "padding", "flex-basis", "gap")) {
        example =
            format("on each box whose size or place the change moves: `box width=(small ? 88 : 358) "
                   "height=44 {}` contracts a capsule to a pill, its background, border and radius taking "
                   "the shown size while its children take the final layout at once",
                   MOTION_ROW);
    } else {
        return (struct slice_option){};
    }
    return (struct slice_option){true,
                                 format("`{}` is a CSS layout property, which `transition` cannot "
                                        "interpolate (that would need layout per frame, which exact3 does "
                                        "not run). Write `-exact-layout-transition` instead, which animates "
                                        "a box's laid-out size and place when a state change moves them: {}. "
                                        "`transition` animates {}",
                                        property, example, supported)};
}
