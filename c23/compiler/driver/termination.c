// contract/cli/src/termination.rs
#include "driver.h"

static void termination_add_advice(struct slice_list *advice, struct slice_list more);
static struct slice termination_the_first(struct slice_list all, size_t shown);

// A warning of a check that repeats a derive, with the other places that repeat it.
struct termination_worst_group {
    const struct warnings_finding_compile_error *first;
    struct slice_list others;
};
LIST(termination_worst_groups, struct termination_worst_group);
LIST(termination_finding_refs, const struct warnings_finding_compile_error *);

// The warnings of the sink, with each source resolved.
struct termination_warning_sink {
    struct warnings_finding_compile_error_list findings;
    const struct sources_sources *sources;
};

// A text without its ASCII digits.
static struct slice termination_without_digits(struct slice text) {
    struct builder b = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t code = next_code_point(text, &i);
        if (!is_ascii_digit(code))
            put_code_point(&b, code);
    }
    return built(&b);
}

// The length that an edit names after its last "(0, ", when it is a number.
static struct u64_option termination_length(struct slice edit) {
    struct slice ends = {}, number = {};
    uint64_t length = 0;
    if (!slice_rsplit_once(edit, TEXT("(0, "), nullptr, &ends)
        || !slice_split_once(ends, TEXT(")"), &number, nullptr) || !slice_u64(number, &length))
        return (struct u64_option){};
    return (struct u64_option){true, length};
}

// Option's order: none comes before any value.
static bool termination_shorter(struct u64_option a, struct u64_option b) {
    if (!a.some || !b.some)
        return !a.some && b.some;
    return a.value < b.value;
}

// Add the edits of `more` that `advice` lacks. Of two that differ in a length, the shorter one
// holds at every place.
static void termination_add_advice(struct slice_list *advice, struct slice_list more) {
    for (uint32_t i = 0; i < more.count; i++) {
        struct slice edit = more.at[i];
        struct slice words = termination_without_digits(edit);
        bool found = false;
        for (uint32_t k = 0; k < advice->count && !found; k++) {
            if (!slice_equal(termination_without_digits(advice->at[k]), words))
                continue;
            found = true;
            if (termination_shorter(termination_length(edit), termination_length(advice->at[k])))
                advice->at[k] = edit;
        }
        if (!found)
            PUSH(advice, edit);
    }
}

// The first `shown` of `all`, and how many more there are.
static struct slice termination_the_first(struct slice_list all, size_t shown) {
    size_t more = all.count > shown ? all.count - shown : 0;
    if (more > 0) {
        all.count = (uint32_t)shown;
        PUSH(&all, format("and {} more", more));
    }
    return slice_join(all, TEXT(", "));
}

// Whether the input of `j` has more places than that of `i`, and of equal count the lower index, as
// the sizes order them.
static bool termination_size_above(struct slice_termination_open_pair_list open, uint32_t j, uint32_t i) {
    uint32_t a = open.at[j].second.places.count, b = open.at[i].second.places.count;
    return a > b || (a == b && j < i);
}

// Whether every place of `inner` is a place of `outer`.
static bool termination_places_within(
    struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map inner,
    struct bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map outer) {
    for (uint32_t k = 0; k < inner.count; k++)
        if (!bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_has(outer, inner.at[k].key))
            return false;
    return true;
}

// termination.rs:83-111
// Put each input under one that has no limit at the same places and more, if there is one:
// until that one is capped, each of those places keeps a warning.
struct slice_termination_open_pair_list termination_join(struct slice_termination_open_pair_list open) {
    uint32_t n = open.count;
    uint32_t *under = allocate(n * sizeof *under);
    for (uint32_t i = 0; i < n; i++) {
        under[i] = n;
        if (!open.at[i].second.editable)
            continue;
        for (uint32_t j = 0; j < n; j++) {
            if (!termination_size_above(open, j, i) || !open.at[j].second.editable)
                continue;
            if (!termination_places_within(open.at[i].second.places, open.at[j].second.places))
                continue;
            if (under[i] == n || termination_size_above(open, j, under[i]))
                under[i] = j;
        }
    }
    bool *taken = allocate(n * sizeof *taken);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t outer = under[i];
        if (outer == n)
            continue;
        taken[i] = true;
        if (taken[outer])
            continue;
        struct termination_open *target = &open.at[outer].second;
        PUSH(&target->also, open.at[i].first);
        termination_add_advice(&target->advice, open.at[i].second.advice);
    }
    struct slice_termination_open_pair_list kept = {};
    for (uint32_t i = 0; i < n; i++)
        if (!taken[i])
            PUSH(&kept, open.at[i]);
    return kept;
}

// The steps of a finding that passes the limit, when the plan shows them.
static struct u64_option termination_steps(const struct warnings_finding_compile_error *finding) {
    return finding->stop.some ? finding->stop.value.steps : (struct u64_option){};
}

// The number of limits that `steps` passes, rounded up.
static uint64_t termination_times(uint64_t steps) {
    return steps / LIST_STEP_LIMIT + (steps % LIST_STEP_LIMIT != 0);
}

// The derive that a finding charges again for each item of a list.
static struct slice_option termination_derive(const struct warnings_finding_compile_error *finding) {
    return finding->stop.some ? finding->stop.value.repeated : (struct slice_option){};
}

static bool termination_same_derive(struct slice_option a, struct slice_option b) {
    return a.some == b.some && (!a.some || slice_equal(a.value, b.value));
}

// What an edit does at a place, whatever the length it gives.
static struct slice termination_edit(const struct compile_error *error) {
    struct slice after = {};
    slice_split_once(error->message, TEXT("65,536."), nullptr, &after);
    return termination_without_digits(after);
}

// The most limits first, then the findings of a render after the others.
static int termination_worse_first(const void *a, const void *b) {
    const struct warnings_finding_compile_error *x = *(const struct warnings_finding_compile_error *const *)a;
    const struct warnings_finding_compile_error *y = *(const struct warnings_finding_compile_error *const *)b;
    uint64_t tx = termination_times(termination_steps(x).value),
             ty = termination_times(termination_steps(y).value);
    if (tx != ty)
        return tx > ty ? -1 : 1;
    return (int)slice_starts(x->site, TEXT("render")) - (int)slice_starts(y->site, TEXT("render"));
}

// termination.rs:115-150
// One warning for the findings over the limit that repeat the same derive and need the same
// edit, in full at the worst place. The other places follow with the list steps each takes.
struct compile_error_list termination_worst(struct warnings_finding_compile_error_list findings,
                                            struct slice source, struct slice app) {
    struct termination_finding_refs over = {};
    for (uint32_t i = 0; i < findings.count; i++)
        if (termination_steps(&findings.at[i]).some)
            PUSH(&over, &findings.at[i]);
    SORT(&over, termination_worse_first);
    struct termination_worst_groups groups = {};
    for (uint32_t i = 0; i < over.count; i++) {
        const struct warnings_finding_compile_error *finding = over.at[i];
        struct slice_option derive = termination_derive(finding);
        struct slice edit = termination_edit(&finding->error);
        struct termination_worst_group *known = nullptr;
        for (uint32_t k = 0; k < groups.count && !known; k++) {
            const struct warnings_finding_compile_error *first = groups.at[k].first;
            if (termination_same_derive(termination_derive(first), derive)
                && slice_equal(termination_edit(&first->error), edit))
                known = &groups.at[k];
        }
        if (!known) {
            PUSH(&groups, ((struct termination_worst_group){finding, {}}));
            continue;
        }
        struct syntax_span span = finding->error.span;
        struct slice place =
            termination_place(termination_file(&finding->error, source, app), span.line, span.col);
        struct slice count = warnings_grouped(termination_steps(finding).value);
        PUSH(&known->others, format("{} {} ({} steps)", place, finding->site, count));
    }
    struct compile_error_list out = {};
    for (uint32_t i = 0; i < groups.count; i++) {
        struct compile_error error = compile_error_clone(&groups.at[i].first->error);
        if (groups.at[i].others.count) {
            struct slice others = termination_the_first(groups.at[i].others, PLACES);
            error.message = format("{} Also over the limit: {}.", error.message, others);
        }
        PUSH(&out, error);
    }
    return out;
}

// termination.rs:152-157
struct slice termination_place(struct slice file, uint32_t line, uint32_t col) {
    if (line == 0)
        return file;
    return format("{}:{}:{}", file, line, col);
}

// termination.rs:159-165
struct slice termination_file(const struct compile_error *error, struct slice source, struct slice app) {
    struct slice file = error->file.some ? error->file.value : source;
    // The entry keeps the path it was given, which can reach the app through a link.
    struct slice_option parent = path_parent(source);
    struct slice given = parent.some ? parent.value : app;
    struct slice_option inner = path_strip_prefix(file, app);
    if (!inner.some)
        inner = path_strip_prefix(file, given);
    return inner.some ? inner.value : file;
}

static bool termination_is_bound(const struct compile_error *error) {
    return slice_is(error->id, "lower-termination-bound");
}

// termination.rs:168-191
// Replace the list-step warnings of a check with one for each input.
void termination_group(const struct plan *plan, struct sites_ref_sources_sources_ref_pair map,
                       struct slice path, struct slice app, struct compile_error_list *out) {
    bool bound = false;
    for (uint32_t i = 0; i < out->count && !bound; i++)
        bound = termination_is_bound(&out->at[i]);
    if (!bound)
        return;
    RETAIN(w, out, !termination_is_bound(w));
    struct warnings_finding_compile_error_list warnings =
        termination_warnings(termination_check_new(plan), map);
    RETAIN(w, &warnings, termination_is_bound(&w->error));
    struct termination report = {.warnings = warnings};
    struct compile_error_list_bool_compile_error_pair_list_pair grouped =
        termination_grouped(&report, path, app);
    EXTEND(out, grouped.first);
    EACH (pair, grouped.second)
        PUSH(out, pair->second);
}

static uint64_t termination_rows(const struct warnings_stop *stop) {
    return stop->rows.some ? stop->rows.value : UINT64_MAX;
}

static bool termination_has_uneditable_cause(const struct warnings_finding_compile_error *finding) {
    for (uint32_t i = 0; i < finding->causes.count; i++)
        if (!finding->causes.at[i].editable)
            return true;
    return false;
}

// Editable inputs come first; the order of equal ones is kept.
static int termination_editable_first(const void *a, const void *b) {
    const struct slice_termination_open_pair *x = a, *y = b;
    return (int)!x->second.editable - (int)!y->second.editable;
}

// termination.rs:214-304
// The warnings that name no input, then one for each input at the first of its places,
// with whether it is a limit of the analysis.
struct compile_error_list_bool_compile_error_pair_list_pair termination_grouped(
    const struct termination *self, struct slice source, struct slice app) {
    struct compile_error_list alone = termination_worst(self->warnings, source, app);
    struct slice_termination_open_pair_list open = {};
    // Next to an input that no edit bounds, the advice also covers code that the
    // compiler writes for it. Prefer the advice from other findings.
    for (int pass = 0; pass < 2; pass++) {
        bool own = pass == 0;
        for (uint32_t f = 0; f < self->warnings.count; f++) {
            const struct warnings_finding_compile_error *finding = &self->warnings.at[f];
            if (termination_has_uneditable_cause(finding) == own)
                continue;
            const struct compile_error *error = &finding->error;
            uint32_t line = error->span.line, col = error->span.col;
            struct slice file = termination_file(error, source, app);
            if (!finding->causes.count && !finding->stop.some)
                PUSH(&alone, compile_error_clone(error));
            for (uint32_t c = 0; c < finding->causes.count; c++) {
                const struct warnings_cause *cause = &finding->causes.at[c];
                uint32_t index = open.count;
                for (uint32_t k = 0; k < open.count && index == open.count; k++)
                    if (slice_equal(open.at[k].first, cause->input))
                        index = k;
                if (index == open.count) {
                    PUSH(&open,
                         ((struct slice_termination_open_pair){cause->input, {.editable = cause->editable}}));
                    index = open.count - 1;
                }
                struct termination_open *entry = &open.at[index].second;
                struct slice site = finding->site;
                bool unnamed = slice_starts(site, TEXT("render")) || slice_starts(site, TEXT("handler"));
                struct bool_bool_pair_slice_u32_u32_slice_tuple key = {
                    {line == 0, unnamed}, file, line, col, site};
                bool_bool_pair_slice_u32_u32_slice_tuple_compile_error_ref_map_put(&entry->places, key,
                                                                                   error);
                if (finding->stop.some) {
                    const struct warnings_stop *stop = &finding->stop.value;
                    if (!entry->stop.some
                        || termination_rows(stop) < termination_rows(entry->stop.value.first)) {
                        struct slice where = format("{} {}", termination_place(file, line, col), site);
                        entry->stop = (struct warnings_stop_ref_slice_pair_option){true, {stop, where}};
                    }
                }
                if (own || !entry->advice.count)
                    termination_add_advice(&entry->advice, cause->advice);
            }
        }
    }
    SORT(&open, termination_editable_first);
    struct slice_termination_open_pair_list joined = termination_join(open);
    struct bool_compile_error_pair_list grouped = {};
    for (uint32_t i = 0; i < joined.count; i++) {
        struct slice input = joined.at[i].first;
        const struct termination_open *entry = &joined.at[i].second;
        size_t shown = entry->editable ? PLACES : 3;
        struct slice_list places = {};
        for (uint32_t k = 0; k < entry->places.count; k++) {
            const struct bool_bool_pair_slice_u32_u32_slice_tuple *key = &entry->places.at[k].key;
            PUSH(&places,
                 format("{} {}", termination_place(key->second, key->third, key->fourth), key->fifth));
        }
        struct slice count =
            entry->places.count == 1 ? (struct slice){} : format("{} places: ", entry->places.count);
        struct slice stop = {};
        if (entry->stop.some) {
            const struct warnings_stop *found = entry->stop.value.first;
            struct slice site = entry->stop.value.second;
            stop = found->rows.some && found->rows.value < 1000
                       ? format("{} The first to get there is {}. {} ", found->sentence, site, NESTED)
                       : format("{} ", found->sentence);
        }
        bool limit = self->outlet_visits && !entry->editable;
        struct slice advice = limit ? format("{} No edit of the app bounds their number.", OUTLET_VISITS)
                                    : slice_join(entry->advice, TEXT(""));
        struct slice message = format("{}{}: nothing limits the resulting rows or list steps at {}{}.{}",
                                      stop, input, count, termination_the_first(places, shown), advice);
        if (entry->also.count)
            message = format("{} These have no limit there either: {}.", message,
                             termination_the_first(entry->also, PLACES));
        struct compile_error error = compile_error_clone(entry->places.at[0].value);
        error.message = message;
        PUSH(&grouped, ((struct bool_compile_error_pair){limit, error}));
    }
    return (struct compile_error_list_bool_compile_error_pair_list_pair){alone, grouped};
}

// The warning of the check, as a compile error that the sources resolve.
static void termination_warning_emit(void *context, struct termination_site site,
                                     struct warnings_finding finding) {
    struct termination_warning_sink *sink = context;
    (void)site;
    struct compile_error error = compile_error_warning(finding.error);
    error = sources_sources_resolve(sink->sources, error);
    PUSH(&sink->findings,
         ((struct warnings_finding_compile_error){error, finding.site, finding.causes, finding.stop}));
}

// termination.rs:464-475
struct warnings_finding_compile_error_list termination_warnings(
    struct termination_check check, struct sites_ref_sources_sources_ref_pair arg1) {
    struct termination_warning_sink sink = {.sources = arg1.second};
    termination_check_warnings(check, arg1.first, termination_warning_emit, &sink);
    return sink.findings;
}
