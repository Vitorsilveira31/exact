// forma/src/check.rs
#include "forma.h"

static const struct slice RESERVED_NAMES[] = {
    TEXT("none"),        TEXT("from"),         TEXT("in"),           TEXT("alpha"),
    TEXT("transparent"), TEXT("currentcolor"), TEXT("inherit"),      TEXT("initial"),
    TEXT("unset"),       TEXT("revert"),       TEXT("revert-layer"),
};

static size_t axes_saturating_mul(size_t a, size_t b);
static bool dial_color(const struct check_checker *self, struct slice text, struct fold_folded *out,
                       struct fold_error *error);
static bool declare_varies_under(const struct check_checker *self, const struct syntax_token *t);
static void declare_refuse(struct check_checker *self, const struct syntax_token *t, size_t i,
                           struct slice_slice_pair_option role);
static void declare_register(struct check_checker *self, const struct syntax_token *t, size_t i,
                             struct slice s);

// check.rs:472-489
bool check_checker_reserved(struct slice name) {
    EACH (keyword, LIST_AT(struct slice_list, RESERVED_NAMES)) {
        if (slice_equal_ignore_case(name, *keyword))
            return true;
    }
    return color_parse(name).some;
}

// `a * b`, or the largest size when that does not fit.
static size_t axes_saturating_mul(size_t a, size_t b) {
    if (b && a > SIZE_MAX / b)
        return SIZE_MAX;
    return a * b;
}

// check.rs:491-555
struct size_option check_checker_axes(struct check_checker *self) {
    const struct design *design = self->design;
    size_t tuples = 1;
    EACH (axis, design->axes) {
        size_t i = axis - design->axes.at;
        if (slice_in(axis->name.value, "scheme", "contrast", "color-scheme"))
            check_checker_at_slice(
                self, &axis->name, TEXT("forma-axis-host"),
                format("`{}` is the host's trait, not an app axis: a token varies by it through "
                       "`light-dark()` or a role",
                       axis->name.value));
        struct slice_size_map values = {};
        EACH (v, axis->values) {
            size_t j = v - axis->values.at;
            if (slice_size_map_has(values, *v))
                check_checker_at_slice(self, &axis->name, TEXT("forma-duplicate"),
                                       format("`{}` lists `{}` twice", axis->name.value, *v));
            slice_size_map_put(&values, *v, j);
        }
        if (slice_size_slice_size_map_pair_map_has(self->axes, axis->name.value))
            check_checker_at_slice(self, &axis->name, TEXT("forma-duplicate"),
                                   format("a second axis `{}`", axis->name.value));
        slice_size_slice_size_map_pair_map_put(&self->axes, axis->name.value,
                                               (struct size_slice_size_map_pair){i, values});
        tuples = axes_saturating_mul(tuples, axis->values.count);
        PUSH(&self->radix, axis->values.count);
    }
    if (tuples > MAX_TUPLES) {
        struct builder named = {};
        EACH (axis, design->axes) {
            if (axis != design->axes.at)
                put(&named, TEXT(" × "));
            put_format(&named, "{} ({})", axis->name.value, axis->values.count);
        }
        check_checker_at_slice(
            self, &design->axes.at[0].name, TEXT("forma-tuples"),
            format("the axes {} make {} tuples; a design has at most {}", built(&named), tuples, MAX_TUPLES));
        return (struct size_option){};
    }
    size_t stride = self->radix.count;
    size_t cells = tuples * stride;
    self->table =
        (struct size_list){(size_t *)allocate(cells * sizeof(size_t)), (uint32_t)cells, (uint32_t)cells};
    if (stride > 0) {
        for (size_t n = 0; n < tuples; n++) {
            size_t rem = n;
            size_t *row = self->table.at + n * stride;
            for (size_t i = stride; i-- > 0;) {
                size_t r = self->radix.at[i];
                row[i] = rem % r;
                rem /= r;
            }
        }
    }
    return (struct size_option){true, tuples};
}

// The names of a dial's default (check.rs:1126-1143): literals only. The other names of the trait keep
// their defaults, and a literal has no run-time dials.
static bool dial_literal_named(void *self, struct slice name, struct fold_named *out,
                               struct fold_error *error) {
    return check_literal_named(self, name, out, error);
}

static bool dial_literal_base(void *, struct slice) {
    return false;
}

static struct fold_runtime_dial_option dial_literal_runtime(void *, struct slice) {
    return (struct fold_runtime_dial_option){};
}

static struct fold_error dial_literal_runtime_use(void *, size_t, bool) {
    UNREACHABLE("only the checker's names have run-time dials");
}

// Folds a colour dial's text as a literal. The refusal is what `css::parse` or the fold gives.
static bool dial_color(const struct check_checker *self, struct slice text, struct fold_folded *out,
                       struct fold_error *error) {
    struct item_list items = {};
    struct slice why;
    if (!css_parse(text, &items, &why)) {
        *error = (struct fold_error){css_refusal_id(text, why), why};
        return false;
    }
    struct check_literal literal = {self->roles};
    struct fold_names names = {
        .self = &literal,
        .named = dial_literal_named,
        .base = dial_literal_base,
        .runtime = dial_literal_runtime,
        .runtime_use = dial_literal_runtime_use,
    };
    return fold_color(items, &names, out, error);
}

// check.rs:557-692
void check_checker_dials(struct check_checker *self) {
    const struct design *design = self->design;
    EACH (d, design->dials) {
        size_t i = d - design->dials.at;
        if (check_checker_reserved(d->name.value)) {
            slice_set_add(&self->refused_names, d->name.value);
            check_checker_at_slice(self, &d->name, TEXT("forma-name-reserved"),
                                   format("`{}` is a CSS word; name the dial otherwise", d->name.value));
            continue;
        }
        struct forma_diagnostic_option refusal = runtime_refusal(d);
        if (refusal.some) {
            slice_set_add(&self->refused_names, d->name.value);
            PUSH(&self->errors, refusal.value);
            continue;
        }
        struct dial_value value = {};
        if (slice_is(slice_trim(d->value.value), "inherit")) {
            value = (struct dial_value){.kind = DIAL_VALUE_INHERITED, .inherited = d->kind};
        } else if (d->kind == DIAL_KIND_COLOR) {
            struct fold_folded folded = {};
            struct fold_error error = {};
            if (!dial_color(self, d->value.value, &folded, &error)) {
                slice_set_add(&self->refused_names, d->name.value);
                check_checker_at_slice(self, &d->value, error.id, error.message);
                continue;
            }
            if (folded.kind == FOLD_FOLDED_HOST) {
                slice_set_add(&self->refused_names, d->name.value);
                check_checker_at_slice(self, &d->value, TEXT("forma-dial"),
                                       format("`{}` is the host's; a dial is a colour the design sets",
                                              fold_folded_css(&folded)));
                continue;
            }
            value = (struct dial_value){.kind = DIAL_VALUE_COLOR, .color = folded};
        } else {
            struct f64_option number = check_number(d->value.value, d->kind);
            if (!number.some) {
                const char *shape = d->kind == DIAL_KIND_NUMBER ? "a number" : "a length in px";
                slice_set_add(&self->refused_names, d->name.value);
                check_checker_at_slice(
                    self, &d->value, TEXT("forma-dial"),
                    format("`{}`: a {} dial's value is {}", d->value.value, dial_kind_name(d->kind), shape));
                continue;
            }
            if (d->kind == DIAL_KIND_NUMBER)
                value = (struct dial_value){.kind = DIAL_VALUE_NUMBER, .number = number.value};
            else
                value = (struct dial_value){.kind = DIAL_VALUE_LENGTH, .length = number.value};
        }
        bool measured = value.kind == DIAL_VALUE_NUMBER || value.kind == DIAL_VALUE_LENGTH;
        if (d->range.some && value.kind == DIAL_VALUE_COLOR) {
            slice_set_add(&self->refused_names, d->name.value);
            check_checker_at_slice(self, &d->name, TEXT("forma-dial-range"),
                                   TEXT("a colour dial has no range"));
            continue;
        }
        if (!d->range.some && measured) {
            slice_set_add(&self->refused_names, d->name.value);
            check_checker_at_slice(
                self, &d->name, TEXT("forma-dial-range"),
                format("a {} dial has a closed range: `in low..high`", dial_kind_name(d->kind)));
            continue;
        }
        if (d->range.some && measured) {
            double v = value.kind == DIAL_VALUE_NUMBER ? value.number : value.length;
            struct slice lo = d->range.value.first, hi = d->range.value.second;
            struct f64_option low = check_number(lo, d->kind);
            struct f64_option high = check_number(hi, d->kind);
            if (low.some && high.some && low.value <= high.value) {
                if (!(low.value <= v && v <= high.value)) {
                    slice_set_add(&self->refused_names, d->name.value);
                    check_checker_at_slice(
                        self, &d->value, TEXT("forma-dial-range"),
                        format("`{}` is outside `{}`'s range; a value out of range is refused, "
                               "not clamped",
                               d->value.value, d->name.value));
                    continue;
                }
            } else {
                slice_set_add(&self->refused_names, d->name.value);
                check_checker_at_slice(self, &d->name, TEXT("forma-dial-range"),
                                       format("`in {}..{}`: a range is two {}s, low first", lo, hi,
                                              d->kind == DIAL_KIND_NUMBER ? "number" : "px length"));
                continue;
            }
        }
        self->inherited = self->inherited || value.kind == DIAL_VALUE_INHERITED;
        bool duplicate = slice_size_dial_value_pair_map_has(self->dials, d->name.value);
        slice_size_dial_value_pair_map_put(&self->dials, d->name.value,
                                           (struct size_dial_value_pair){i, value});
        if (duplicate)
            check_checker_at_slice(self, &d->name, TEXT("forma-duplicate"),
                                   format("a second dial `{}`", d->name.value));
    }
}

// Whether a `when` of `t` conditions on an axis that varies under `scheme=dark`.
static bool declare_varies_under(const struct check_checker *self, const struct syntax_token *t) {
    EACH (w, t->whens) {
        EACH (cond, w->conds) {
            if (check_checker_under(self, cond->first))
                return true;
        }
    }
    return false;
}

// Refuses token `t`, the `i`th, and the names it answers to: its role's spellings, else its key.
static void declare_refuse(struct check_checker *self, const struct syntax_token *t, size_t i,
                           struct slice_slice_pair_option role) {
    self->refused.at[i] = true;
    if (role.some) {
        slice_set_add(&self->refused_names, role.value.second);
        slice_set_add(&self->refused_names, role.value.first);
    } else {
        slice_set_add(&self->refused_names, t->name.value);
    }
}

// Names token `t`, the `i`th, by `s`. A name that another token already has refuses both.
static void declare_register(struct check_checker *self, const struct syntax_token *t, size_t i,
                             struct slice s) {
    size_t *j = slice_size_map_get(self->names, s);
    if (!j) {
        slice_size_map_put(&self->names, s, i);
        return;
    }
    if (*j != i) {
        self->refused.at[i] = true;
        check_checker_at_slice(
            self, &t->name, TEXT("forma-duplicate"),
            format("`{}` is declared twice (line {})", t->name.value, self->design->tokens.at[*j].name.line));
    }
}

// check.rs:695-810
void check_checker_declare(struct check_checker *self) {
    const struct design *design = self->design;
    EACH (t, design->tokens) {
        size_t i = t - design->tokens.at;
        const struct slice key = t->name.value;
        struct slice_slice_pair_option role = {};
        struct slice_slice_pair_option found = check_checker_role_key(self, key);
        if (found.some)
            role = (struct slice_slice_pair_option){
                true, {slice_ascii_lower(found.value.first), slice_ascii_lower(found.value.second)}};
        if (!role.some && syntax_role_spelling(key).some) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-unknown-role"),
                                   format("`{}` names no role", key));
            continue;
        }
        if (!role.some && check_checker_reserved(key)) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-name-reserved"),
                                   format("`{}` is a CSS word; name the token otherwise", key));
            continue;
        }
        if (slice_size_dial_value_pair_map_has(self->dials, key)) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-duplicate"),
                                   format("`{}` is a dial's name", key));
            continue;
        }
        const struct slice kind = t->kind.some ? t->kind.value : TEXT("color");
        if (slice_in(kind, "length", "number", "box-shadow", "text-shadow") && role.some) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-kind"),
                                   format("`{}` overrides a colour role, so it is a colour", key));
            continue;
        }
        // A motion token is substituted at build: one value (D3).
        if (slice_in(kind, "duration", "easing") && t->whens.count) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-motion-axis"),
                                   TEXT("a duration or an easing is written into its `transition` or "
                                        "`animation` at build, so it has one "
                                        "value: no `when` (vary the row instead)"));
            continue;
        }
        if (slice_in(kind, "length", "number", "type", "family", "box-shadow", "text-shadow", "duration",
                     "easing")
            && declare_varies_under(self, t)) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-under-kind"),
                                   TEXT("only a colour may vary by an axis `under scheme=dark`: the kernel "
                                        "picks a length's slice without "
                                        "knowing the scheme"));
            continue;
        }
        // An icon under `theme` is the icons check's to refuse.
        if (slice_is(kind, "icon")) {
            declare_refuse(self, t, i, role);
            continue;
        }
        if (!slice_in(kind, "color", "length", "number", "box-shadow", "text-shadow", "duration", "easing",
                      "type", "family")) {
            declare_refuse(self, t, i, role);
            check_checker_at_slice(self, &t->name, TEXT("forma-syntax"), format("`{}` is not a kind", kind));
            continue;
        }
        if (role.some) {
            declare_register(self, t, i, role.value.second);
            declare_register(self, t, i, role.value.first);
        } else {
            declare_register(self, t, i, key);
        }
    }
}
