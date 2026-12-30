// forma/src/check.rs
#include "forma.h"

static enum measure_kind check_checker_inferred_kind(const struct check_checker *self, size_t i,
                                                     struct bound_walk *walk);
static enum measure_kind check_checker_named_kind(const struct check_checker *self, struct slice name,
                                                  size_t i, struct bound_walk *walk);

// The items of each argument of a function, one after the other.
static struct item_ref_list check_flatten_args(struct item_list_list args) {
    struct item_ref_list items = {};
    EACH (arg, args)
        EACH (item, *arg)
            PUSH(&items, item);
    return items;
}

// What a `shadow::looks` probe asks of a name: its kind is a length.
struct kind_probe {
    const struct check_checker *self;
    size_t i;
    struct bound_walk *walk;
};

static bool kind_probe_length(void *context, struct slice name) {
    struct kind_probe *probe = context;
    return check_checker_named_kind(probe->self, name, probe->i, probe->walk) == MEASURE_KIND_LENGTH;
}

// Whether a single identifier of a value is read as a name (a declared token's or dial's, or not a named length
// or a keyword), rather than as a keyword.
static bool ident_is_name(const struct check_checker *self, struct slice ident, size_t i) {
    const size_t *named = slice_size_map_get(self->names, ident);
    return (named && *named != i) || slice_size_dial_value_pair_map_has(self->dials, ident)
           || (!self->named_length(self->named_length_context, ident) && !motion_keyword(ident).some);
}

// Whether a `when` is left out: one that names an `under` axis when `base`, or one a tuple does not hold.
static bool select_skipped(const struct check_checker *self, const struct when *w, size_t tuple, bool base) {
    bool under_any = false, all_hold = true;
    EACH (cond, w->conds) {
        under_any |= check_checker_under(self, cond->first);
        all_hold &= check_checker_holds_at(self, *cond, tuple);
    }
    return (base && under_any) || !all_hold;
}

// check.rs:814-883
struct size_option check_checker_kinds(struct check_checker *self) {
    const struct design *design = self->design;
    size_t n = design->tokens.count;
    struct bound_walk walk = {
        .on = {allocate(n * sizeof(bool)), (uint32_t)n, (uint32_t)n},
        .known = {allocate(n * sizeof(struct measure_kind_option)), (uint32_t)n, (uint32_t)n},
    };
    for (size_t i = 0; i < n; i++) {
        self->kinds.at[i] = check_checker_kind_of(self, i, &walk);
        if (walk.deep.some)
            return walk.deep;
        const struct syntax_token *t = &design->tokens.at[i];
        bool motion = self->kinds.at[i] == MEASURE_KIND_DURATION || self->kinds.at[i] == MEASURE_KIND_EASING;
        if (!self->refused.at[i] && motion && t->whens.count) {
            self->refused.at[i] = true;
            check_checker_at_slice(
                self, &t->name, TEXT("forma-motion-axis"),
                TEXT("a duration or an easing is written into its `transition` or `animation` at "
                     "build, so it has one value: no `when` (vary the row instead)"));
            continue;
        }
        // A row reads a dotted word as the token wherever it stands: no
        // CSS property, keyframes name or easing keyword has a dot.
        if (!self->refused.at[i] && motion && !slice_contains(t->name.value, TEXT("."))) {
            self->refused.at[i] = true;
            struct slice name = t->name.value;
            struct slice group =
                self->kinds.at[i] == MEASURE_KIND_DURATION ? TEXT("duration") : TEXT("easing");
            check_checker_at_slice(
                self, &t->name, TEXT("forma-motion-name"),
                format(
                    "`{}`: a duration's or an easing's name is dotted (`{}.{}`), so a `transition` or "
                    "`animation` reads it as the token wherever it stands, never as a property, a keyframes "
                    "name or a keyword",
                    name, group, name));
            continue;
        }
        // A shadow's kind is written: two rows read alike values.
        struct kind_probe probe = {self, i, &walk};
        if (!self->refused.at[i] && self->kinds.at[i] == MEASURE_KIND_COLOR && !t->kind.some
            && shadow_looks(t->value.value, kind_probe_length, &probe, self->named_length,
                            self->named_length_context)) {
            self->refused.at[i] = true;
            check_checker_at_slice(
                self, &t->name, TEXT("forma-kind"),
                format("`{}` reads as a shadow: write its kind, `{}: box-shadow` or `{}: text-shadow`",
                       t->name.value, t->name.value, t->name.value));
            continue;
        }
        // A role override is a colour, written or inferred.
        if (!self->refused.at[i] && self->kinds.at[i] != MEASURE_KIND_COLOR
            && check_checker_role_key(self, t->name.value).some) {
            self->refused.at[i] = true;
            check_checker_at_slice(self, &t->name, TEXT("forma-kind"),
                                   format("`{}` overrides a colour role, so it is a colour", t->name.value));
        }
    }
    return walk.deep;
}

// check.rs:891-911
enum measure_kind check_checker_kind_of(const struct check_checker *self, size_t i, struct bound_walk *walk) {
    const struct syntax_token *t = &self->design->tokens.at[i];
    if (t->kind.some) {
        struct measure_kind_option kind = measure_kind_parse(t->kind.value);
        if (kind.some)
            return kind.value;
    }
    if (walk->known.at[i].some)
        return walk->known.at[i].value;
    if (walk->on.at[i])
        return MEASURE_KIND_COLOR;
    if (!bound_walk_enter(walk, i))
        return MEASURE_KIND_COLOR;
    walk->on.at[i] = true;
    enum measure_kind kind = check_checker_inferred_kind(self, i, walk);
    walk->depth -= 1;
    walk->on.at[i] = false;
    walk->known.at[i] = (struct measure_kind_option){true, kind};
    return kind;
}

// check.rs:914-946
// `Checker::kind_of` for a token whose kind is not written.
static enum measure_kind check_checker_inferred_kind(const struct check_checker *self, size_t i,
                                                     struct bound_walk *walk) {
    const struct syntax_token *t = &self->design->tokens.at[i];
    struct measure_kind_option typeface =
        typeface_inferred(t->value.value, self->named_length, self->named_length_context);
    if (typeface.some)
        return typeface.value;
    struct item_list items = {};
    struct slice error = {};
    if (!css_parse(t->value.value, &items, &error))
        return MEASURE_KIND_COLOR;
    // A function over numbers is a number, over a length a length:
    // a dimension, or a name of a length token or dial.
    struct measure_kind_option kind = {};
    if (items.count == 1 && items.at[0].kind == ITEM_FUNC
        && slice_in(items.at[0].func.name, "calc", "min", "max", "clamp")) {
        bool length = check_checker_measures(self, check_flatten_args(items.at[0].func.args), i, walk);
        kind = (struct measure_kind_option){true, length ? MEASURE_KIND_LENGTH : MEASURE_KIND_NUMBER};
    } else if (items.count == 1 && items.at[0].kind == ITEM_IDENT
               && ident_is_name(self, items.at[0].ident, i)) {
        // A declared token's or dial's name wins over a keyword's
        // spelling (an easing keyword, a named length).
        kind = (struct measure_kind_option){true, check_checker_named_kind(self, items.at[0].ident, i, walk)};
    } else {
        kind = measure_inferred(items, self->named_length, self->named_length_context);
        if (!kind.some)
            kind = motion_inferred(items);
    }
    return kind.some ? kind.value : MEASURE_KIND_COLOR;
}

// check.rs:950-960
// The kind of what `name` names: a token's (followed), a dial's; a colour otherwise.
static enum measure_kind check_checker_named_kind(const struct check_checker *self, struct slice name,
                                                  size_t i, struct bound_walk *walk) {
    const size_t *j = slice_size_map_get(self->names, name);
    if (j && *j != i)
        return check_checker_kind_of(self, *j, walk);
    const struct size_dial_value_pair *dial = slice_size_dial_value_pair_map_get(self->dials, name);
    if (dial && dial->second.kind == DIAL_VALUE_NUMBER)
        return MEASURE_KIND_NUMBER;
    if (dial && dial->second.kind == DIAL_VALUE_LENGTH)
        return MEASURE_KIND_LENGTH;
    if (dial && dial->second.kind == DIAL_VALUE_INHERITED)
        return measure_kind_parse(dial_kind_name(dial->second.inherited)).value;
    return MEASURE_KIND_COLOR;
}

// check.rs:965-992
bool check_checker_measures(const struct check_checker *self, struct item_ref_list items, size_t i,
                            struct bound_walk *walk) {
    EACH (it, items) {
        const struct item *item = *it;
        bool length = false;
        switch (item->kind) {
        case ITEM_DIM:
            length = true;
            break;
        case ITEM_IDENT:
            length = self->named_length(self->named_length_context, item->ident)
                     || check_checker_named_kind(self, item->ident, i, walk) == MEASURE_KIND_LENGTH;
            break;
        case ITEM_FUNC:
            if (!bound_walk_enter(walk, i))
                return false;
            length = check_checker_measures(self, check_flatten_args(item->func.args), i, walk);
            walk->depth -= 1;
            break;
        default:
            break;
        }
        if (length)
            return true;
    }
    return false;
}

// check.rs:995-1022
void check_checker_whens(struct check_checker *self, const struct syntax_token *t) {
    EACH (w, t->whens) {
        struct slice_set seen = {};
        EACH (cond, w->conds) {
            struct syntax_at_unit at = {w->line, w->col};
            const struct size_slice_size_map_pair *axis =
                slice_size_slice_size_map_pair_map_get(self->axes, cond->first);
            if (!axis) {
                check_checker_at_unit(self, &at, TEXT("forma-unknown-axis"),
                                      format("`{}` is no declared axis", cond->first));
            } else if (!slice_size_map_has(axis->second, cond->second)) {
                check_checker_at_unit(self, &at, TEXT("forma-unknown-axis"),
                                      format("`{}` is not a value of `{}`", cond->second, cond->first));
            } else if (!slice_set_add(&seen, cond->first)) {
                check_checker_at_unit(self, &at, TEXT("forma-syntax"),
                                      format("`{}` twice in one `when`", cond->first));
            }
        }
    }
}

// check.rs:1025-1028
struct size_list check_checker_digits(const struct check_checker *self, size_t tuple) {
    return SUBLIST(self->table, tuple * self->radix.count, (tuple + 1) * self->radix.count);
}

// check.rs:1030-1035
bool check_checker_holds_at(const struct check_checker *self, struct slice_slice_pair cond, size_t tuple) {
    struct size_list digits = check_checker_digits(self, tuple);
    const struct size_slice_size_map_pair *axis =
        slice_size_slice_size_map_pair_map_get(self->axes, cond.first);
    if (!axis)
        return false;
    size_t *value = slice_size_map_get(axis->second, cond.second);
    return value && *value == digits.at[axis->first];
}

// check.rs:1037-1041
bool check_checker_under(const struct check_checker *self, struct slice axis) {
    const struct size_slice_size_map_pair *found = slice_size_slice_size_map_pair_map_get(self->axes, axis);
    return found && self->design->axes.at[found->first].under_dark;
}

// check.rs:1046-1094
struct size_option check_checker_select(struct check_checker *self, const struct syntax_token *t,
                                        size_t tuple, bool base) {
    if (!t->whens.count)
        return (struct size_option){};
    bool found = false, ambiguous = false;
    size_t first = 0, most = 0;
    for (uint32_t i = 0; i < t->whens.count; i++) {
        const struct when *w = &t->whens.at[i];
        if (select_skipped(self, w, tuple, base))
            continue;
        size_t len = w->conds.count;
        if (!found) {
            found = true;
            first = i;
            most = len;
        } else if (len > most) {
            first = i;
            most = len;
            ambiguous = false;
        } else if (len == most) {
            ambiguous = true;
        }
    }
    if (!found)
        return (struct size_option){};
    if (ambiguous) {
        for (uint32_t j = (uint32_t)first + 1; j < t->whens.count; j++) {
            const struct when *w = &t->whens.at[j];
            if (w->conds.count != most || select_skipped(self, w, tuple, base))
                continue;
            struct syntax_at_unit at = {w->line, w->col};
            check_checker_at_unit(self, &at, TEXT("forma-when-ambiguous"),
                                  format("this `when` and the one on line {} both hold and name as many axes",
                                         t->whens.at[first].line));
        }
    }
    return (struct size_option){true, first};
}

// check.rs:1097-1103
bool check_scheme_differs(struct forma_measure_value_list values) {
    EACH (v, values) {
        const struct fold_folded *color = forma_measure_value_color(v);
        if (!color)
            continue;
        switch (color->kind) {
        case FOLD_FOLDED_ONE:
            break;
        case FOLD_FOLDED_PAIR:
            if (!check_same(color->pair.first, color->pair.second))
                return true;
            break;
        case FOLD_FOLDED_HOST:
            return true;
        }
    }
    return false;
}

// check.rs:1106-1114
// The same colour, whatever its form: `#ffffff` is `color(srgb 1 1 1)`.
bool check_same(struct half a, struct half b) {
    // One that follows a dial is another's equal only as the same formula.
    if (a.kind == HALF_DIAL || b.kind == HALF_DIAL)
        return half_equal(&a, &b);
    struct wide wa = half_wide(a), wb = half_wide(b);
    struct f64_x3 x = wide_linear_srgb(&wa), y = wide_linear_srgb(&wb);
    if (!(fabs(wa.alpha - wb.alpha) < 1e-9))
        return false;
    for (int k = 0; k < 3; k++) {
        if (!(fabs(x.at[k] - y.at[k]) < 1e-9))
            return false;
    }
    return true;
}

// check.rs:1117-1124
// `1.5` for a number dial, `12px` for a length one (`0` too), in px.
struct f64_option check_number(struct slice text, enum dial_kind kind) {
    struct item_list items = {};
    struct slice error = {};
    if (!css_parse(text, &items, &error) || items.count != 1)
        return (struct f64_option){};
    const struct item *item = &items.at[0];
    if (kind == DIAL_KIND_NUMBER && item->kind == ITEM_NUMBER)
        return (struct f64_option){true, item->number};
    if (kind == DIAL_KIND_LENGTH && item->kind == ITEM_DIM && slice_is(item->dim.unit, "px"))
        return (struct f64_option){true, item->dim.value};
    if (kind == DIAL_KIND_LENGTH && item->kind == ITEM_NUMBER && item->number == 0.0)
        return (struct f64_option){true, 0.0};
    return (struct f64_option){};
}

// check.rs:1132-1143
bool check_literal_named(struct check_literal *self, struct slice name, struct fold_named *out,
                         struct fold_error *error) {
    if (color_parse(name).some) {
        *out = (struct fold_named){.kind = FOLD_NAMED_UNKNOWN};
        return true;
    }
    struct slice_slice_pair_option row = check_lookup_slice_slice_pair(self->roles, TEXT(""), name);
    if (row.some) {
        *out = (struct fold_named){.kind = FOLD_NAMED_ROLE, .role = row.value.second};
        return true;
    }
    *error = (struct fold_error){TEXT("forma-dial"), format("`{}`: a dial's value is a literal", name)};
    return false;
}
