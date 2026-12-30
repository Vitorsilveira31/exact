// forma/src/check.rs
#include "forma.h"

// The checker's `named_length`: a named length, or a base name the design leaves unset.
struct check_named_length {
    const struct vocab *vocab;
    struct slice_list unset;
};

static bool check_named_length(void *context, struct slice word) {
    const struct check_named_length *named = context;
    EACH (name, named->vocab->named_lengths)
        if (slice_equal_ignore_case(*name, word))
            return true;
    return slice_list_has(named->unset, word);
}

// Gives up the check with the diagnostics and each token's kind.
static bool check_refuse(struct check_checker c, struct forma_diagnostic_list_measure_kind_list_pair *error) {
    struct measure_kind_list kinds = c.kinds;
    *error = (struct forma_diagnostic_list_measure_kind_list_pair){check_checker_finish(c), kinds};
    return false;
}

// The names of a dial set, in the order of the set.
static struct slice_list check_dial_names(const struct design *design, struct size_set dials) {
    struct slice_list names = {};
    EACH (d, dials)
        PUSH(&names, design->dials.at[*d].name.value);
    return names;
}

// check.rs:72-89
struct size_option check_lookup_size(struct slice_size_map rows, struct slice prefix, struct slice key) {
    size_t *found = slice_size_map_get(rows, slice_ascii_lower(format("{}{}", prefix, key)));
    return found ? (struct size_option){true, *found} : (struct size_option){};
}

// check.rs:72-89
struct slice_slice_pair_option check_lookup_slice_slice_pair(struct slice_slice_slice_pair_map rows,
                                                             struct slice prefix, struct slice key) {
    struct slice_slice_pair *found =
        slice_slice_slice_pair_map_get(rows, slice_ascii_lower(format("{}{}", prefix, key)));
    return found ? (struct slice_slice_pair_option){true, *found} : (struct slice_slice_pair_option){};
}

// check.rs:153-363
bool check(const struct design *design, const struct vocab *vocab,
           struct forma_check_checked_list_size_dial_value_list_triple *out,
           struct forma_diagnostic_list_measure_kind_list_pair *error) {
    // A base name the design leaves unset, bare, is a named length too:
    // kept as written, each host's (stage 11 B). One the design sets is its
    // token, folded as any is, so its value wins everywhere and its edits
    // re-fold what reads it.
    struct slice_set token_names = {};
    EACH (t, design->tokens)
        slice_set_add(&token_names, t->name.value);
    struct check_named_length named = {vocab, {}};
    EACH (base, vocab->bases)
        if (!slice_set_has(token_names, *base))
            PUSH(&named.unset, *base);
    bool runtime = false;
    EACH (d, design->dials)
        runtime |= d->runtime;
    uint32_t n_tokens = design->tokens.count;
    struct check_checker c = {
        .design = design,
        .traced = trace_on(),
        .named_length = check_named_length,
        .named_length_context = &named,
        .bases = vocab->bases,
        .runtime = runtime,
        .kinds = {allocate(n_tokens * sizeof(enum measure_kind)), n_tokens, n_tokens},
        .used = {allocate(n_tokens * sizeof(struct size_set)), n_tokens, n_tokens},
        .follows = {allocate(n_tokens * sizeof(struct size_set)), n_tokens, n_tokens},
        .refs = {allocate(n_tokens * sizeof(struct size_set)), n_tokens, n_tokens},
        .based = {allocate(n_tokens * sizeof(struct slice_list)), n_tokens, n_tokens},
        .reads = {allocate(n_tokens * sizeof(struct size_set)), n_tokens, n_tokens},
        .refused = {allocate(n_tokens * sizeof(bool)), n_tokens, n_tokens},
        .selected = {allocate(n_tokens * sizeof(struct size_option_set)), n_tokens, n_tokens},
    };
    EACH (icon, design->icons)
        slice_set_add(&c.icons, icon->name.value);
    EACH (r, vocab->roles) {
        struct slice row = r->system ? r->name : format("-exact-{}", r->name);
        slice_slice_slice_pair_map_put(&c.roles, slice_ascii_lower(row),
                                       (struct slice_slice_pair){r->name, row});
    }
    struct size_option tuples = check_checker_axes(&c);
    check_checker_dials(&c);
    check_checker_declare(&c);
    // A chain of names past the bound, met inferring kinds: refused there,
    // and nothing folded (each fold would follow it again).
    struct size_option deep = check_checker_kinds(&c);
    if (deep.some) {
        struct slice_slice_pair too_deep = bound_too_deep();
        check_checker_at_slice(&c, &design->tokens.at[deep.value].name, too_deep.first, too_deep.second);
        return check_refuse(c, error);
    }
    if (!tuples.some)
        return check_refuse(c, error);
    c.tuples = tuples.value;
    size_t cells = n_tokens * c.tuples;
    c.memo = (struct forma_measure_value_option_option_list){
        allocate(cells * sizeof(struct forma_measure_value_option_option)), (uint32_t)cells, (uint32_t)cells};
    struct size_forma_check_checked_pair_list tokens = {};
    EACH (t, design->tokens) {
        size_t i = t - design->tokens.at;
        check_checker_whens(&c, t);
        if (c.refused.at[i])
            continue;
        struct forma_measure_value_list values = {};
        for (size_t tuple = 0; tuple < c.tuples; tuple++) {
            struct forma_measure_value_option value = check_checker_value(&c, i, tuple);
            if (!value.some)
                continue;
            // Only a when or another token can change the value across tuples.
            // A trace also needs the base names read at each tuple.
            if (tuple == 0 && c.tuples > 1 && !t->whens.count && !c.refs.at[i].count
                && (!c.traced || !c.based.at[i].count)) {
                for (size_t k = i * c.tuples + 1; k < (i + 1) * c.tuples; k++)
                    c.memo.at[k] = (struct forma_measure_value_option_option){
                        true, {true, forma_measure_value_clone(&value.value)}};
                for (size_t k = 0; k < c.tuples; k++)
                    PUSH(&values, forma_measure_value_clone(&value.value));
                break;
            }
            PUSH(&values, value.value);
        }
        check_checker_unselected(&c, i);
        bool fixed = check_checker_scheme(&c, t, values);
        struct slice_list pairs = check_checker_pairs(&c, i, t);
        struct slice name = t->name.value;
        struct slice_option role = {};
        struct slice_slice_pair_option key = check_checker_role_key(&c, name);
        if (key.some) {
            role = (struct slice_option){true, key.value.first};
            name = key.value.second;
        }
        EACH (v, values)
            check_checker_follow(&c, i, v);
        check_checker_followed(&c, i, role);
        PUSH(&tokens, ((struct size_forma_check_checked_pair){i,
                                                              {.name = name,
                                                               .role = role,
                                                               .kind = c.kinds.at[i],
                                                               .values = values,
                                                               .fixed = fixed,
                                                               .pairs = pairs}}));
    }
    check_checker_paired(&c, tokens);
    // Influence needs every token folded; with refusals there is no
    // completeness to judge, so forma-dial-inert waits for them.
    bool judged = c.errors.count == 0;
    if (judged)
        check_checker_influence(&c, c.tuples);
    struct forma_check_checked_list checked = {};
    EACH (entry, tokens) {
        size_t i = entry->first;
        struct forma_check_checked token = entry->second;
        token.dials = check_dial_names(design, c.used.at[i]);
        token.reads = check_dial_names(design, c.reads.at[i]);
        token.bases = c.based.at[i];
        if (c.traced && (c.refs.at[i].count || c.based.at[i].count)) {
            struct u32_list_slice_list_pair none = {};
            for (size_t tuple = 0; tuple < c.tuples; tuple++) {
                // (none for a token whose values name nothing, most of a large
                // import; each distinct reading once, a tuple its index)
                struct u32_list_slice_list_pair *reading = size_size_pair_u32_list_slice_list_pair_map_get(
                    c.tuple_refs, (struct size_size_pair){i, tuple});
                if (!reading)
                    reading = &none;
                size_t at = 0;
                while (at < token.by_tuple.reads.count
                       && !u32_list_slice_list_pair_equal(&token.by_tuple.reads.at[at], reading))
                    at++;
                if (at == token.by_tuple.reads.count)
                    PUSH(&token.by_tuple.reads, u32_list_slice_list_pair_clone(reading));
                PUSH(&token.by_tuple.at, (uint8_t)at);
            }
        }
        if (c.traced) {
            for (size_t tuple = 0; tuple < c.tuples; tuple++) {
                struct size_option_x2 *selected = size_size_pair_size_option_x2_map_get(
                    c.selected_by_tuple, (struct size_size_pair){i, tuple});
                PUSH(&token.by_tuple.selected, selected ? *selected : (struct size_option_x2){});
            }
        }
        struct slice_list names = {};
        EACH (j, c.refs.at[i]) {
            struct slice name = design->tokens.at[*j].name.value;
            struct slice_slice_pair_option key = check_checker_role_key(&c, name);
            PUSH(&names, key.some ? key.value.second : name);
        }
        token.names = names;
        PUSH(&checked, token);
    }
    if (judged)
        check_checker_completeness(&c);
    check_checker_exports(&c);
    struct dial_value_list dials = {};
    bool all_dials = true;
    EACH (d, design->dials) {
        struct size_dial_value_pair *dial = slice_size_dial_value_pair_map_get(c.dials, d->name.value);
        if (!dial) {
            all_dials = false;
            break;
        }
        PUSH(&dials, dial_value_clone(&dial->second));
    }
    // A refusal carries each token's kind, written or inferred, so the
    // caller can say what else is wrong (`forma-base-kind`).
    struct measure_kind_list kinds = c.kinds;
    struct forma_diagnostic_list errors = check_checker_finish(c);
    if (!all_dials || errors.count) {
        *error = (struct forma_diagnostic_list_measure_kind_list_pair){errors, kinds};
        return false;
    }
    *out = (struct forma_check_checked_list_size_dial_value_list_triple){checked, c.tuples, dials};
    return true;
}

// check.rs:365-375
void check_checker_note_base(struct check_checker *self, struct slice name) {
    const size_t *i = LAST(self->stack);
    const struct size_option *at = LAST(self->at);
    if (!i || !at || !at->some)
        return;
    struct u32_list_slice_list_pair *entry = size_size_pair_u32_list_slice_list_pair_map_entry(
        &self->tuple_refs, (struct size_size_pair){*i, at->value}, nullptr);
    if (!slice_list_has(entry->second, name))
        PUSH(&entry->second, name);
}

// check.rs:377-443
bool check_checker_scheme(struct check_checker *self, const struct syntax_token *t,
                          struct forma_measure_value_list values) {
    if (!t->meta.count)
        return false;
    struct slice_option first_word = {};
    size_t count = 0;
    EACH (meta, t->meta) {
        if (slice_is(meta->first, "scheme")) {
            if (!first_word.some)
                first_word = (struct slice_option){true, meta->second};
            count++;
        }
    }
    if (!first_word.some)
        return false;
    struct slice word = first_word.value;
    if (count > 1) {
        check_checker_at_slice(
            self, &t->name, TEXT("forma-scheme-fixed"),
            format("`{}` says `scheme=` more than once: write `scheme=fixed` once", t->name.value));
        return false;
    }
    if (!slice_is(word, "fixed")) {
        check_checker_at_slice(
            self, &t->name, TEXT("forma-scheme-fixed"),
            format("`scheme={}`: the one mark is `scheme=fixed`, a token one colour in every "
                   "scheme",
                   word));
        return false;
    }
    EACH (v, values) {
        if (!forma_measure_value_color(v)) {
            check_checker_at_slice(self, &t->name, TEXT("forma-scheme-fixed"),
                                   format("`{}` is a {}: `scheme=fixed` marks a colour", t->name.value,
                                          measure_kind_name(forma_measure_value_kind(&values.at[0]))));
            return false;
        }
    }
    if (check_scheme_differs(values)) {
        check_checker_at_slice(
            self, &t->name, TEXT("forma-scheme-fixed"),
            format(
                "`{}` is marked `scheme=fixed` but its value differs between light and dark: drop the mark, "
                "or give it one colour",
                t->name.value));
        return false;
    }
    return true;
}

// The order of diagnostics by place, then by id.
static int diagnostic_position_order(const void *a, const void *b) {
    const struct forma_diagnostic *x = a, *y = b;
    int by = u32_order(&x->line, &y->line);
    if (!by)
        by = u32_order(&x->col, &y->col);
    return by ? by : slice_order(&x->id, &y->id);
}

// Equal diagnostics, which `finish` drops where they follow each other.
static int diagnostic_order(const void *a, const void *b) {
    const struct forma_diagnostic *x = a, *y = b;
    int by = diagnostic_position_order(a, b);
    return by ? by : slice_order(&x->message, &y->message);
}

// check.rs:445-450
struct forma_diagnostic_list check_checker_finish(struct check_checker self) {
    SORT(&self.errors, diagnostic_position_order);
    DEDUP(&self.errors, diagnostic_order);
    return self.errors;
}

// check.rs:452-455
void check_checker_at_slice(struct check_checker *self, const struct syntax_at_slice *at, struct slice id,
                            struct slice message) {
    PUSH(&self->errors, forma_diagnostic_new(id, message, at->line, at->col));
}

// check.rs:452-455
void check_checker_at_unit(struct check_checker *self, const struct syntax_at_unit *at, struct slice id,
                           struct slice message) {
    PUSH(&self->errors, forma_diagnostic_new(id, message, at->line, at->col));
}

// check.rs:460-468
struct slice_slice_pair_option check_checker_role_key(const struct check_checker *self, struct slice key) {
    struct slice_slice_pair_option found = check_lookup_slice_slice_pair(self->roles, TEXT(""), key);
    if (found.some || syntax_role_spelling(key).some)
        return found;
    return check_lookup_slice_slice_pair(self->roles, TEXT("-exact-"), key);
}
