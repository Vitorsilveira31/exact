// contract/cli/src/watch.rs
#include "driver.h"

static const struct slice WATCH_HANDLERS_1[] = {TEXT("press"), TEXT("input"), TEXT("navigate")};
const struct slice_list WATCH_HANDLERS = {(void *)WATCH_HANDLERS_1, 3, 0};

// watch.rs:70-79
struct compile_error watch_refusal(struct slice id, struct slice message, struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("watch"), .id = id, .message = message, .span = span};
}

// watch.rs:270-293
bool watch_check_app_sources(const struct ast_file *file, const struct plan *plan,
                             const struct sources_sources *sources, struct compile_error_list *error) {
    struct slice_list names = queries_app_source_names(plan);
    // The sites are computed on the first name only, as the Rust's lazy cell does.
    struct slice_syntax_span_map sites = {};
    if (names.count) {
        struct ast_file copy = ast_file_clone(file);
        sites = scope_source_sites(&copy);
    }
    struct compile_error_list errors = {};
    EACH (name, names) {
        struct syntax_span *found = slice_syntax_span_map_get(sites, *name);
        struct syntax_span site = found ? *found : file->components.at[0].span;
        struct syntax_span *named = syntax_span_syntax_span_map_get(file->names.sources, site);
        struct syntax_span span = named ? *named : site;
        struct compile_error refused =
            watch_refusal(TEXT("contract-typescript-unsupported"),
                          format("The watch entry cannot run `app.ts` to answer `{}`. Move this call to the "
                                 "phone or use Contract "
                                 "state or bundled data on the watch.",
                                 *name),
                          span);
        PUSH(&errors, sources_sources_resolve(sources, refused));
    }
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}
