// contract/lower/src/theme.rs
#include "lower.h"

static const struct slice THEME_RESERVED_1[] = {
    TEXT("none"),
    TEXT("auto"),
    TEXT("to"),
    TEXT("top"),
    TEXT("bottom"),
    TEXT("left"),
    TEXT("right"),
    TEXT("center"),
    TEXT("at"),
    TEXT("inset"),
    TEXT("circle"),
    TEXT("ellipse"),
    TEXT("closest-side"),
    TEXT("closest-corner"),
    TEXT("farthest-side"),
    TEXT("farthest-corner"),
    TEXT("repeat"),
    TEXT("no-repeat"),
    TEXT("solid"),
    TEXT("dashed"),
    TEXT("dotted"),
    TEXT("double"),
    TEXT("hidden"),
    TEXT("thin"),
    TEXT("medium"),
    TEXT("thick"),
    TEXT("srgb"),
    TEXT("srgb-linear"),
    TEXT("display-p3"),
    TEXT("a98-rgb"),
    TEXT("prophoto-rgb"),
    TEXT("rec2020"),
    TEXT("xyz"),
    TEXT("xyz-d50"),
    TEXT("xyz-d65"),
    TEXT("lab"),
    TEXT("lch"),
    TEXT("oklab"),
    TEXT("oklch"),
    TEXT("hsl"),
    TEXT("hwb"),
    TEXT("hue"),
    TEXT("shorter"),
    TEXT("longer"),
    TEXT("increasing"),
    TEXT("decreasing"),
};
const struct slice_list THEME_RESERVED = {(void *)THEME_RESERVED_1, 46, 0};

static void lower_lowerer_design_refusal(struct lower_lowerer *self, const struct forma_diagnostic *d,
                                         const struct theme_origin *origin,
                                         struct scan_synthetic_list synthetic);

// theme.rs:61-72
struct u8_option theme_kind_code(enum measure_kind kind) {
    switch (kind) {
    case MEASURE_KIND_COLOR:
        return (struct u8_option){true, THEME_KIND_COLOR};
    case MEASURE_KIND_LENGTH:
        return (struct u8_option){true, THEME_KIND_LENGTH};
    case MEASURE_KIND_NUMBER:
        return (struct u8_option){true, THEME_KIND_NUMBER};
    case MEASURE_KIND_BOX_SHADOW:
        return (struct u8_option){true, THEME_KIND_BOX_SHADOW};
    case MEASURE_KIND_TEXT_SHADOW:
        return (struct u8_option){true, THEME_KIND_TEXT_SHADOW};
    case MEASURE_KIND_TYPE:
        return (struct u8_option){true, THEME_KIND_TYPE};
    case MEASURE_KIND_FAMILY:
        return (struct u8_option){true, THEME_KIND_FAMILY};
    case MEASURE_KIND_DURATION:
    case MEASURE_KIND_EASING:
        return (struct u8_option){};
    }
    UNREACHABLE("theme_kind_code: a measure kind out of range");
}

// theme.rs:75-87
struct theme_kind_option theme_kernel_kind(enum measure_kind kind) {
    switch (kind) {
    case MEASURE_KIND_COLOR:
        return (struct theme_kind_option){true, THEME_KIND_COLOR};
    case MEASURE_KIND_LENGTH:
        return (struct theme_kind_option){true, THEME_KIND_LENGTH};
    case MEASURE_KIND_NUMBER:
        return (struct theme_kind_option){true, THEME_KIND_NUMBER};
    case MEASURE_KIND_BOX_SHADOW:
        return (struct theme_kind_option){true, THEME_KIND_BOX_SHADOW};
    case MEASURE_KIND_TEXT_SHADOW:
        return (struct theme_kind_option){true, THEME_KIND_TEXT_SHADOW};
    case MEASURE_KIND_TYPE:
        return (struct theme_kind_option){true, THEME_KIND_TYPE};
    case MEASURE_KIND_FAMILY:
        return (struct theme_kind_option){true, THEME_KIND_FAMILY};
    case MEASURE_KIND_DURATION:
    case MEASURE_KIND_EASING:
        return (struct theme_kind_option){};
    }
    UNREACHABLE("theme_kernel_kind: a measure kind out of range");
}

// theme.rs:90-106
struct u8_option theme_role_id(struct slice name) {
    struct u8_option role = roles_role(name);
    if (role.some)
        return role;
    if (slice_starts(name, TEXT("-")))
        return (struct u8_option){};
    return roles_role(format("-exact-{}", name));
}

// theme.rs:110-119
struct u8_slice_pair_option theme_role_named(struct slice name) {
    struct u8_option id = theme_role_id(name);
    if (!id.some)
        return (struct u8_slice_pair_option){};
    const struct color_role *role = roles_role_of(id.value);
    if (!role)
        return (struct u8_slice_pair_option){};
    struct slice row = roles_is_css_system(role) ? role->name : format("-exact-{}", role->name);
    return (struct u8_slice_pair_option){true, {id.value, row}};
}

// theme.rs:121-128
bool theme_parses(struct slice text);

bool theme_profile_color(struct slice value) {
    struct slice text = slice_trim(value);
    return forma_within_bounds(value) && text.length >= 8
           && slice_equal_ignore_case(slice_to(text, 8), TEXT("color(--")) && theme_parses(text);
}

// theme.rs:130-133
bool theme_parses(struct slice text) {
    return color_value_parse_light_dark(text).some || color_parse(text).some;
}

static struct slice theme_hex(uint32_t c) {
    return format("#{:08x}", c);
}

// theme.rs:136-180
static struct vocab theme_vocab_build(void) {
    struct slice_slice_pair_list text_styles = {};
    EACH (style, TEXT_STYLES)
        PUSH(&text_styles, {style->name, style->alias});
    struct slice_list lengths = {};
    EACH (name, NAMED_LENGTHS)
        PUSH(&lengths, *name);
    EACH (ramp, LENGTH_RAMPS)
        PUSH(&lengths, ramp->first);
    struct slice_list named_lengths = vocab_named_lengths(text_styles, lengths);

    struct slice_slice_pair_list sizes = {};
    EACH (name, named_lengths) {
        struct relative_unit_f32_pair_option parsed = relative_parse(*name);
        if (!parsed.some)
            continue;
        struct env_env env = env_env_default();
        float px = relative_unit_basis(&parsed.value.first, MEDIUM, MEDIUM, 1.0f, &env) * parsed.value.second;
        PUSH(&sizes, {*name, shortest_text((struct shortest){px})});
    }
    struct slice_slice_pair_list scaled = scale_sizes();
    EXTEND(&sizes, scaled);

    struct forma_role_list roles = {};
    EACH (role, GENERATED_COLOR_ROLES)
        PUSH(&roles, {role->name,
                      roles_is_css_system(role),
                      {{theme_hex(role->light), theme_hex(role->dark)}},
                      roles_web_accent(role)});
    return (struct vocab){roles, named_lengths, sizes, scale_names()};
}

// The vocabulary, built once per compile; `theme.rs` keeps two statics of it, equal in content.
static thread_local const struct vocab *VOCAB;

static const struct vocab *theme_vocab_cached(void) {
    if (!VOCAB) {
        clear_at_end(&VOCAB, sizeof VOCAB);
        struct vocab *built = NEW(struct vocab);
        *built = theme_vocab_build();
        VOCAB = built;
    }
    return VOCAB;
}

// theme.rs:136-180
struct vocab theme_vocab(void) {
    return vocab_clone(theme_vocab_cached());
}

// theme.rs:182-185
const struct vocab *theme_vocab_ref(void) {
    return theme_vocab_cached();
}

// theme.rs:240-242
bool theme_same_name(struct slice a, struct slice b) {
    if (slice_equal(a, b))
        return true;
    struct u8_slice_pair_option x = theme_role_named(a);
    struct u8_slice_pair_option y = theme_role_named(b);
    return x.some && y.some && x.value.first == y.value.first;
}

// A refusal of the fold, kept until the design's refusals are written.
struct theme_refused {
    struct forma_diagnostic diagnostic;
    struct scan_synthetic_list synthetic;
};
LIST(theme_refused_list, struct theme_refused);

// The synthetic tokens a declaration sees: where the design's refusals are built.
struct theme_typing_context {
    const struct lower_lowerer *self;
    const struct ast_component *root;
};

// The icon homes, the spans and the exported test of the icons' `declare`.
struct theme_home_context {
    struct slice_option asset_root;
    struct design_source_list packages;
    struct param_token_list params;
};

struct theme_span_context {
    struct u32_list package_sources;
    struct param_token_list params;
    const struct theme_origin *origin;
};

struct theme_exported_context {
    struct slice_set roots;
    bool bindable;
    struct syntax_at_slice_list_option exports;
};

static struct typing declare_theme_typing(void *context) {
    const struct theme_typing_context *t = context;
    const struct types *types = t->self->types;
    struct types_scope scope = types_component_scope(types, t->root, &types->components.at[0]);
    return typing_new(scope, types_shapes_clone(&types->shapes));
}

static struct home declare_theme_home(void *context, const struct icon_icon *icon) {
    const struct theme_home_context *c = context;
    return home_of(icon, c->asset_root, c->packages, c->params);
}

static struct syntax_span declare_theme_span(void *context, uint32_t line, uint32_t col) {
    const struct theme_span_context *c = context;
    return theme_token_span_in(c->package_sources, c->params, c->origin, line, col);
}

static bool declare_theme_exported(void *context, struct slice name) {
    const struct theme_exported_context *c = context;
    if (slice_set_has(c->roots, name))
        return true;
    if (!c->bindable)
        return false;
    if (!c->exports.some)
        return true;
    EACH (x, c->exports.value)
        if (slice_equal(x->value, name))
            return true;
    return false;
}

static void declare_theme_refuse(void *context, const struct forma_diagnostic *d,
                                 struct scan_synthetic_list synthetic) {
    struct theme_refused_list *refused = context;
    PUSH(refused, ((struct theme_refused){*d, COPY(synthetic)}));
}

static void declare_theme_refusals_push(void *self, struct lower_error e) {
    lower_lowerer_refusals_push(self, e);
}

static struct syntax_span declare_theme_refusals_span(void *self, const struct theme_origin *origin,
                                                      uint32_t line, uint32_t col) {
    return lower_lowerer_span(self, origin, line, col);
}

static void declare_theme_bind_push(void *self, struct lower_error e) {
    lowering_push(self, e);
}

static struct syntax_span declare_theme_bind_span(void *self, const struct theme_origin *origin,
                                                  uint32_t line, uint32_t col) {
    return lowering_span(self, origin, line, col);
}

// A refusal at `span` saying `text` was said already.
static bool declare_theme_bind_said(void *self, struct syntax_span span, struct slice text) {
    const struct lowering *l = self;
    EACH (e, l->l->errors)
        if (syntax_span_equal(e->span, span) && slice_contains(e->message, text))
            return true;
    return false;
}

static struct lower_cx *declare_theme_bind_cx(void *self) {
    return lowering_cx(self);
}

static void declare_theme_bind_plan(void *self, struct theme_entry_list entries, const struct folding *folding) {
    lowering_plan(self, entries, folding);
}
static struct slice_list declare_theme_bind_stacks(void *self, struct theme_entry_list entries) {
    return lowering_stacks(self, entries);
}

// Whether a list holds `i`.
static bool declare_theme_listed(struct size_list list, size_t i) {
    EACH (x, list)
        if (*x == i)
            return true;
    return false;
}

// Whether an expression names a profile's colour (`scan::words`, `same_name`).
static bool declare_theme_names_profile(struct slice expr, struct profiled_list profiled) {
    EACH (w, scan_words(expr))
        EACH (p, profiled)
            if (theme_same_name(p->name, *w))
                return true;
    return false;
}

// A synthetic token kept unless it names a profile's colour; a strict one that does is refused.
static bool declare_theme_keep_synthetic(struct lower_lowerer *self, const struct scan_synthetic *s,
                                         struct profiled_list profiled) {
    bool named = declare_theme_names_profile(s->expr, profiled);
    if (named && s->strict)
        PUSH(&self->errors,
             ((struct lower_error){
                 TEXT("lower-theme-value"),
                 format("`{}`: a profile's colour (`color(--…)`) is named whole, not inside an "
                        "expression",
                        s->expr),
                 s->span}));
    return !named;
}

// A token whose name is a component's param (`forma-param-name`).
static void declare_theme_param_name(struct lower_lowerer *self, const struct theme_origin *origin,
                                     const struct syntax_token *t) {
    if (!slice_starts(t->name.value, PARAMS_PREFIX))
        return;
    lower_lowerer_own_push(
        self, (struct lower_error){TEXT("forma-param-name"),
                                   format("`{}`: a token named `param.…` is a component's param, which its "
                                          "component's `params` section "
                                          "declares; name this token otherwise",
                                          t->name.value),
                                   lower_lowerer_token_span(self, origin, t->name.line, t->name.col)});
}

// theme.rs:267-488
struct theme_scope lower_lowerer_declare_theme(struct lower_lowerer *self, const struct ast_file *file,
                                               const struct ast_component *root, bool bindable,
                                               struct slice_option asset_root,
                                               struct icons_target_list targets) {
    // theme.rs:275-287
    var_tokens_note(&self->cx, file);
    self->sharing.properties = properties_new(file);
    icons_clear(&self->cx, targets);
    self->cx.roles.count = 0;
    control_roles_note_accent(&self->cx, (struct f64_bool_pair_option){}, (struct f64_bool_pair_option){});
    self->cx.axes.count = 0;
    self->cx.candidates.count = 0;
    self->cx.rows.count = 0;
    self->cx.left = (struct left){};
    self->cx.measures.count = 0;
    scale_declare(&self->cx, (struct slice_list){});
    self->cx.retention = (struct retention_option){};
    self->cx.motion.count = 0;

    // theme.rs:288-292
    struct param_token_list params = params_tokens(file);
    self->cx.params = param_token_list_clone(params);
    self->cx.shown = param_token_list_clone(params);

    // theme.rs:293-298
    struct design_theme_origin_pair_option found = lower_lowerer_design(self, file);
    if (!found.some && params.count)
        found = (struct design_theme_origin_pair_option){true,
                                                         {(struct design){}, {.kind = THEME_ORIGIN_INLINE}}};
    if (!found.some)
        return theme_declarations((struct slice_slice_bool_triple_list){});
    struct design design = found.value.first;
    struct theme_origin origin = found.value.second;

    // theme.rs:299-306
    EACH (a, design.axes)
        PUSH(&self->cx.axes, {a->name.value, slice_list_clone(a->values)});

    // theme.rs:307-315
    EACH (t, design.tokens)
        declare_theme_param_name(self, &origin, t);
    EACH (t, design.icons)
        declare_theme_param_name(self, &origin, t);

    // theme.rs:316-319
    struct lower_error_list reached = rewrite_reached(&self->cx, root, params);
    EACH (e, reached)
        lower_lowerer_own_push(self, *e);

    // theme.rs:321-326
    struct lower_error_list_size_list_pair declared_params = params_declared(params);
    EACH (e, declared_params.first)
        lower_lowerer_own_push(self, *e);

    // theme.rs:327-333
    struct param_token_list kinded = {};
    for (size_t i = 0; i < params.count; i++)
        if (!declare_theme_listed(declared_params.second, i))
            PUSH(&kinded, params.at[i]);
    self->cx.params = param_token_list_clone(kinded);

    // theme.rs:340-351
    struct slice_list identities = params_identities(file);
    struct slice_syntax_span_pair_list overridden = {};
    struct slice_set seen = {};
    struct params_resolver resolver = params_resolver_new(kinded, identities);
    EACH (entry, design.params) {
        const struct param_token *p = nullptr;
        struct lower_error ignored = {};
        if (params_resolver_resolve(&resolver, entry->name.value, &p, &ignored)
            && slice_set_add(&seen, p->token))
            PUSH(&overridden,
                 {p->token, lower_lowerer_token_span(self, &origin, entry->name.line, entry->name.col)});
    }

    // theme.rs:352-361
    struct u32_u32_lower_error_triple_list lines = anatomy_param_lines(&design, kinded, identities, file);
    EXTEND(&lines, params_entry_errors(&design, kinded, identities));
    EXTEND(&lines,
           params_written_ranges(&design, kinded, identities, theme_vocab_ref(), (struct slice_option){}));
    EACH (l, lines) {
        struct lower_error e = l->third;
        e.span = lower_lowerer_token_span(self, &origin, l->first, l->second);
        lower_lowerer_own_push(self, e);
    }
    params_add_to(&design, kinded, identities);

    // theme.rs:363-379
    struct rows_declared declared = {slice_declared_font_map_clone(self->declared_fonts),
                                     slice_slice_u64_i64_option_tuple_list_clone(self->font_files)};
    struct theme_typing_context typing_context = {self, root};
    struct scan_said said = retained_scan(&self->cx, file, root, &design, &declared, declare_theme_typing,
                                          &typing_context, self->declaration_arms, self->carried_rows);

    // theme.rs:380-387
    EACH (t, design.tokens) {
        const struct slice name = t->name.value;
        if (slice_set_has(self->sharing.properties.references, name)) {
            slice_set_add(&self->sharing.properties.design, name);
            slice_set_add(&said.words, name);
        }
    }

    // theme.rs:393-404
    size_t component_params = 0;
    EACH (c, file->components)
        component_params += c->params.list.count;
    struct retention retention = {
        .bindable = bindable,
        .computed = said.computed,
        .computed_measure = said.computed_measure,
        .words = TAKE(&said.words),
        .folded = slice_set_clone(said.folded),
    };
    for (size_t i = component_params; i < params.count; i++)
        slice_set_add(&retention.native_params, params.at[i].token);

    // theme.rs:405-410
    self->cx.retention = (struct retention_option){true, retention_clone(&retention)};
    EACH (s, said.synthetic)
        PUSH(&self->cx.candidates, {s->expr, s->strict});

    // theme.rs:411-413
    if (lower_cx_stops_at_retention(&self->cx))
        return theme_declarations((struct slice_slice_bool_triple_list){});

    // theme.rs:414-427
    struct slice_set roots = retention_retain_native_params(&retention, &design);
    struct refusals refusals_sink = {self, declare_theme_refusals_push, declare_theme_refusals_span};
    struct profiled_list profiled = bind_profiles(&refusals_sink, &design, &origin);
    RETAIN(s, &said.synthetic, declare_theme_keep_synthetic(self, s, profiled));

    // theme.rs:428-447
    struct theme_refused_list refused = {};
    struct folding_option folding_opt = bind_fold(&design, &said.synthetic, declare_theme_refuse, &refused);
    EACH (r, refused)
        lower_lowerer_design_refusal(self, &r->diagnostic, &origin, r->synthetic);
    if (!folding_opt.some) {
        struct slice_list icon_names = {};
        EACH (t, design.icons)
            PUSH(&icon_names, t->name.value);
        icons_mark_refused(&self->cx, icon_names);
        return theme_declarations((struct slice_slice_bool_triple_list){});
    }
    struct folding folding = folding_opt.value;
    if (lower_lowerer_package_references(self, &folding, file))
        return theme_declarations((struct slice_slice_bool_triple_list){});

    // theme.rs:448-455
    control_roles_note_accent(&self->cx, forma_white_over(folding.tokens, TEXT("AccentColor")),
                              forma_accent_as_text(folding.tokens));
    struct lower_error_list folded_errors =
        params_folded(kinded, &folding, overridden, (struct syntax_span_option){});
    EACH (e, folded_errors)
        lower_lowerer_own_push(self, *e);

    // theme.rs:456-477 (the icons' SVGs, and a source per shipped target)
    struct theme_exported_context exported_context = {roots, bindable, folding.design.exports};
    struct theme_home_context home_context = {asset_root, file->package_designs, kinded};
    struct theme_span_context span_context = {u32_list_clone(self->cx.package_sources),
                                              param_token_list_clone(self->cx.params), &origin};
    struct lower_error_list icon_errors =
        icons_declare(&self->cx, folding.icons, declare_theme_home, &home_context, declare_theme_span,
                      &span_context, declare_theme_exported, &exported_context);
    EXTEND(&self->errors, icon_errors);

    // theme.rs:478-486
    struct slice_list synthetic = {};
    EACH (x, said.synthetic)
        PUSH(&synthetic, x->expr);
    struct lowering sink_lowering = {.l = self, .synthetic = said.synthetic, .retention = &retention};
    struct bind_sink bind_sink = {
        .self = &sink_lowering,
        .push = declare_theme_bind_push,
        .span = declare_theme_bind_span,
        .said = declare_theme_bind_said,
        .plan = declare_theme_bind_plan,
        .stacks = declare_theme_bind_stacks,
        .cx = declare_theme_bind_cx,
    };
    struct theme_entry_list_theme_scope_pair bound = lower_theme_bind(&bind_sink, &folding, synthetic, profiled, &origin);
    self->inherited_dials = inherit_dials(bound.first);
    self->theme = bound.first;
    return bound.second;
}

// theme.rs:492-516
struct design_theme_origin_pair_option lower_lowerer_app_design(struct lower_lowerer *self,
                                                                const struct ast_file *file) {
    if (file->design.some && file->theme.some)
        PUSH(&self->errors, ((struct lower_error){TEXT("forma-two-sources"),
                                                  TEXT("this app has a design (`app.forma`) and an inline "
                                                       "`theme`: an app has one or the other; move the "
                                                       "entries into `app.forma`'s `theme` block"),
                                                  file->theme.value.span}));
    if (file->design.some) {
        const struct design_source *d = &file->design.value;
        struct theme_origin origin = {.kind = THEME_ORIGIN_FILE, .file = d->source_id};
        struct design design = {};
        struct forma_diagnostic_list errors = {};
        if (syntax_parse(d->text, &design, &errors))
            return (struct design_theme_origin_pair_option){true, {design, origin}};
        EACH (e, errors)
            lower_lowerer_design_refusal(self, e, &origin, (struct scan_synthetic_list){});
        return (struct design_theme_origin_pair_option){};
    }
    if (!file->theme.some)
        return (struct design_theme_origin_pair_option){};
    const struct theme_decl *theme = &file->theme.value;
    struct design design = theme_inline_design(theme);
    struct syntax_span_list spans = {};
    EACH (e, theme->entries)
        PUSH(&spans, e->span);
    return (struct design_theme_origin_pair_option){
        true, {design, {.kind = THEME_ORIGIN_INLINE, .inline_ = spans}}};
}

// theme.rs:520-522
struct syntax_span lower_lowerer_token_span(struct lower_lowerer *self, const struct theme_origin *origin,
                                            uint32_t line, uint32_t col) {
    return theme_token_span_in(self->cx.package_sources, self->cx.params, origin, line, col);
}

// theme.rs:526-565
// The crate's refusal, where it was written: an inline entry, a synthetic token's row, or the
// design file's line.
static void lower_lowerer_design_refusal(struct lower_lowerer *self, const struct forma_diagnostic *d,
                                         const struct theme_origin *origin,
                                         struct scan_synthetic_list synthetic) {
    const struct param_token *param = nullptr;
    if (d->line >= LOWER_PARAMS_LINE && d->line < THEME_SYNTHETIC
        && d->line - LOWER_PARAMS_LINE < self->cx.params.count)
        param = &self->cx.params.at[d->line - LOWER_PARAMS_LINE];
    struct syntax_span span;
    struct slice message;
    if (param) {
        span = param->param.default_span;
        message = format("param `{}`: {}", param->full, d->message);
    } else if (d->line >= THEME_SYNTHETIC) {
        struct scan_synthetic *s = &synthetic.at[d->line - THEME_SYNTHETIC];
        // The row checker can also see the missing word in this color.
        // Keep the fold's diagnostic at the literal where it was written.
        if (slice_is(d->id, "forma-unknown-token"))
            syntax_span_set_add(&self->cx.refused_colors, s->span);
        span = s->span;
        message = format("`{}`: {}", s->expr, d->message);
    } else {
        span = lower_lowerer_token_span(self, origin, d->line, d->col);
        message = packages_unband(d->message);
    }
    lower_lowerer_own_push(self, (struct lower_error){d->id, message, span});
}
