// contract/lower/src/params.rs
#include "lower.h"

static bool params_resolver_names_a_param(const struct params_resolver *self, struct slice name);

// The words of a design's written values: each run of letters, digits and `.`, `-`, `_`, `#`.
static bool written_word_byte(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'
           || c == '_' || c == '#';
}

static struct slice_list written_words(struct slice text) {
    struct slice_list out = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i < text.length && written_word_byte(text.at[i]))
            continue;
        if (i > start)
            PUSH(&out, slice_range(text, start, i));
        start = i + 1;
    }
    return out;
}

// The names a written value is checked against: the resolver, the design's `params` lines and the tokens
// that read a param.
struct written_names {
    const struct params_resolver *resolver;
    struct slice_set lines;
    struct slice_set reading;
};

static bool written_param_word(const struct written_names *names, struct slice word) {
    return params_resolver_names_a_param(names->resolver, word) || slice_set_has(names->lines, word);
}

static bool written_reads_a_param(const struct written_names *names, const struct syntax_at_slice *value) {
    struct slice_list words = written_words(value->value);
    EACH (word, words) {
        if (written_param_word(names, *word) || slice_set_has(names->reading, *word))
            return true;
    }
    return false;
}

static bool written_names_stem(struct slice name, struct slice stem, struct slice below) {
    return slice_equal(name, stem) || slice_starts(name, below);
}

// Whether a name of the design already starts with `stem` (`stem` itself, or `stem.` before more).
static bool written_taken(const struct design *design, struct slice stem) {
    struct slice below = format("{}.", stem);
    EACH (t, design->tokens) {
        if (written_names_stem(t->name.value, stem, below))
            return true;
    }
    EACH (t, design->icons) {
        if (written_names_stem(t->name.value, stem, below))
            return true;
    }
    EACH (t, design->params) {
        if (written_names_stem(t->name.value, stem, below))
            return true;
    }
    EACH (d, design->dials) {
        if (written_names_stem(d->name.value, stem, below))
            return true;
    }
    EACH (a, design->axes) {
        if (written_names_stem(a->name.value, stem, below))
            return true;
    }
    return false;
}

// The first `exact.probe{n}` that no name of the design starts with.
static struct slice written_stem(const struct design *design) {
    for (uint32_t n = 0;; n++) {
        struct slice stem = format("exact.probe{}", n);
        if (!written_taken(design, stem))
            return stem;
    }
}

struct written_probe {
    const struct design *design;
    const struct forma_params_params *folds;
    struct slice stem;
    const struct vocab *vocab;
    // The check with no value folded in, made once when it is first needed.
    bool original_done;
    struct folding_option original;
};

struct written_at {
    size_t index;
    const struct syntax_at_slice *value;
};

LIST(written_at_list, struct written_at);

// The design with each value of `at` folded alone in its param's place, the rest as written, checked.
static struct folding_option written_probe(struct written_probe *ctx, const struct written_at *at,
                                           uint32_t count) {
    struct design probe = design_clone(ctx->design);
    for (uint32_t i = 0; i < count; i++) {
        probe.params.at[at[i].index].value = *at[i].value;
        probe.params.at[at[i].index].whens.count = 0;
    }
    // Each dial read once beside them, so a probe that clears the `when` lines reading one still moves a token.
    for (uint32_t k = 0; k < ctx->design->dials.count; k++) {
        const struct dial *d = &ctx->design->dials.at[k];
        struct syntax_token token = {};
        token.name = (struct syntax_at_slice){format("{}.dial{}", ctx->stem, k), UINT32_MAX - k, 1};
        struct slice value = d->runtime ? format("oklch(0.5 0.1 {})", d->name.value) : d->name.value;
        token.value = (struct syntax_at_slice){value, UINT32_MAX - k, 1};
        PUSH(&probe.tokens, token);
    }
    probe = params_laid(&probe, ctx->folds);
    theme_stand_in_profiles(&probe);
    struct folding folding = {};
    struct forma_diagnostic_list diagnostics = {};
    if (!forma_check_design(probe, ctx->vocab, &folding, &diagnostics))
        return (struct folding_option){};
    return (struct folding_option){true, folding};
}

static struct folding_option written_probe_none(void *context) {
    return written_probe(context, nullptr, 0);
}

// The range errors of `t` at the value `v`, each at that value's line and column.
static struct u32_u32_lower_error_triple_list written_errors(const struct param_token *t,
                                                             const struct syntax_at_slice *v,
                                                             const struct params_folded *folding) {
    struct param_token one = *t;
    struct syntax_span span = syntax_span_at(v->line, v->col, v->col, 0);
    struct lower_error_list errors =
        params_folded_in((struct param_token_list){&one, 1, 1}, folding,
                         (struct slice_syntax_span_pair_list){}, (struct syntax_span_option){true, span});
    struct u32_u32_lower_error_triple_list out = {};
    EACH (e, errors) {
        if (slice_in(e->id, "forma-param-range", "forma-range-unit")) {
            PUSH(&out, ((struct u32_u32_lower_error_triple){v->line, v->col, *e}));
        }
    }
    return out;
}

// The value `v` of `t`, folded alone in its param's place, or else with the design's selection for its line.
static struct u32_u32_lower_error_triple_list written_one(struct written_probe *ctx, size_t index,
                                                          const struct param_token *t,
                                                          const struct syntax_at_slice *v) {
    struct written_at at = {index, v};
    struct folding_option probed = written_probe(ctx, &at, 1);
    if (probed.some) {
        struct params_folded folding = params_folded_new(&probed.value);
        return written_errors(t, v, &folding);
    }
    struct u32_u32_lower_error_triple_list none = {};
    if (!ctx->original_done) {
        ctx->original = trace_traced(written_probe_none, ctx);
        ctx->original_done = true;
    }
    if (!ctx->original.some)
        return none;
    const struct folding *f = &ctx->original.value;
    const struct forma_check_checked *token = nullptr;
    for (uint32_t i = 0; i < f->tokens.count && !token; i++) {
        if (slice_equal(f->tokens.at[i].name, t->token))
            token = &f->tokens.at[i];
    }
    if (!token)
        return none;
    const struct when_list whens = ctx->design->params.at[index].whens;
    struct size_option branch = {};
    for (uint32_t i = 0; i < whens.count && !branch.some; i++) {
        if (whens.at[i].value.line == v->line)
            branch = (struct size_option){true, i};
    }
    struct forma_check_checked selected = *token;
    selected.values = (struct forma_measure_value_list){};
    for (uint32_t i = 0; i < token->values.count && i < token->by_tuple.selected.count; i++) {
        const struct size_option_x2 *choices = &token->by_tuple.selected.at[i];
        if (size_option_equal(choices->at[0], branch) || size_option_equal(choices->at[1], branch))
            PUSH(&selected.values, forma_measure_value_clone(&token->values.at[i]));
    }
    struct params_folded folding = {};
    slice_forma_check_checked_ref_map_put(&folding.tokens, t->token, &selected);
    return written_errors(t, v, &folding);
}

static int written_order(const void *a, const void *b) {
    const struct u32_u32_lower_error_triple *x = a, *y = b;
    if (x->first != y->first)
        return x->first < y->first ? -1 : 1;
    if (x->second != y->second)
        return x->second < y->second ? -1 : 1;
    return 0;
}

LIST(written_value_list, const struct syntax_at_slice *);

// A param's range-checked line: its index in the design's `params`, its token and each value its line writes.
struct written_range {
    size_t index;
    const struct param_token *token;
    struct written_value_list values;
};

LIST(written_range_list, struct written_range);

struct written_placed {
    const struct param_token *token;
    struct written_at at;
};

LIST(written_placed_list, struct written_placed);

// params.rs:582-794
struct u32_u32_lower_error_triple_list params_written_ranges(const struct design *design,
                                                             struct param_token_list params,
                                                             struct slice_list identities,
                                                             const struct vocab *vocab,
                                                             struct slice_option file) {
    struct params_resolver resolver = params_resolver_new(params, identities);
    struct forma_params_params folds = params_folds(params, identities, file);
    // The fold uses only the first entry for a parameter. Duplicates get their own diagnostic.
    struct slice_set probed = {};
    struct written_range_list ranged = {};
    for (uint32_t index = 0; index < design->params.count; index++) {
        const struct syntax_token *entry = &design->params.at[index];
        const struct param_token *t = nullptr;
        struct lower_error error = {};
        if (!params_resolver_resolve(&resolver, entry->name.value, &t, &error))
            continue;
        if (!params_range(&t->param).some)
            continue;
        if (!slice_set_add(&probed, t->token))
            continue;
        struct written_range range = {index, t, {}};
        PUSH(&range.values, &entry->value);
        for (uint32_t w = 0; w < entry->whens.count; w++)
            PUSH(&range.values, &entry->whens.at[w].value);
        PUSH(&ranged, range);
    }
    struct slice stem = written_stem(design);
    struct written_probe ctx = {design, &folds, stem, vocab, false, {}};
    struct written_names names = {&resolver, {}, {}};
    for (uint32_t i = 0; i < design->params.count; i++)
        slice_set_add(&names.lines, design->params.at[i].name.value);
    // Each design token by each word its value and `when` values hold.
    // Tokens can read params through other tokens. Find that reach once from the param
    // names outward; dials read no params.
    struct slice_size_list_map readers = {};
    bool *reads = allocate(design->tokens.count * sizeof *reads);
    struct size_list reading = {};
    for (uint32_t i = 0; i < design->tokens.count; i++) {
        const struct syntax_token *t = &design->tokens.at[i];
        for (uint32_t j = 0; j <= t->whens.count; j++) {
            struct slice text = j == 0 ? t->value.value : t->whens.at[j - 1].value.value;
            struct slice_list words = written_words(text);
            EACH (w, words) {
                if (written_param_word(&names, *w)) {
                    if (!reads[i]) {
                        reads[i] = true;
                        PUSH(&reading, i);
                    }
                } else {
                    struct size_list *token_list = slice_size_list_map_entry(&readers, *w, nullptr);
                    PUSH(token_list, i);
                }
            }
        }
    }
    while (reading.count) {
        size_t i = reading.at[--reading.count];
        struct size_list *readers_of = slice_size_list_map_get(readers, design->tokens.at[i].name.value);
        for (uint32_t k = 0; readers_of && k < readers_of->count; k++) {
            size_t j = readers_of->at[k];
            if (!reads[j]) {
                reads[j] = true;
                PUSH(&reading, j);
            }
        }
    }
    for (uint32_t i = 0; i < design->tokens.count; i++) {
        if (reads[i])
            slice_set_add(&names.reading, design->tokens.at[i].name.value);
    }
    // A line whose value names a param, or a token that reads one, folds with what that
    // holds, so each of its values is folded alone; the others (literals, dials and tokens
    // reading no param) fold together, each line's k-th value in one probe, since none reads
    // another line (the checker's work in param counts: a fold of the design per value was
    // values x the design).
    struct written_range_list alone = {};
    struct written_range_list together = {};
    for (uint32_t i = 0; i < ranged.count; i++) {
        const struct written_range *r = &ranged.at[i];
        bool reads_param = false;
        for (uint32_t k = 0; k < r->values.count && !reads_param; k++)
            reads_param = written_reads_a_param(&names, r->values.at[k]);
        if (reads_param)
            PUSH(&alone, *r);
        else
            PUSH(&together, *r);
    }
    struct u32_u32_lower_error_triple_list out = {};
    for (uint32_t i = 0; i < alone.count; i++) {
        const struct written_range *r = &alone.at[i];
        for (uint32_t k = 0; k < r->values.count; k++)
            EXTEND(&out, written_one(&ctx, r->index, r->token, r->values.at[k]));
    }
    uint32_t most = 0;
    for (uint32_t i = 0; i < together.count; i++) {
        if (together.at[i].values.count > most)
            most = together.at[i].values.count;
    }
    for (uint32_t k = 0; k < most; k++) {
        struct written_placed_list chosen = {};
        for (uint32_t i = 0; i < together.count; i++) {
            const struct written_range *r = &together.at[i];
            if (k < r->values.count)
                PUSH(&chosen, ((struct written_placed){r->token, {r->index, r->values.at[k]}}));
        }
        struct written_at_list placed = {};
        for (uint32_t i = 0; i < chosen.count; i++)
            PUSH(&placed, chosen.at[i].at);
        struct folding_option folding = written_probe(&ctx, placed.at, placed.count);
        if (folding.some) {
            struct params_folded by_name = params_folded_new(&folding.value);
            for (uint32_t i = 0; i < chosen.count; i++)
                EXTEND(&out, written_errors(chosen.at[i].token, chosen.at[i].at.value, &by_name));
        } else {
            // One of them does not fold: each alone, as written (a value that does not fold is the fold's to say).
            for (uint32_t i = 0; i < chosen.count; i++)
                EXTEND(&out,
                       written_one(&ctx, chosen.at[i].at.index, chosen.at[i].token, chosen.at[i].at.value));
        }
    }
    // In the lines' order, each line's values in order, as before.
    SORT(&out, written_order);
    return out;
}

// params.rs:800-829
struct u32_u32_lower_error_triple_list params_entry_errors(const struct design *design,
                                                           struct param_token_list params,
                                                           struct slice_list identities) {
    struct slice_set seen = {};
    struct u32_u32_lower_error_triple_list out = {};
    struct params_resolver resolver = params_resolver_new(params, identities);
    for (uint32_t i = 0; i < design->params.count; i++) {
        const struct syntax_token *entry = &design->params.at[i];
        uint32_t line = entry->name.line, col = entry->name.col;
        const struct param_token *p = nullptr;
        struct lower_error e = {};
        if (params_resolver_resolve(&resolver, entry->name.value, &p, &e)) {
            if (slice_set_has(seen, p->token)) {
                struct lower_error twice = {
                    TEXT("forma-param-twice"),
                    format("`{}`: the design's `params` block already gives `{}` a value; "
                           "one line a param (its `when` lines under it)",
                           entry->name.value, p->full),
                    {}};
                PUSH(&out, ((struct u32_u32_lower_error_triple){line, col, twice}));
            } else {
                slice_set_add(&seen, p->token);
            }
        } else if (slice_is(e.id, "forma-param-ambiguous")) {
            PUSH(&out, ((struct u32_u32_lower_error_triple){line, col, e}));
        }
    }
    return out;
}

// params.rs:835-857
struct lower_error_list params_unknown(const struct design *design, struct param_token_list params,
                                       struct slice_list identities, uint32_t source_id) {
    struct params_resolver resolver = params_resolver_new(params, identities);
    struct lower_error_list out = {};
    for (uint32_t i = 0; i < design->params.count; i++) {
        const struct syntax_at_slice *name = &design->params.at[i].name;
        const struct param_token *p = nullptr;
        struct lower_error e = {};
        if (params_resolver_resolve(&resolver, name->value, &p, &e))
            continue;
        if (!slice_is(e.id, "forma-param-unknown"))
            continue;
        struct lower_error refusal = {
            TEXT("forma-param-unknown"),
            format("`{}` in the design's `params` block names no param of this app, so its value applies to "
                   "nothing: was its declaring file moved or renamed (a new identity)?",
                   name->value),
            syntax_span_at(name->line, name->col, name->col + (uint32_t)name->value.length, source_id),
        };
        PUSH(&out, refusal);
    }
    return out;
}

// params.rs:884-895
struct params_resolver params_resolver_new(struct param_token_list params, struct slice_list identities) {
    struct params_resolver out = {};
    for (uint32_t i = 0; i < params.count; i++) {
        bool fresh = false;
        const struct param_token **slot =
            slice_param_token_ref_map_entry(&out.by_token, params.at[i].token, &fresh);
        if (fresh)
            *slot = &params.at[i];
    }
    struct forma_params_params folds = params_folds(params, identities, (struct slice_option){});
    out.index = params_index_new(&folds);
    out.folds = folds;
    return out;
}

// params.rs:899-910
struct slice_syntax_token_ref_map params_resolver_lines(const struct params_resolver *self,
                                                        const struct design *design) {
    struct slice_syntax_token_ref_map out = {};
    for (uint32_t i = 0; i < design->params.count; i++) {
        const struct syntax_token *e = &design->params.at[i];
        const struct param_token *p = nullptr;
        struct lower_error error = {};
        if (!params_resolver_resolve(self, e->name.value, &p, &error))
            continue;
        bool fresh = false;
        const struct syntax_token **slot = slice_syntax_token_ref_map_entry(&out, p->token, &fresh);
        if (fresh)
            *slot = e;
    }
    return out;
}

// params.rs:914-918
// Whether `name` names a param, by its full name or a short one (ambiguous or not):
// `Resolver::resolve`'s question, no error made.
static bool params_resolver_names_a_param(const struct params_resolver *self, struct slice name) {
    if (slice_param_token_ref_map_has(self->by_token, name))
        return true;
    const struct forma_params_param *found = nullptr;
    enum params_unnamed why = PARAMS_UNNAMED_UNKNOWN;
    if (params_index_named(&self->index, &self->folds, name, &found, &why))
        return true;
    return why != PARAMS_UNNAMED_UNKNOWN;
}

// params.rs:921-953
bool params_resolver_resolve(const struct params_resolver *self, struct slice name,
                             const struct param_token **out, struct lower_error *error) {
    const struct forma_params_param *found = nullptr;
    enum params_unnamed why = PARAMS_UNNAMED_UNKNOWN;
    if (params_index_named(&self->index, &self->folds, name, &found, &why)) {
        const struct param_token **token = slice_param_token_ref_map_get(self->by_token, found->token);
        if (!token)
            UNREACHABLE("folds are params'");
        *out = *token;
        return true;
    }
    if (why == PARAMS_UNNAMED_UNKNOWN) {
        *error = (struct lower_error){
            TEXT("forma-param-unknown"), format("`{}` is no component's param", name), {}};
        return false;
    }
    struct slice component = name;
    uint32_t dot = slice_rfind(name, TEXT("."));
    if (dot != NONE)
        component = slice_to(name, dot);
    struct slice_list quoted = {};
    struct slice_list called_identities = params_called(&self->folds, component);
    EACH (o, called_identities)
        PUSH(&quoted, format("`{}`", *o));
    *error = (struct lower_error){
        TEXT("forma-param-ambiguous"),
        format("`{}`: more than one component is called `{}` ({}): name the param in full", name, component,
               slice_join(quoted, TEXT(", "))),
        {},
    };
    return false;
}

// params.rs:957-965
struct f64_f64_pair_slice_result_option params_range(const struct component_param *p) {
    const struct param_value *value = component_param_attr(p, TEXT("range"));
    if (!value)
        return (struct f64_f64_pair_slice_result_option){};
    struct slice text = param_value_text(value);
    struct slice low = {}, high = {};
    double a = 0, b = 0;
    struct f64_f64_pair_slice_result result = {};
    if (slice_split_once(text, TEXT(".."), &low, &high) && slice_f64(slice_trim(low), &a)
        && slice_f64(slice_trim(high), &b) && a <= b) {
        result.ok = true;
        result.value = (struct f64_f64_pair){a, b};
    } else {
        result.ok = false;
        result.error = format("`range=\"{}\"` is `low..high`, two numbers, low first", text);
    }
    return (struct f64_f64_pair_slice_result_option){true, result};
}

// params.rs:968-973
struct f64_option params_number(const struct param_value *v) {
    if (v->kind == PARAM_VALUE_NUMBER)
        return (struct f64_option){true, v->number};
    double n = 0;
    if (slice_f64(slice_trim(v->str), &n))
        return (struct f64_option){true, n};
    return (struct f64_option){};
}
