// contract/lower/src/theme/bind.rs
#include "../lower.h"

static struct slice bind_dial_name(void *context, size_t i) {
    const struct folding *folding = context;
    return folding->design.dials.at[i].name.value;
}

// bind.rs:184-358
struct theme_entry_list_theme_scope_pair lower_theme_bind(struct bind_sink *sink, const struct folding *folding,
                                              struct slice_list exprs, struct profiled_list profiled,
                                              const struct theme_origin *origin) {
    struct theme_entry_list entries = {};
    for (uint32_t i = 0; i < folding->tokens.count; i++) {
        const struct forma_check_checked *t = &folding->tokens.at[i];
        const struct forma_measure_value *first = FIRST(t->values);
        if (!first)
            continue;
        bool inherits = false, all_inherit = true;
        EACH (v, t->values) {
            bool is_inherited = v->kind == FORMA_MEASURE_VALUE_INHERITED;
            inherits |= is_inherited;
            all_inherit &= is_inherited;
        }
        if (inherits && !all_inherit) {
            const struct syntax_at_slice *at = &folding->design.tokens.at[i].value;
            sink->push(sink->self, (struct lower_error){
                                       TEXT("forma.inherit-computed"),
                                       format("`{}` mixes inherited and authored values across app modes: "
                                              "author the dial, or use it directly",
                                              t->name),
                                       sink->span(sink->self, origin, at->line, at->col)});
            continue;
        }
        struct slice rest = {};
        size_t index = 0;
        bool synthetic = slice_strip_prefix(t->name, TEXT("~"), &rest) && slice_size(rest, &index);
        if (synthetic && index >= exprs.count)
            UNREACHABLE("a synthetic token names one of the design's expressions");
        struct slice name = synthetic ? exprs.at[index] : folding->design.tokens.at[i].name.value;
        // A token's name as written (LLP 1095 D4's bare `secondary-label`).
        const struct syntax_at_slice *at = &folding->design.tokens.at[i].name;
        struct u8_slice_pair_option role = {};
        if (!synthetic)
            role = theme_role_named(name);
        const struct fold_folded *colour = forma_measure_value_color(first);
        if (!synthetic && colour
            && !bind_admitted(sink, name, role, colour, (struct u32_u32_pair){at->line, at->col}, origin))
            continue;
        // A profile's colour, carried as written, is the default's.
        const struct profiled *profile = nullptr;
        if (!synthetic)
            EACH (p, profiled)
                if (slice_equal(p->name, name)) {
                    profile = p;
                    break;
                }
        struct slice_list slices = {};
        EACH (v, t->values)
            PUSH(&slices, forma_measure_value_css(v));
        struct slice_list open = {};
        bool follows = false;
        EACH (v, t->values) {
            const struct fold_folded *c = forma_measure_value_color(v);
            follows |= c && fold_folded_follows(c).count > 0;
        }
        if (follows)
            EACH (v, t->values) {
                const struct fold_folded *c = forma_measure_value_color(v);
                if (c)
                    PUSH(&open, fold_folded_formula(c, bind_dial_name, (void *)folding));
            }
        // Every tuple the default stands in, which no `when` replaced.
        if (profile) {
            struct slice stand_in = slices.at[0];
            EACH (s, slices)
                if (slice_equal(*s, stand_in))
                    *s = profile->value;
        }
        struct slice entry_value = slices.at[0];
        bool same = true;
        EACH (s, slices)
            same &= slice_equal(*s, entry_value);
        if (same)
            slices.count = 0;
        // A role crosses to the hosts once, for the surfaces they draw
        // (LLP 1095 D4's reach): it has one value, whatever the modes.
        if (role.some && slices.count) {
            sink->push(sink->self, (struct lower_error){
                                       TEXT("forma-role-axis"),
                                       format("`{}` overrides a role and varies by an app axis: a role has "
                                              "one value, which the hosts' own surfaces read; vary a token "
                                              "the rows name instead",
                                              name),
                                       sink->span(sink->self, origin, at->line, at->col)});
            continue;
        }
        // An expression over base names every host can fold (stage 12
        // B2), and a shadow over them every host can draw (B3).
        struct slice_slice_pair_option refused = scale_refusal(t->kind, name, entry_value);
        for (uint32_t k = 0; !refused.some && k < slices.count; k++)
            refused = scale_refusal(t->kind, name, slices.at[k]);
        if (refused.some) {
            struct syntax_span span = sink->span(sink->self, origin, at->line, at->col);
            // A ranged param's own check said it already, at its line.
            if (!sink->said(sink->self, span, TEXT("doesn't fold to a length")))
                sink->push(sink->self, (struct lower_error){refused.value.first, refused.value.second, span});
            continue;
        }
        if (role.some) {
            struct syntax_span span = sink->span(sink->self, origin, at->line, at->col);
            struct slice row = role.value.second;
            struct slice stripped = {};
            struct slice text = slice_strip_prefix(row, TEXT("-exact-"), &stripped) ? stripped : row;
            PUSH(&sink->cx(sink->self)->roles, {text, span});
        }
        struct slice_option entry_role = {};
        if (role.some)
            entry_role = (struct slice_option){true, role.value.second};
        struct theme_entry entry = {
            .inherited = inherits,
            .name = name,
            .role = entry_role,
            .value = entry_value,
            .slices = slices,
            .open = open,
            .kind = t->kind,
            .span = sink->span(sink->self, origin, at->line, at->col),
        };
        PUSH(&entries, entry);
    }
    // A motion token is written into its rows here (D3): by name.
    {
        struct lower_cx *cx = sink->cx(sink->self);
        struct slice_slice_pair_list motion = {};
        EACH (e, entries)
            if (!e->inherited && (e->kind == MEASURE_KIND_DURATION || e->kind == MEASURE_KIND_EASING))
                PUSH(&motion, {e->name, e->value});
        cx->motion = motion;
        struct slice_list names = {};
        EACH (t, folding->tokens)
            PUSH(&names, t->name);
        scale_declare(cx, names);
        struct slice_measure_kind_slice_list_triple_list measures = {};
        EACH (e, entries) {
            if (e->inherited || e->kind == MEASURE_KIND_COLOR || !theme_kind_code(e->kind).some)
                continue;
            struct slice_list values = {};
            PUSH(&values, e->value);
            EACH (v, e->slices)
                if (!slice_list_has(values, *v))
                    PUSH(&values, *v);
            PUSH(&measures, {e->name, e->kind, values});
        }
        cx->measures = measures;
        // The app's axes, which a pin and `setMode` name (D5).
        struct slice_slice_list_pair_list axes = {};
        EACH (axis, folding->design.axes)
            PUSH(&axes, {axis->name.value, axis->values});
        cx->axes = axes;
    }
    sink->plan(sink->self, entries, folding);
    // A type or family token's family is a stack the plan declares, as
    // a literal `font-family`'s is, and a bound table holds its id
    // (stage 6 C).
    struct slice_list kernel_values = sink->stacks(sink->self, entries);
    struct slice_slice_bool_theme_kind_bool_tuple_list tuples = {};
    for (uint32_t i = 0; i < entries.count; i++) {
        const struct theme_entry *e = &entries.at[i];
        if (e->inherited)
            continue;
        struct slice kernel_value = kernel_values.at[i];
        bool varies = e->slices.count > 0;
        bool tint = false;
        if (e->role.some) {
            struct u8_option id = roles_role(e->role.value);
            tint = id.some && roles_tint(id.value);
        }
        struct theme_kind_option kind = theme_kernel_kind(e->kind);
        if (kind.some && !tint)
            PUSH(&tuples, {e->name, kernel_value, false, kind.value, varies});
        if (e->role.some && !tint && kind.some)
            PUSH(&tuples, {e->role.value, kernel_value, true, kind.value, varies});
    }
    struct theme_scope scope = theme_bind(theme_kinded(tuples));
    return (struct theme_entry_list_theme_scope_pair){entries, scope};
}

// bind.rs:362-400
bool bind_admitted(struct bind_sink *sink, struct slice name, struct u8_slice_pair_option role,
                   const struct fold_folded *value, struct u32_u32_pair arg4,
                   const struct theme_origin *origin) {
    struct syntax_span span = sink->span(sink->self, origin, arg4.first, arg4.second);
    struct slice id = {}, message = {};
    bool refused = false;
    if (!role.some) {
        if (slice_list_has(THEME_RESERVED, slice_ascii_lower(name))) {
            refused = true;
            id = TEXT("lower-theme-name");
            message = format("`{}` is a CSS keyword; name the token otherwise", name);
        }
    } else if (roles_tint(role.value.first) && role.value.first != roles_accent()) {
        refused = true;
        id = TEXT("lower-theme-tint");
        message = format("`{}` is drawn in the app's tint: a theme sets the tint with `AccentColor`", name);
    } else if (role.value.first == roles_accent() && value->kind == FOLD_FOLDED_HOST
               && value->host.kind == FOLD_HOST_ROLE) {
        struct slice row = value->host.role;
        struct u8_option row_role = roles_role(row);
        if (row_role.some && roles_tint(row_role.value)) {
            refused = true;
            id = TEXT("lower-theme-tint");
            message =
                format("`{}=\"{}\"` names a role drawn in the tint itself: the tint is a colour, a platform "
                       "colour or another role",
                       name, row);
        }
    }
    if (!refused)
        return true;
    sink->push(sink->self, (struct lower_error){id, message, span});
    return false;
}

// bind.rs:410-412
void lowering_push(struct lowering *self, struct lower_error e) {
    lower_lowerer_own_push(self->l, e);
}

// bind.rs:413-415
struct syntax_span lowering_span(const struct lowering *self, const struct theme_origin *origin,
                                 uint32_t line, uint32_t col) {
    return lower_lowerer_token_span(self->l, origin, line, col);
}

// bind.rs:419-424
bool lowering_said(const struct lowering *self, struct syntax_span span, struct slice text) {
    EACH (e, self->l->errors)
        if (syntax_span_equal(e->span, span) && slice_contains(e->message, text))
            return true;
    return false;
}

// bind.rs:425-462
void lowering_plan(struct lowering *self, struct theme_entry_list entries, const struct folding *folding) {
    EACH (axis, folding->design.axes)
        plan_builder_axis(&self->l->b, axis->name.value, axis->values);
    // D7's retention: what the view may name, every role override, and
    // in an app that can name a token outside its views (generated
    // bindings, D12) every token, or those its `exports` block lists;
    // and each synthetic token its rows write. The design server's
    // `propose` asks the same `Retention` (LLP 1121 stage 5).
    EACH (e, entries) {
        if (e->inherited)
            continue;
        struct u8_option code = theme_kind_code(e->kind);
        if (!code.some)
            continue;
        bool synthetic = false;
        EACH (s, self->synthetic)
            if (slice_equal(s->expr, e->name)) {
                synthetic = true;
                break;
            }
        if (synthetic || retention_keeps(self->retention, &folding->design, e->name, e->role, e->kind)) {
            // A colour that follows a dial can vary by the modes and
            // have one value at the dial's default.
            struct slice value = e->value;
            struct slice_list slices = e->slices;
            if (e->open.count) {
                bool one = true;
                for (uint32_t k = 1; k < e->open.count; k++)
                    one &= slice_equal(e->open.at[k], e->open.at[0]);
                value = e->open.at[0];
                if (one)
                    slices = (struct slice_list){};
                else
                    slices = e->open;
            }
            plan_builder_theme_token(&self->l->b, e->name, e->role.some ? e->role.value : (struct slice){},
                                     value, code.value, slices);
        }
    }
}

// bind.rs:463-466
struct slice_list lowering_stacks(struct lowering *self, struct theme_entry_list entries) {
    self->l->theme = theme_entry_list_clone(entries);
    return lower_lowerer_theme_stacks(self->l);
}

// bind.rs:467-469
struct lower_cx *lowering_cx(struct lowering *self) {
    return &self->l->cx;
}
