// contract/lower/src/symbols.rs
#include "lower.h"

// symbols.rs:20-25
struct slice_option symbols_role_by_apple_name(struct slice sf) {
    EACH (role, SYMBOL_ROLES) {
        struct slice_slice_bool_triple_option apple = generated_symbol(*role);
        if (apple.some && slice_equal(apple.value.first, sf))
            return (struct slice_option){true, *role};
    }
    return (struct slice_option){};
}

// symbols.rs:29-36
struct slice_slice_pair_option symbols_role_of(struct slice source) {
    struct slice name = {};
    if (!slice_strip_prefix(source, TEXT("symbol:"), &name))
        return (struct slice_slice_pair_option){};
    struct slice sf = {};
    if (slice_strip_prefix(name, TEXT("sf/"), &sf)) {
        struct slice_option sf_role = symbols_role_by_apple_name(sf);
        if (!sf_role.some)
            return (struct slice_slice_pair_option){};
        return (struct slice_slice_pair_option){true, {name, sf_role.value}};
    }
    struct slice_option role = generated_symbol_role(name);
    if (!role.some || slice_equal(role.value, name))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {name, role.value}};
}

// symbols.rs:42-49
struct slice_option symbols_literal(struct lower_cx *cx, struct slice source) {
    struct slice name = {};
    if (!slice_strip_prefix(source, TEXT("symbol:"), &name))
        return (struct slice_option){};
    struct icons_resolved_option icon = icons_named(cx, name);
    if (icon.some) {
        icons_used(cx, icon.value.name);
        return (struct slice_option){true, format("symbol:{}", icons_resolved_form(&icon.value))};
    }
    struct slice_slice_pair_option role = symbols_role_of(source);
    if (!role.some)
        return (struct slice_option){};
    return (struct slice_option){true, format("symbol:{}", role.value.second)};
}

// symbols.rs:54-85
static struct expr *roles_arm(struct expr_option change, const struct expr *old) {
    if (change.some)
        return BOX(change.value);
    return BOX(expr_clone(old));
}

struct expr_option symbols_roles(struct lower_cx *cx, const struct expr *e) {
    if (e->kind == EXPR_STR) {
        struct slice_option text = symbols_literal(cx, e->str.text);
        if (!text.some)
            return (struct expr_option){};
        return (struct expr_option){true, {EXPR_STR, .str = {text.value, e->str.span}}};
    }
    if (e->kind == EXPR_TERNARY) {
        struct expr_option yes = symbols_roles(cx, e->ternary.yes);
        struct expr_option no = symbols_roles(cx, e->ternary.no);
        if (!yes.some && !no.some)
            return (struct expr_option){};
        struct expr value = {EXPR_TERNARY, .ternary = {BOX(expr_clone(e->ternary.condition)),
                                                       roles_arm(yes, e->ternary.yes),
                                                       roles_arm(no, e->ternary.no), e->ternary.span}};
        return (struct expr_option){true, value};
    }
    if (e->kind == EXPR_TEMPLATE) {
        // A template of literals alone (a component's argument, inlined, as
        // `symbol:sf/${symbol}` with `symbol="paintpalette"`) is the literal
        // it folds to.
        const struct template_part_list parts = e->template.parts;
        struct slice_option text = symbols_constant(parts);
        if (text.some) {
            struct slice_option role = symbols_literal(cx, text.value);
            if (!role.some)
                return (struct expr_option){};
            return (struct expr_option){true, {EXPR_STR, .str = {role.value, e->template.span}}};
        }
        // A template that starts with other text (`https://…`) names no icon;
        // one that starts with a part of `symbol:` may.
        if (parts.count && parts.at[0].kind == TEMPLATE_PART_TEXT
            && !slice_starts(parts.at[0].text, TEXT("symbol:"))
            && !slice_starts(TEXT("symbol:"), parts.at[0].text))
            return (struct expr_option){};
    }
    icons_computed(cx);
    return (struct expr_option){};
}

// symbols.rs:88-98
struct slice_option symbols_constant(struct template_part_list parts) {
    struct builder out = {};
    EACH (part, parts) {
        if (part->kind == TEMPLATE_PART_TEXT) {
            put(&out, part->text);
        } else if (part->expr.kind == EXPR_STR) {
            put(&out, part->expr.str.text);
        } else if (part->expr.kind == EXPR_TEMPLATE) {
            struct slice_option inner = symbols_constant(part->expr.template.parts);
            if (!inner.some)
                return (struct slice_option){};
            put(&out, inner.value);
        } else {
            return (struct slice_option){};
        }
    }
    return (struct slice_option){true, built(&out)};
}

// symbols.rs:113-206
static struct lower_error symbols_alias_error(struct slice message, struct syntax_span span) {
    return (struct lower_error){TEXT("lower-symbol-alias"), message, span};
}

struct lower_error_list symbols_aliases(struct lower_cx *cx, const struct expr *e,
                                        struct lower_error_list *platform,
                                        struct syntax_span_slice_pair_set *seen) {
    struct lower_error_list out = {};
    // A template of literals is linted as the literal it folds to.
    if (e->kind == EXPR_TEMPLATE) {
        struct slice_option text = symbols_constant(e->template.parts);
        if (!text.some)
            return out;
        struct expr folded = {EXPR_STR, .str = {text.value, e->template.span}};
        return symbols_aliases(cx, &folded, platform, seen);
    }
    if (e->kind == EXPR_TERNARY) {
        out = symbols_aliases(cx, e->ternary.yes, platform, seen);
        struct lower_error_list no = symbols_aliases(cx, e->ternary.no, platform, seen);
        EXTEND(&out, no);
        return out;
    }
    if (e->kind != EXPR_STR)
        return out;
    struct slice s = e->str.text;
    struct syntax_span span = e->str.span;
    if (!slice_starts(s, TEXT("symbol:"))
        || !syntax_span_slice_pair_set_add(seen, (struct syntax_span_slice_pair){span, s}))
        return out;
    // LLP 1121 D10: an SF Symbol an icon token names, or one no host but Apple's draws.
    struct slice sf = {};
    bool is_sf = slice_strip_prefix(s, TEXT("symbol:sf/"), &sf);
    if (is_sf) {
        struct icons_resolved_option icon = icons_named(cx, format("sf/{}", sf));
        if (icon.some) {
            PUSH(&out, symbols_alias_error(format("symbol `sf/{}` is the icon `{}`: write `symbol:{}`", sf,
                                                  icon.value.name, icon.value.name),
                                           span));
            return out;
        }
    }
    struct slice_slice_pair_option role = symbols_role_of(s);
    if (role.some) {
        PUSH(&out, symbols_alias_error(format("symbol `{}` is the role `{}`: write `symbol:{}`",
                                              role.value.first, role.value.second, role.value.second),
                                       span));
        return out;
    }
    if (!is_sf)
        return out;
    struct icons_target_list targets = icons_non_apple_targets(cx);
    if (!sf.length || !targets.count)
        return out;
    struct slice token = slice_replace(sf, TEXT("."), TEXT("-"));
    // A role by the same name draws everywhere, by its own Apple name.
    struct slice_slice_pair_option same = {};
    struct slice_option same_role = generated_symbol_role(sf);
    if (same_role.some) {
        struct slice_slice_bool_triple_option same_apple = generated_symbol(same_role.value);
        if (same_apple.some)
            same = (struct slice_slice_pair_option){true, {same_role.value, same_apple.value.first}};
    }
    struct slice_list target_names = {};
    EACH (target, targets)
        PUSH(&target_names, target->name);
    struct slice names = slice_join(target_names, TEXT(" and "));
    if (platform->count) {
        struct slice message =
            same.some
                ? format("symbol `sf/{}` is blank on {} too: write `symbol:{}`, the role, which draws on "
                         "every host",
                         sf, names, same.value.first)
                : format("symbol `sf/{}` is blank on {} too: declare `icon.{}` as the first "
                         "`lower-symbol-platform` warning shows, and write `symbol:icon.{}`",
                         sf, names, token, token);
        PUSH(platform, ((struct lower_error){TEXT("lower-symbol-platform"), message, span}));
        return out;
    }
    struct slice role_text = TEXT("Declare");
    if (same.some)
        role_text = format("The role `{}` draws on every host (Apple's `{}`): write `symbol:{}`. Or declare",
                           same.value.first, same.value.second, same.value.first);
    struct slice_list stop = {};
    EACH (target, targets) {
        struct slice_option step = icons_without(target->name);
        if (step.some)
            PUSH(&stop, format("not shipping {}? {} removes it", target->name, step.value));
    }
    struct slice_list described = {};
    EACH (target, targets)
        PUSH(&described, icons_target_described(target));
    struct slice suffix = stop.count ? format("; {}", slice_join(stop, TEXT("; "))) : TEXT("");
    struct slice message =
        format("symbol `sf/{}` draws only on Apple, and the app ships {}, where it is blank. {} an icon "
               "token for them: "
               "in app.forma's `icons` (a new app.forma's first line is `forma <name>`), "
               "`icon.{} = icon(sf \"{}\", svg \"icons/{}.svg\")`, with `assets/icons/{}.svg` drawn as {} "
               "(a Material Symbols SVG is), and write `symbol:icon.{}`{}",
               sf, slice_join(described, TEXT(" and ")), role_text, token, sf, token, token, TEMPLATE, token,
               suffix);
    PUSH(platform, ((struct lower_error){TEXT("lower-symbol-platform"), message, span}));
    return out;
}

// symbols.rs:209-215
struct slice_list symbols_literals(const struct expr *e) {
    struct slice_list out = {};
    if (e->kind == EXPR_STR) {
        PUSH(&out, e->str.text);
    } else if (e->kind == EXPR_TERNARY) {
        struct slice_list yes = symbols_literals(e->ternary.yes);
        struct slice_list no = symbols_literals(e->ternary.no);
        EXTEND(&out, yes);
        EXTEND(&out, no);
    }
    return out;
}

// symbols.rs:220-247
bool symbols_check(struct lower_cx *cx, const struct expr *e, struct syntax_span span,
                   struct lower_error *error) {
    // A template of literals is checked as the literal it folds to, in
    // either arm of a choice too.
    if (e->kind == EXPR_TEMPLATE) {
        struct slice_option text = symbols_constant(e->template.parts);
        if (text.some) {
            struct expr folded = {EXPR_STR, .str = {text.value, e->template.span}};
            return symbols_check(cx, &folded, span, error);
        }
    }
    if (e->kind == EXPR_TERNARY) {
        if (!symbols_check(cx, e->ternary.yes, span, error))
            return false;
        return symbols_check(cx, e->ternary.no, span, error);
    }
    struct slice_list sources = symbols_literals(e);
    EACH (source, sources) {
        struct slice role = {};
        if (!slice_strip_prefix(*source, TEXT("symbol:"), &role))
            continue;
        struct slice_option advice = symbols_unknown(cx, role);
        if (advice.some)
            return error_err(TEXT("lower-attr-value"),
                             format("symbol `{}` is not a role; {}", role, advice.value), span, error);
    }
    return true;
}

// symbols.rs:250-269
struct slice_option symbols_unknown(struct lower_cx *cx, struct slice name) {
    // An icon the design declares and the build refused said why already.
    // An empty name is no symbol, as an empty `sf/` one is: a computed
    // source whose caller passes "" under its own `if` (stage 9 H).
    if (!name.length || slice_starts(name, TEXT("sf/")) || slice_starts(name, TEXT("icon|"))
        || generated_symbol_role(name).some || icons_named(cx, name).some || icons_is_refused(cx, name))
        return (struct slice_option){};
    struct slice_option near = spelling_suggestion(name, SYMBOL_ROLES);
    struct slice hint = TEXT("");
    if (near.some)
        hint = format("did you mean `symbol:{}`? ", near.value);
    return (struct slice_option){
        true, format("{}`contract vocab symbol` lists the roles; or name any SF Symbol as `symbol:sf/<name>` "
                     "(`symbol:sf/{}`), drawn on Apple and blank elsewhere, so a tab or button that must "
                     "show everywhere "
                     "takes a role or an icon token (`icons` in app.forma)",
                     hint, name)};
}
