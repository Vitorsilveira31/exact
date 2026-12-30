// contract/lower/src/theme.rs
#include "lower.h"

static bool theme_check_pins(struct slice text, struct slice_slice_list_pair_list axes, struct slice *error);

// The pair of `axes` named `name`, or null.
static const struct slice_slice_list_pair *theme_axis_named(struct slice_slice_list_pair_list axes,
                                                            struct slice name) {
    EACH (pair, axes)
        if (slice_equal(pair->first, name))
            return pair;
    return nullptr;
}

// The reason an axis is no axis of the design (the text after `setMode`'s or a pin's prefix).
static struct slice theme_no_axis(struct slice axis, struct slice_slice_list_pair_list axes) {
    if (!axes.count)
        return format("this app's design declares no axes, so `{}` is none", axis);
    struct slice_list names = {};
    EACH (pair, axes)
        PUSH(&names, pair->first);
    return format("`{}` is no axis of this app's design ({})", axis, slice_join(names, TEXT(", ")));
}

static bool theme_listed(struct size_list list, size_t index) {
    EACH (item, list)
        if (*item == index)
            return true;
    return false;
}

static struct u16_option theme_stack_zero(void *context, struct slice name) {
    (void)context;
    (void)name;
    return (struct u16_option){true, 0};
}

// The place of a design token's text in its design file.
static struct syntax_span theme_at_span(const struct syntax_at_slice *at, uint32_t source_id) {
    return syntax_span_at(at->line, at->col, at->col + at->value.length, source_id);
}

// theme.rs:567-575
void lower_lowerer_own_push(struct lower_lowerer *self, struct lower_error e) {
    EACH (o, self->errors)
        if (slice_equal(o->id, e.id) && slice_equal(o->message, e.message)
            && syntax_span_equal(o->span, e.span))
            return;
    PUSH(&self->errors, e);
}

// theme.rs:578-603
struct syntax_span theme_token_span_in(struct u32_list package_sources, struct param_token_list params,
                                       const struct theme_origin *origin, uint32_t line, uint32_t col) {
    // A package's token: its line in its package's design (D11).
    struct syntax_span_option span = packages_span(package_sources, line, col);
    if (span.some)
        return span.value;
    // A param's token: its default, where its component declares it.
    if (line >= LOWER_PARAMS_LINE && line < THEME_SYNTHETIC) {
        uint32_t at = line - LOWER_PARAMS_LINE;
        if (at < params.count)
            return params.at[at].param.default_span;
    }
    if (origin->kind == THEME_ORIGIN_INLINE) {
        uint32_t at = line ? line - 1 : 0;
        if (at < origin->inline_.count)
            return origin->inline_.at[at];
        return (struct syntax_span){};
    }
    return syntax_span_at(line, col, col, origin->file);
}

// theme.rs:606-608
struct slice_syntax_span_pair_list theme_overridden_roles(struct lower_cx *cx) {
    return slice_syntax_span_pair_list_clone(cx->roles);
}

// theme.rs:612-623
struct lower_error_list theme_shown_errors(struct lower_cx *cx, struct lower_error_list errors) {
    if (!cx->shown.count)
        return errors;
    EACH (e, errors)
        e->message = params_shown(e->message, cx->shown);
    return errors;
}

// theme.rs:627-639
void theme_bind_axes(struct lower_cx *cx, const struct ast_file *file) {
    cx->axes = (struct slice_slice_list_pair_list){};
    if (!file->design.some)
        return;
    struct design design = {};
    struct forma_diagnostic_list error = {};
    if (!syntax_parse(file->design.value.text, &design, &error))
        return;
    struct slice_slice_list_pair_list axes = {};
    EACH (axis, design.axes)
        PUSH(&axes, {axis->name.value, axis->values});
    cx->axes = axes;
}

// theme.rs:644-656
bool theme_mode_pins(struct lower_cx *cx, const struct ast_attr *a, struct lower_error *error) {
    struct slice_syntax_span_pair_list literals = {};
    scan_literal_leaves(&a->value, &literals);
    // An empty pin declares nothing: the tuple around (`StyleValue::text_unsets`).
    EACH (literal, literals) {
        if (!slice_trim(literal->first).length)
            continue;
        struct slice message = {};
        if (!theme_check_pins(literal->first, cx->axes, &message)) {
            *error = (struct lower_error){TEXT("forma-mode"),
                                          format("`-exact-mode=\"{}\"`: {}", literal->first, message),
                                          literal->second};
            return false;
        }
    }
    return true;
}

// theme.rs:661-702
bool theme_set_mode_args(struct lower_cx *cx, struct expr_list args, struct syntax_span span,
                         struct lower_error *error) {
    if (args.count != 2)
        return true;
    const struct expr *axis = &args.at[0];
    const struct expr *value = &args.at[1];
    if (axis->kind != EXPR_STR)
        return true;
    const struct slice_slice_list_pair *pair = theme_axis_named(cx->axes, axis->str.text);
    if (!pair) {
        *error = (struct lower_error){TEXT("forma-mode"),
                                      format("`setMode`: {}", theme_no_axis(axis->str.text, cx->axes)), span};
        return false;
    }
    if (value->kind == EXPR_STR && !slice_list_has(pair->second, value->str.text)) {
        *error = (struct lower_error){TEXT("forma-mode"),
                                      format("`setMode`: `{}` is no value of `{}` ({})", value->str.text,
                                             axis->str.text, slice_join(pair->second, TEXT(" | "))),
                                      span};
        return false;
    }
    return true;
}

// theme.rs:705-742
// Each pin of `text` in `axes`; the reason one is not.
static bool theme_check_pins(struct slice text, struct slice_slice_list_pair_list axes, struct slice *error) {
    struct slice_list seen = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i < text.length && text.at[i] != ' ' && text.at[i] != ',')
            continue;
        struct slice pin = slice_range(text, start, i);
        start = i + 1;
        if (!pin.length)
            continue;
        // `=` as everywhere a mode is written (`when`, `--mode`, `prefer mode`).
        struct slice colon_axis = {}, colon_value = {};
        if (slice_split_once(pin, TEXT(":"), &colon_axis, &colon_value)) {
            *error = format("`{}` is written `{}={}`: a mode is `axis=value`", pin, colon_axis, colon_value);
            return false;
        }
        struct slice axis = {}, value = {};
        if (!slice_split_once(pin, TEXT("="), &axis, &value)) {
            *error = format("`{}` is no pin: write `axis=value`", pin);
            return false;
        }
        const struct slice_slice_list_pair *pair = theme_axis_named(axes, axis);
        if (!pair) {
            *error = theme_no_axis(axis, axes);
            return false;
        }
        if (!slice_list_has(pair->second, value)) {
            *error =
                format("`{}` is no value of `{}` ({})", value, axis, slice_join(pair->second, TEXT(" | ")));
            return false;
        }
        if (slice_list_has(seen, axis)) {
            *error = format("`{}` is pinned twice", axis);
            return false;
        }
        PUSH(&seen, axis);
    }
    if (!seen.count) {
        *error = TEXT("pins no axis");
        return false;
    }
    return true;
}

// theme.rs:745-769
// The design and its packages folded for admission and linting before lowering.
struct folding_option theme_lint_folding(const struct ast_file *file) {
    struct param_token_list params = params_tokens(file);
    struct lower_error_list_size_list_pair declared = params_declared(params);
    RETAIN(p, &params, !theme_listed(declared.second, (size_t)(p - params.at)));
    struct design_option design = {};
    if (file->theme.some) {
        design = (struct design_option){true, theme_inline_design(&file->theme.value)};
    } else if (file->design.some) {
        struct design parsed = {};
        struct forma_diagnostic_list error = {};
        if (syntax_parse(file->design.value.text, &parsed, &error))
            design = (struct design_option){true, parsed};
    } else if (params.count) {
        design = (struct design_option){true, (struct design){}};
    }
    // Its packages' tokens too, which their views name (D11); what the
    // build refuses of them is the build's to say.
    if (!design.some && file->design.some && !file->theme.some)
        design = (struct design_option){};
    else
        design = packages_merge(design, file->package_designs).first;
    if (!design.some)
        return (struct folding_option){};
    struct design folded = design.value;
    params_add_to(&folded, params, params_identities(file));
    theme_stand_in_profiles(&folded);
    struct folding folding = {};
    struct forma_diagnostic_list error = {};
    if (!forma_check_design(folded, theme_vocab_ref(), &folding, &error))
        return (struct folding_option){};
    return (struct folding_option){true, folding};
}

// theme.rs:772-780
// Bind default token values and the kinds and tuple values style checks read.
struct theme_scope_slice_measure_kind_pair_list_pair theme_lint_scope(struct lower_cx *cx,
                                                                      const struct ast_file *file) {
    struct folding_option folding = theme_lint_folding(file);
    return theme_lint_scope_folded(cx, file, folding.some ? &folding.value : nullptr);
}

// theme.rs:783-862
// [`lint_scope`] of a design already folded by [`lint_folding`].
struct theme_scope_slice_measure_kind_pair_list_pair theme_lint_scope_folded(struct lower_cx *cx,
                                                                             const struct ast_file *file,
                                                                             const struct folding *folding) {
    if (!folding) {
        // No design: no measures or scale either.
        cx->measures.count = 0;
        scale_declare(cx, (struct slice_list){});
        struct theme_decl_option theme = theme_decl(file);
        struct slice_slice_bool_triple_list entries = {};
        if (theme.some)
            EACH (entry, theme.value.entries)
                PUSH(&entries, {entry->name, TEXT("transparent"), false});
        return (struct theme_scope_slice_measure_kind_pair_list_pair){
            theme_declarations(entries), (struct slice_measure_kind_pair_list){}};
    }
    struct slice_list names = {};
    EACH (t, folding->tokens)
        PUSH(&names, t->name);
    scale_declare(cx, names);
    cx->measures = (struct slice_measure_kind_slice_list_triple_list){};
    EACH (t, folding->tokens) {
        if (t->kind == MEASURE_KIND_COLOR || !theme_kind_code(t->kind).some)
            continue;
        struct slice_list values = {};
        EACH (v, t->values) {
            struct slice css = forma_measure_value_css(v);
            if (!slice_list_has(values, css))
                PUSH(&values, css);
        }
        PUSH(&cx->measures, {t->name, t->kind, values});
    }
    struct slice_measure_kind_pair_list inherited = {};
    EACH (t, folding->tokens) {
        bool all_inherited = true;
        EACH (v, t->values)
            if (v->kind != FORMA_MEASURE_VALUE_INHERITED) {
                all_inherited = false;
                break;
            }
        if (all_inherited)
            PUSH(&inherited, {t->name, t->kind});
    }
    struct slice_slice_bool_theme_kind_bool_tuple_list entries = {};
    EACH (t, folding->tokens) {
        bool any_inherited = false;
        EACH (v, t->values)
            if (v->kind == FORMA_MEASURE_VALUE_INHERITED) {
                any_inherited = true;
                break;
            }
        if (any_inherited)
            continue;
        struct theme_kind_option kind = theme_kernel_kind(t->kind);
        if (!kind.some)
            continue;
        struct slice first = t->values.count ? forma_measure_value_css(&t->values.at[0]) : (struct slice){};
        struct slice value = first;
        if (kind.value == THEME_KIND_COLOR) {
            value = TEXT("transparent");
        } else {
            struct slice_option stack_value = typeface_entry(kind.value, first, theme_stack_zero, nullptr);
            if (stack_value.some)
                value = stack_value.value;
        }
        bool varies = false;
        for (uint32_t i = 1; i < t->values.count && !varies; i++)
            varies = !forma_measure_value_equal(&t->values.at[i - 1], &t->values.at[i]);
        PUSH(&entries, {t->name, value, false, kind.value, varies});
    }
    return (struct theme_scope_slice_measure_kind_pair_list_pair){theme_bind(theme_kinded(entries)),
                                                                  inherited};
}

// theme.rs:864-893
struct theme_decl_option theme_decl(const struct ast_file *file) {
    if (file->theme.some)
        return (struct theme_decl_option){true, theme_decl_clone(&file->theme.value)};
    if (!file->design.some)
        return (struct theme_decl_option){};
    const struct design_source *source = &file->design.value;
    struct design design = {};
    struct forma_diagnostic_list error = {};
    if (!syntax_parse(source->text, &design, &error))
        return (struct theme_decl_option){};
    // Each at its place in the design file.
    struct ast_attr_list entries = {};
    EACH (token, design.tokens)
        PUSH(&entries, {.span = theme_at_span(&token->name, source->source_id),
                        .value = {EXPR_STR, .str = {token->value.value,
                                                    theme_at_span(&token->value, source->source_id)}},
                        .name = token->name.value,
                        .written = true});
    return (struct theme_decl_option){true, (struct theme_decl){entries, (struct syntax_span){}}};
}

// theme.rs:898-928
// The inline `theme` as the crate reads it: one token an entry, a bare
// role name (LLP 1095 D4's `"secondary-grouped-background"`) in the crate's
// spelling unless an entry is called that.
struct design theme_inline_design(const struct theme_decl *theme) {
    struct design design = {.name = TEXT("app")};
    for (uint32_t i = 0; i < theme->entries.count; i++) {
        const struct ast_attr *entry = &theme->entries.at[i];
        if (entry->value.kind != EXPR_STR)
            continue;
        struct slice text = slice_trim(entry->value.str.text);
        struct u8_slice_pair_option role = theme_role_named(text);
        bool named = false;
        EACH (other, theme->entries)
            if (slice_equal(other->name, text)) {
                named = true;
                break;
            }
        struct slice value = role.some && !named ? role.value.second : text;
        PUSH(&design.tokens, {.name = {.value = entry->name, .line = i + 1, .col = 1},
                              .value = {.value = value, .line = i + 1, .col = 1}});
    }
    return design;
}

// theme.rs:933-941
// Stand `transparent` in for each token whose value is a profile's colour
// (`color(--…)`), which the crate does not fold alone: what a caller that
// folds the design outside the build reads.
void theme_stand_in_profiles(struct design *design) {
    EACH (t, design->tokens) {
        bool profiled = theme_profile_color(t->value.value);
        EACH (w, t->whens)
            profiled = profiled || theme_profile_color(w->value.value);
        if (profiled) {
            t->value.value = TEXT("transparent");
            t->whens.count = 0;
            t->meta.count = 0;
        }
    }
}

// theme.rs:949-953
// The design's length or number token `text` names, while its styles are
// lowered: its kind and its distinct values over the app's tuples.
// A base name the design leaves unset (LLP 1121 stage 11 B) is the
// scale's length, its values every column's that draws in px.
// An expression over base names it leaves unset (stage 12 B2) is each
// column's px.
struct measure_kind_slice_list_pair_option theme_measure_values(struct lower_cx *cx, struct slice text) {
    struct measure_kind_slice_list_pair_option written = theme_measure_written(cx, text);
    if (written.some)
        return (struct measure_kind_slice_list_pair_option){
            true, {written.value.first, scale_expanded(written.value.first, written.value.second)}};
    struct slice_list_option values = scale_values(cx, text);
    if (values.some)
        return (struct measure_kind_slice_list_pair_option){true, {MEASURE_KIND_LENGTH, values.value}};
    return (struct measure_kind_slice_list_pair_option){};
}

// theme.rs:957-962
// The design's length or number token `text` names: its kind and its
// distinct values over the app's tuples, as the plan carries them.
struct measure_kind_slice_list_pair_option theme_measure_written(struct lower_cx *cx, struct slice text) {
    struct slice name = slice_trim(text);
    EACH (m, cx->measures)
        if (slice_equal(m->first, name))
            return (struct measure_kind_slice_list_pair_option){true,
                                                                {m->second, slice_list_clone(m->third)}};
    return (struct measure_kind_slice_list_pair_option){};
}

// theme.rs:966-968
// The design's length or number token `text` names, while its styles are
// lowered: its kind.
struct measure_kind_option theme_measure_named(struct lower_cx *cx, struct slice text) {
    struct measure_kind_slice_list_pair_option values = theme_measure_values(cx, text);
    if (!values.some)
        return (struct measure_kind_option){};
    return (struct measure_kind_option){true, values.value.first};
}

// theme.rs:972-976
// Whether the design has a number token (a computed string may name one
// in a number row, LLP 1121 D7).
bool theme_number_tokens(struct lower_cx *cx) {
    EACH (m, cx->measures)
        if (m->second == MEASURE_KIND_NUMBER)
            return true;
    return false;
}
