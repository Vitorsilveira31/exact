// contract/cli/src/dials.rs
#include "driver.h"

// dials.rs:8-12
bool dials_named(struct slice_list texts) {
    EACH (text, texts) {
        if (slice_contains(*text, TEXT("dial(")) || slice_contains(*text, TEXT("setDial(")))
            return true;
    }
    return false;
}

// dials.rs:16-21
bool dials_runtime(struct slice_option design) {
    if (!design.some || !slice_contains(design.value, TEXT("runtime")))
        return false;
    struct design parsed = {};
    struct forma_diagnostic_list diagnostics = {};
    if (!syntax_parse(design.value, &parsed, &diagnostics))
        return false;
    EACH (d, parsed.dials) {
        if (d->runtime)
            return true;
    }
    return false;
}

// Whether a `fn` or shape of the program is named `name`.
static bool dials_declares(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns) {
        if (slice_equal(f->name, name))
            return true;
    }
    EACH (s, file->shapes) {
        if (slice_equal(s->name, name))
            return true;
    }
    return false;
}

// dials.rs:25-77
bool dials_expand(struct ast_file *file, struct syntax_scope_scope_list scopes, bool words,
                  struct compile_error_list *error) {
    bool runtime = file->design.some && slice_contains(file->design.value.text, TEXT("runtime"));
    if (!runtime && !words)
        return true;
    bool declared = dials_declares(file, TEXT("dial"));
    // A program of one file has no names in its scope.
    struct slice_option one = {};
    if (scopes.count == 1 && declared)
        one = (struct slice_option){true, TEXT("dial")};
    struct dials dials = {};
    dials.declared = declared;
    dials.set_declared = dials_declares(file, TEXT("setDial"));
    EACH (scope, scopes) {
        struct slice_option own = one;
        if (!own.some) {
            struct slice *found = scope_kind_slice_pair_slice_map_get(
                scope->names, (struct scope_kind_slice_pair){SCOPE_KIND_CALL, TEXT("dial")});
            if (found)
                own = (struct slice_option){true, *found};
        }
        PUSH(&dials.own, own);
    }
    if (file->design.some) {
        const struct design_source *source = &file->design.value;
        struct design parsed = {};
        struct forma_diagnostic_list diagnostics = {};
        if (!syntax_parse(source->text, &parsed, &diagnostics)) {
            dials.unreadable = true;
        } else {
            EACH (d, parsed.dials) {
                if (!d->runtime) {
                    PUSH(&dials.fixed, d->name.value);
                    continue;
                }
                struct running_dial_option line = dial_while_running(d);
                if (!line.some) {
                    dials.unreadable = true;
                    continue;
                }
                struct dials_runtime_dial dial = {
                    .name = d->name.value,
                    .initial = line.value.initial,
                    .low = line.value.low,
                    .high = line.value.high,
                    .step = line.value.step,
                    .persist = d->persist,
                    .span = syntax_span_at(d->name.line, d->name.col, d->name.col, source->source_id),
                };
                PUSH(&dials.runtime, dial);
            }
        }
    }
    struct syntax_error_list errors = {};
    if (!dials_expand_dials(file, dials, &errors)) {
        EACH (e, errors)
            PUSH(error, compile_error_from_syntax_error(*e));
        return false;
    }
    return true;
}

// dials.rs:109-113
static struct syntax_span dials_line(bool has_design, size_t id, const struct design *design,
                                     struct slice name) {
    if (!has_design)
        return (struct syntax_span){};
    EACH (row, design->dials) {
        if (slice_equal(row->name.value, name))
            return syntax_span_at(row->name.line, row->name.col, row->name.col, (uint32_t)id);
    }
    return (struct syntax_span){};
}

// dials.rs:95-131
struct compile_error_list dials_refusals(const struct plan *plan, struct slice host,
                                         const struct source_map *map) {
    struct compile_error_list out = {};
    if (slice_in(host, "web", "linux") || !plan->dials.count)
        return out;
    // The app's design as the source map holds it, with the id of its source.
    bool has_design = false;
    size_t id = 0;
    struct design parsed = {};
    if (map) {
        struct sites_ref_sources_sources_ref_pair parts = source_map_parts(map);
        const struct sources_sources *sources = parts.second;
        id = sources->app_design_source.some ? sources->app_design_source.value : 0;
        if (id < sources->texts.count) {
            struct forma_diagnostic_list diagnostics = {};
            has_design = syntax_parse(sources->texts.at[id], &parsed, &diagnostics);
        }
    }
    struct slice shown = host;
    if (slice_is(host, "ios"))
        shown = TEXT("iOS");
    else if (slice_is(host, "macos"))
        shown = TEXT("macOS");
    else if (slice_is(host, "android"))
        shown = TEXT("Android");
    else if (slice_is(host, "windows"))
        shown = TEXT("Windows");
    else if (slice_is(host, "preview"))
        shown = TEXT("the preview");
    EACH (row, plan->dials) {
        struct slice name = plan_str(plan, row->name);
        struct lower_error refusal = {
            .id = TEXT("forma-dial-target"),
            .message = format("`{}` changes while the app runs, which {} does not show yet. Target the web, "
                              "or remove `runtime` and `setDial`",
                              name, shown),
            .span = dials_line(has_design, id, &parsed, name),
        };
        PUSH(&out, compile_error_from_lower_error(refusal));
    }
    return out;
}
