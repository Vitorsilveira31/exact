// forma/src/check/fold_tokens.rs
#include "../forma.h"

LIST(deeper_list, struct deeper);

// `.map(Value::Color)` of a folded colour.
static struct forma_measure_value_option color_value(struct fold_folded_option folded) {
    if (!folded.some)
        return (struct forma_measure_value_option){};
    return (struct forma_measure_value_option){true,
                                               {.kind = FORMA_MEASURE_VALUE_COLOR, .color = folded.value}};
}

// Whether a `when` of token `t` names an axis `under`.
static bool when_under(const struct check_checker *self, const struct syntax_token *t, size_t w) {
    EACH (c, t->whens.at[w].conds) {
        if (check_checker_under(self, c->first))
            return true;
    }
    return false;
}

// The first tuple in which every condition holds, or 0.
static size_t first_tuple_where(const struct check_checker *self, struct slice_slice_pair_list conds,
                                size_t tuples) {
    for (size_t n = 0; n < tuples; n++) {
        bool all = true;
        EACH (c, conds) {
            if (!check_checker_holds_at(self, *c, n)) {
                all = false;
                break;
            }
        }
        if (all)
            return n;
    }
    return 0;
}

// Token `i`'s value for `tuple`, folded once; refusals reported.
// fold_tokens.rs:6-52
struct forma_measure_value_option check_checker_value(struct check_checker *self, size_t i, size_t tuple) {
    // One level for each token entered, held until the fold ends.
    struct deeper_list levels = {};
    struct forma_measure_value_option folded = {};
    for (;;) {
        const struct forma_measure_value_option_option *memo = &self->memo.at[i * self->tuples + tuple];
        if (memo->some) {
            folded = forma_measure_value_option_clone(memo->value);
            break;
        }
        struct deeper_option level = check_checker_enter(self, i, tuple);
        if (!level.some)
            break;
        PUSH(&levels, level.value);
        const struct syntax_token *t = &self->design->tokens.at[i];
        struct size_option chosen = check_checker_select(self, t, tuple, false);
        size_option_set_add(&self->selected.at[i], chosen);
        if (self->traced)
            size_size_pair_size_option_x2_map_put(&self->selected_by_tuple, (struct size_size_pair){i, tuple},
                                                  (struct size_option_x2){{chosen, chosen}});
        const struct syntax_at_slice *value;
        if (chosen.some && when_under(self, t, chosen.value)) {
            struct size_option base = check_checker_select(self, t, tuple, true);
            size_option_set_add(&self->selected.at[i], base);
            if (self->traced)
                size_size_pair_size_option_x2_map_put(&self->selected_by_tuple,
                                                      (struct size_size_pair){i, tuple},
                                                      (struct size_option_x2){{base, chosen}});
            folded = color_value(check_checker_under_value(self, i, tuple, chosen.value, base));
            break;
        }
        value = chosen.some ? &t->whens.at[chosen.value].value : &t->value;
        struct size_option next = check_checker_alias(self, i, value->value);
        if (!next.some) {
            folded = check_checker_fold_kind(self, tuple, value, self->kinds.at[i]);
            break;
        }
        check_checker_note_token(self, next.value);
        i = next.value;
    }
    // Each alias costs one level just as a computed reference does, without
    // holding a Rust call frame for every name. They all share the same value.
    EACH (level, levels) {
        if (folded.some)
            check_checker_note_bases(self, &folded.value);
        size_t token = *POP(&self->stack);
        POP(&self->at);
        self->memo.at[token * self->tuples + tuple] =
            (struct forma_measure_value_option_option){true, forma_measure_value_option_clone(folded)};
        deeper_drop(level);
    }
    return folded;
}

// fold_tokens.rs:54-64
struct size_option check_checker_alias(const struct check_checker *self, size_t i, struct slice value) {
    size_t *found = slice_size_map_get(self->names, value);
    if (!found)
        return (struct size_option){};
    size_t j = *found;
    enum measure_kind kind = self->kinds.at[i];
    if (!(kind == MEASURE_KIND_COLOR || kind == MEASURE_KIND_LENGTH || kind == MEASURE_KIND_NUMBER)
        || self->kinds.at[j] != kind
        || (kind == MEASURE_KIND_LENGTH && self->named_length(self->named_length_context, value)))
        return (struct size_option){};
    if (!css_is_single_ident(value))
        return (struct size_option){};
    return (struct size_option){true, j};
}

// fold_tokens.rs:66-95
struct deeper_option check_checker_enter(struct check_checker *self, size_t i, size_t tuple) {
    const struct design *design = self->design;
    const struct syntax_token *t = &design->tokens.at[i];
    size_t start = 0;
    while (start < self->stack.count && self->stack.at[start] != i)
        start++;
    if (start < self->stack.count) {
        struct slice_list chain = {};
        for (size_t s = start; s < self->stack.count; s++)
            PUSH(&chain, design->tokens.at[self->stack.at[s]].name.value);
        PUSH(&chain, t->name.value);
        // (a long one said by its ends: its words stay short)
        if (chain.count > 12) {
            REMOVE(&chain, 6, chain.count - 12);
            INSERT(&chain, 6, TEXT("…"));
        }
        check_checker_at_slice(self, &t->name, TEXT("forma-cycle"),
                               format("a cycle: {}", slice_join(chain, TEXT(" → "))));
        return (struct deeper_option){};
    }
    struct deeper_option level = bound_deeper();
    if (!level.some) {
        struct slice_slice_pair too_deep = bound_too_deep();
        check_checker_at_slice(self, &t->name, too_deep.first, too_deep.second);
        self->memo.at[i * self->tuples + tuple] = (struct forma_measure_value_option_option){true, {}};
        return (struct deeper_option){};
    }
    PUSH(&self->stack, i);
    PUSH(&self->at, self->traced ? (struct size_option){true, tuple} : (struct size_option){});
    return level;
}

// A value no tuple selects is still checked (folded at the first).
// fold_tokens.rs:98-133
void check_checker_unselected(struct check_checker *self, size_t i) {
    const struct syntax_token *t = &self->design->tokens.at[i];
    if (t->whens.count == 0 && size_option_set_has(self->selected.at[i], (struct size_option){}))
        return;
    size_t tuples = self->tuples;
    for (size_t k = 0; k <= t->whens.count; k++) {
        struct size_option which = k ? (struct size_option){true, k - 1} : (struct size_option){};
        if (size_option_set_has(self->selected.at[i], which))
            continue;
        // In a tuple where its conditions hold, so a hidden `when` is
        // checked against the value it would keep there.
        struct slice_slice_pair_list conds =
            which.some ? t->whens.at[which.value].conds : (struct slice_slice_pair_list){};
        size_t tuple = first_tuple_where(self, conds, tuples);
        PUSH(&self->stack, i);
        PUSH(&self->at, (struct size_option){});
        // A hidden `when` on an axis `under scheme=dark` is checked
        // as one: its light side against the value it would keep.
        struct forma_measure_value_option folded = {};
        if (which.some && when_under(self, t, which.value)) {
            struct size_option base = check_checker_select(self, t, tuple, true);
            folded = color_value(check_checker_under_value(self, i, tuple, which.value, base));
        } else if (which.some) {
            folded = check_checker_fold_kind(self, tuple, &t->whens.at[which.value].value, self->kinds.at[i]);
        } else {
            folded = check_checker_fold_kind(self, tuple, &t->value, self->kinds.at[i]);
        }
        if (folded.some) {
            check_checker_note_bases(self, &folded.value);
            check_checker_follow(self, i, &folded.value);
        }
        POP(&self->stack);
        POP(&self->at);
    }
}

// The dial values another probe of `value` tries: the colours, or numbers and lengths across the range.
static void push_across(struct dial_value_list *out, enum dial_value_kind kind, double lo, double hi) {
    static const double FRACTIONS[] = {0.0, 0.13, 0.29, 0.5, 0.71, 0.87, 1.0};
    for (size_t k = 0; k < sizeof FRACTIONS / sizeof *FRACTIONS; k++) {
        struct dial_value v = {.kind = kind};
        if (kind == DIAL_VALUE_NUMBER)
            v.number = lo + (hi - lo) * FRACTIONS[k];
        else
            v.length = lo + (hi - lo) * FRACTIONS[k];
        PUSH(out, v);
    }
}

static struct dial_value dial_colour(uint8_t r, uint8_t g, uint8_t b, double a) {
    return (struct dial_value){
        .kind = DIAL_VALUE_COLOR,
        .color = {.kind = FOLD_FOLDED_ONE, .one = half_legacy((struct rgba8){r, g, b, a})}};
}

static struct dial_value dial_oklch(void) {
    struct wide oklch = {.space = SPACE_OKLCH, .c = {.at = {0.7, 0.15, 140.0}}, .alpha = 0.8};
    return (struct dial_value){.kind = DIAL_VALUE_COLOR,
                               .color = {.kind = FOLD_FOLDED_ONE, .one = {.kind = HALF_WIDE, .wide = oklch}}};
}

static struct dial_value_list dial_probes(const struct dial_value *value, struct f64_f64_pair_option range) {
    struct dial_value_list others = {};
    switch (value->kind) {
    case DIAL_VALUE_INHERITED:
        switch (value->inherited) {
        case DIAL_KIND_COLOR:
            PUSH(&others, dial_colour(51, 102, 153, 1.0));
            break;
        case DIAL_KIND_LENGTH:
            PUSH(&others, ((struct dial_value){.kind = DIAL_VALUE_LENGTH,
                                               .length = range.some ? range.value.first : 1.0}));
            break;
        case DIAL_KIND_NUMBER:
            PUSH(&others, ((struct dial_value){.kind = DIAL_VALUE_NUMBER,
                                               .number = range.some ? range.value.first : 1.0}));
            break;
        }
        break;
    case DIAL_VALUE_COLOR:
        PUSH(&others, dial_colour(0, 0, 0, 1.0));
        PUSH(&others, dial_colour(255, 255, 255, 1.0));
        PUSH(&others, dial_colour(51, 102, 153, 0.5));
        PUSH(&others, dial_colour(200, 30, 90, 0.0));
        PUSH(&others, dial_oklch());
        break;
    case DIAL_VALUE_NUMBER:
        if (range.some)
            push_across(&others, DIAL_VALUE_NUMBER, range.value.first, range.value.second);
        break;
    case DIAL_VALUE_LENGTH:
        if (range.some)
            push_across(&others, DIAL_VALUE_LENGTH, range.value.first, range.value.second);
        break;
    }
    return others;
}

// Which dials move which tokens (D4's completeness, the IR's per-token
// list): each dial set to other values, every token refolded, and a
// token that changes is moved by it. A dial read only where nothing
// shows (a discarded `light-dark()` side) moves nothing.
// fold_tokens.rs:139-263
void check_checker_influence(struct check_checker *self, size_t tuples) {
    const struct design *design = self->design;
    if (!design->dials.count)
        return;
    size_t errors = self->errors.count;
    // Only a token that reads a dial, or names one that does, can move
    // with it (the names each fold read): refolded alone, each probe
    // (the checker's work in dial counts: every token at every dial
    // was dials x tokens).
    size_t n = design->tokens.count;
    struct size_list_list named_by = {};
    struct size_list_list readers = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&named_by, (struct size_list){});
    for (size_t d = 0; d < design->dials.count; d++)
        PUSH(&readers, (struct size_list){});
    for (size_t i = 0; i < n; i++) {
        EACH (j, self->refs.at[i])
            PUSH(&named_by.at[*j], i);
        EACH (dial_index, self->reads.at[i])
            PUSH(&readers.at[*dial_index], i);
    }
    // Mark each token's visit with the dial's index, avoiding a cleared visit table
    // for every dial.
    struct size_list moving = {};
    for (size_t i = 0; i < n; i++)
        PUSH(&moving, SIZE_MAX);
    struct forma_measure_value_option_option_list saved = {};
    for (size_t d = 0; d < design->dials.count; d++) {
        const struct dial *dial = &design->dials.at[d];
        struct size_list todo = size_list_clone(readers.at[d]);
        struct size_list reach = {};
        while (todo.count) {
            size_t i = *POP(&todo);
            if (REPLACE(&moving.at[i], d) != d) {
                PUSH(&reach, i);
                EXTEND(&todo, named_by.at[i]);
            }
        }
        if (!reach.count)
            continue;
        // Refolded in the design's order, as every token was: a token's names folded
        // before it (a chain read from its far end passed the depth bound).
        SORT(&reach, size_order);
        const struct size_dial_value_pair *entry =
            slice_size_dial_value_pair_map_get(self->dials, dial->name.value);
        if (!entry)
            continue;
        struct dial_value value = dial_value_clone(&entry->second);
        // Probes: opaque and translucent colours and a modern one, and
        // numbers across the range, so a dial seen only through its
        // alpha or between its ends still shows.
        struct f64_f64_pair_option range = {};
        if (dial->range.some) {
            struct f64_option lo = check_number(dial->range.value.first, dial->kind);
            struct f64_option hi = check_number(dial->range.value.second, dial->kind);
            if (lo.some && hi.some)
                range = (struct f64_f64_pair_option){true, {lo.value, hi.value}};
        }
        struct dial_value_list others = dial_probes(&value, range);
        saved.count = 0;
        for (size_t k = 0; k < reach.count; k++) {
            size_t row_base = reach.at[k] * tuples;
            for (size_t tuple = 0; tuple < tuples; tuple++)
                PUSH(&saved, TAKE(&self->memo.at[row_base + tuple]));
        }
        EACH (other, others) {
            if (dial_value_equal(other, &value))
                continue;
            slice_size_dial_value_pair_map_put(&self->dials, dial->name.value,
                                               (struct size_dial_value_pair){d, *other});
            for (size_t k = 0; k < reach.count; k++) {
                size_t row_base = reach.at[k] * tuples;
                for (size_t tuple = 0; tuple < tuples; tuple++)
                    self->memo.at[row_base + tuple] = (struct forma_measure_value_option_option){};
            }
            for (size_t k = 0; k < reach.count; k++) {
                size_t i = reach.at[k];
                if (self->refused.at[i])
                    continue;
                size_t saved_row = k * tuples;
                for (size_t tuple = 0; tuple < tuples; tuple++) {
                    // A probe the fold refuses is no evidence either way.
                    const struct forma_measure_value_option_option *before = &saved.at[saved_row + tuple];
                    bool had_base = before->some && before->value.some;
                    struct forma_measure_value_option now = check_checker_value(self, i, tuple);
                    if (now.some
                        && !(had_base && forma_measure_value_equal(&before->value.value, &now.value)))
                        size_set_add(&self->used.at[i], d);
                }
            }
        }
        slice_size_dial_value_pair_map_put(&self->dials, dial->name.value,
                                           (struct size_dial_value_pair){d, value});
        for (size_t k = 0; k < reach.count; k++) {
            size_t row_base = reach.at[k] * tuples;
            for (size_t tuple = 0; tuple < tuples; tuple++)
                self->memo.at[row_base + tuple] = TAKE(&saved.at[k * tuples + tuple]);
        }
    }
    if (self->errors.count > errors)
        self->errors.count = errors;
}
