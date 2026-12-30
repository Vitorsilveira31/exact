// forma/src/check/runtime.rs
#include "../forma.h"

// `x as usize` for a whole number: a negative value gives 0 and a large one the greatest count.
static size_t usize_saturating(double x) {
    if (!(x > 0))
        return 0;
    if (x >= (double)SIZE_MAX)
        return SIZE_MAX;
    return (size_t)x;
}

static struct forma_diagnostic_option runtime_diagnostic(struct slice message, uint32_t line, uint32_t col) {
    return (struct forma_diagnostic_option){true, forma_diagnostic_new(RUNTIME_ID, message, line, col)};
}

// runtime.rs:25-34
struct steps_option steps_of(const struct dial *d) {
    if (!d->range.some)
        return (struct steps_option){};
    struct f64_option low = check_number(d->range.value.first, d->kind);
    struct f64_option high = check_number(d->range.value.second, d->kind);
    if (!low.some || !high.some)
        return (struct steps_option){};
    struct f64_option step = runtime_step(d);
    if (!step.some)
        return (struct steps_option){};
    struct f64_option whole = runtime_whole((high.value - low.value) / step.value);
    if (!whole.some)
        return (struct steps_option){};
    size_t count = usize_saturating(whole.value);
    return (struct steps_option){true, {low.value, step.value, count == SIZE_MAX ? count : count + 1}};
}

// runtime.rs:36-38
struct f64_list steps_iter(struct steps self) {
    struct f64_list out = {};
    for (size_t k = 0; k < self.count; k++)
        PUSH(&out, self.low + (double)k * self.step);
    return out;
}

// runtime.rs:44-59
struct running_dial_option dial_while_running(const struct dial *self) {
    if (!self->runtime || runtime_refusal(self).some)
        return (struct running_dial_option){};
    if (!self->range.some)
        return (struct running_dial_option){};
    struct f64_option initial = check_number(slice_trim(self->value.value), self->kind);
    struct f64_option low = check_number(self->range.value.first, self->kind);
    struct f64_option high = check_number(self->range.value.second, self->kind);
    if (!initial.some || !low.some || !high.some)
        return (struct running_dial_option){};
    if (!(low.value <= initial.value && initial.value <= high.value))
        return (struct running_dial_option){};
    struct f64_option step = runtime_step(self);
    if (!step.some)
        return (struct running_dial_option){};
    return (struct running_dial_option){true, {initial.value, low.value, high.value, step.value}};
}

// runtime.rs:75-78
struct f64_option runtime_step(const struct dial *d) {
    EACH (meta, d->meta) {
        if (slice_is(meta->first, "step"))
            return check_number(meta->second, DIAL_KIND_NUMBER);
    }
    return (struct f64_option){};
}

// runtime.rs:81-84
struct f64_option runtime_whole(double steps) {
    double n = round(steps);
    if (fabs(steps - n) <= 1e-9 * fmax(n, 1.0))
        return (struct f64_option){true, n};
    return (struct f64_option){};
}

// runtime.rs:87-142
struct forma_diagnostic_option runtime_refusal(const struct dial *d) {
    struct slice name = d->name.value;
    struct slice value = slice_trim(d->value.value);
    uint32_t line = d->name.line;
    uint32_t col = d->name.col;
    if (!d->runtime) {
        if (!d->persist)
            return (struct forma_diagnostic_option){};
        return runtime_diagnostic(
            format("`{}` has `persist` without `runtime`: only a dial that changes while the "
                   "app runs has a value to keep",
                   name),
            line, col);
    }
    if (d->kind != DIAL_KIND_NUMBER)
        return runtime_diagnostic(format("`{}` is a {}: only a `number` dial can change while the app runs",
                                         name, dial_kind_name(d->kind)),
                                  line, col);
    struct slice_option written = {};
    EACH (meta, d->meta) {
        if (slice_is(meta->first, "step")) {
            written = (struct slice_option){true, meta->second};
            break;
        }
    }
    if (!d->range.some || !written.some) {
        struct slice range = TEXT("0..360");
        if (d->range.some)
            range = format("{}..{}", d->range.value.first, d->range.value.second);
        return runtime_diagnostic(
            format("`{}` changes while the app runs, so its line needs a range and a step: "
                   "`{}: number = {}  in {}  step={}  runtime`",
                   name, name, value, range, written.some ? written.value : TEXT("1")),
            line, col);
    }
    struct f64_option step_value = runtime_step(d);
    if (!step_value.some || !(step_value.value > 0.0))
        return runtime_diagnostic(
            format("`step={}`: the step of `{}`, which changes while the app runs, is a "
                   "number above 0",
                   written.value, name),
            line, col);
    double step = step_value.value;
    // A range or a default that is no number, or outside, is refused as any dial's.
    struct slice low = d->range.value.first;
    struct slice high = d->range.value.second;
    struct f64_option lo = check_number(low, d->kind);
    struct f64_option hi = check_number(high, d->kind);
    if (!lo.some || !hi.some)
        return (struct forma_diagnostic_option){};
    if (lo.value > hi.value)
        return (struct forma_diagnostic_option){};
    struct f64_option steps = runtime_whole((hi.value - lo.value) / step);
    if (!steps.some)
        return runtime_diagnostic(
            format("`in {}..{}` does not end on a step of `{}`, which changes while the app "
                   "runs: from {}, each step adds {}",
                   low, high, name, low, written.value),
            line, col);
    if (steps.value >= (double)RUNTIME_MAX_VALUES)
        return runtime_diagnostic(
            format("`{}` has {} values: a dial that changes while the app runs has at most "
                   "{}, so that the check looks at each; use a larger step",
                   name, js(steps.value + 1.0), RUNTIME_MAX_VALUES),
            line, col);
    struct f64_option v = check_number(value, d->kind);
    bool on_step = false;
    if (v.some)
        on_step =
            !(lo.value <= v.value && v.value <= hi.value) || runtime_whole((v.value - lo.value) / step).some;
    else
        on_step = !slice_is(value, "inherit");
    if (on_step)
        return (struct forma_diagnostic_option){};
    return runtime_diagnostic(format("`{}`'s default `{}` is not on a step: from {}, each step adds {}", name,
                                     value, low, written.value),
                              line, col);
}

// runtime.rs:145-147
struct slice runtime_two(struct slice token, struct slice a, struct slice b) {
    return format(
        "`{}` reads `{}` and `{}`. A token, and a token with its `pair`, can follow one run-time dial", token,
        a, b);
}

// runtime.rs:151-165
struct fold_runtime_dial_option check_checker_runtime_dial(struct check_checker *self, struct slice name) {
    if (!self->runtime || slice_size_map_has(self->names, name))
        return (struct fold_runtime_dial_option){};
    struct size_dial_value_pair *dial = slice_size_dial_value_pair_map_get(self->dials, name);
    if (!dial || dial->second.kind != DIAL_VALUE_NUMBER)
        return (struct fold_runtime_dial_option){};
    if (!self->design->dials.at[dial->first].runtime)
        return (struct fold_runtime_dial_option){};
    const size_t *i = LAST(self->stack);
    if (i)
        size_set_add(&self->reads.at[*i], dial->first);
    return (struct fold_runtime_dial_option){true, {dial->first, dial->second.number}};
}

// The first run-time dial other than `dial` that the token `token` reads, its own reads first and then the
// reads of the tokens it names, tuple by tuple.
static bool runtime_use_other(const struct check_checker *self, size_t token, size_t dial, size_t *out) {
    EACH (read, self->reads.at[token]) {
        if (*read != dial && self->design->dials.at[*read].runtime) {
            *out = *read;
            return true;
        }
    }
    EACH (j, self->refs.at[token]) {
        for (size_t t = 0; t < self->tuples; t++) {
            const struct forma_measure_value_option_option *cell = &self->memo.at[*j * self->tuples + t];
            if (!cell->some || !cell->value.some)
                continue;
            const struct fold_folded *colour = forma_measure_value_color(&cell->value.value);
            if (!colour)
                continue;
            struct size_list follows = fold_folded_follows(colour);
            EACH (follow, follows) {
                if (*follow != dial && self->design->dials.at[*follow].runtime) {
                    *out = *follow;
                    return true;
                }
            }
        }
    }
    return false;
}

// runtime.rs:169-197
struct fold_error check_checker_runtime_use(const struct check_checker *self, size_t dial, bool mixed) {
    const size_t *top = LAST(self->stack);
    enum measure_kind kind = MEASURE_KIND_COLOR;
    struct slice reader = {};
    if (top) {
        kind = self->kinds.at[*top];
        reader = self->design->tokens.at[*top].name.value;
    }
    size_t other = 0;
    bool has_other = top && runtime_use_other(self, *top, dial, &other);
    struct slice hue = self->design->dials.at[dial].name.value;
    struct slice message = {};
    if (kind != MEASURE_KIND_COLOR) {
        message = format("`{}` reads `{}`, which changes while the app runs. Only a colour can follow it",
                         reader, hue);
    } else if (has_other) {
        size_t low = dial < other ? dial : other;
        size_t high = dial < other ? other : dial;
        message = runtime_two(reader, self->design->dials.at[low].name.value,
                              self->design->dials.at[high].name.value);
    } else if (mixed) {
        message =
            format("`{}` mixes `{}` in with `color-mix()`, which cannot follow a dial that changes while the "
                   "app runs yet. Write `oklch(L C {})`",
                   reader, hue, hue);
    } else {
        message = format(
            "`{}` uses `{}` in a form that the hosts do not compute. Write `oklch(L C {})`, with "
            "`calc(c0 + c1 * pow(max(0, cos(({} - peak) * 1deg)), n))` for a chroma that depends on it",
            reader, hue, hue, hue);
    }
    return (struct fold_error){RUNTIME_ID, message};
}

// runtime.rs:200-204
void check_checker_follow(struct check_checker *self, size_t i, const struct forma_measure_value *value) {
    const struct fold_folded *colour = forma_measure_value_color(value);
    if (!self->runtime || !colour)
        return;
    struct size_list follows = fold_folded_follows(colour);
    EACH (follow, follows)
        size_set_add(&self->follows.at[i], *follow);
}

// runtime.rs:207-224
void check_checker_followed(struct check_checker *self, size_t i, struct slice_option role) {
    const struct syntax_at_slice *token = &self->design->tokens.at[i].name;
    struct size_set follows = self->follows.at[i];
    if (follows.count && role.some) {
        struct slice hue = self->design->dials.at[follows.at[0]].name.value;
        struct slice message =
            format("`{}` replaces a colour role and cannot follow `{}` yet. Give the colour a name "
                   "of its own, such as `accent.fill`",
                   token->value, hue);
        check_checker_at_slice(self, token, RUNTIME_ID, message);
    } else if (follows.count >= 2 && !role.some) {
        struct slice a = self->design->dials.at[follows.at[0]].name.value;
        struct slice b = self->design->dials.at[follows.at[1]].name.value;
        check_checker_at_slice(self, token, RUNTIME_ID, runtime_two(token->value, a, b));
    }
}

// runtime.rs:227-245
void check_checker_paired(struct check_checker *self, struct size_forma_check_checked_pair_list tokens) {
    if (!self->runtime)
        return;
    // A later token of the same name replaces an earlier one, as a `HashMap` collected from the list does.
    struct slice_size_map index = {};
    EACH (pair, tokens)
        slice_size_map_put(&index, pair->second.name, pair->first);
    EACH (pair, tokens) {
        size_t i = pair->first;
        const struct forma_check_checked *t = &pair->second;
        EACH (name, t->pairs) {
            const size_t *under = slice_size_map_get(index, *name);
            if (!under)
                continue;
            const size_t *own = FIRST(self->follows.at[i]);
            const size_t *below = FIRST(self->follows.at[*under]);
            if (own && below && *own != *below) {
                size_t a = *own < *below ? *own : *below;
                size_t b = *own < *below ? *below : *own;
                struct slice message = runtime_two(t->name, self->design->dials.at[a].name.value,
                                                   self->design->dials.at[b].name.value);
                check_checker_at_slice(self, &self->design->tokens.at[i].name, RUNTIME_ID, message);
            }
        }
    }
}
