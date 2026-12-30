// contract/types/src/owned.rs
#include "types.h"

// owned.rs:10-35
void owned_host_rows_by_placement(const struct ast_file *file, const struct types *types,
                                  const struct expanded *expanded, struct sink_sink *sink) {
    EACH (row, expanded->owned) {
        if (!slice_set_has(types->shapes.route_components, row->component))
            continue;
        const struct resource_decl *r = nullptr;
        EACH (candidate, expanded->root.resources)
            if (slice_equal(candidate->name, row->name)) {
                r = candidate;
                break;
            }
        if (!r)
            continue;
        // A device fact holds no app data and opens no request: a row of it
        // per use is allowed here as `check_children` allows it in any child.
        if (!sources_host_owned_source(r->source) || inline_device_fact(r))
            continue;
        struct slice root = file->components.at[0].name;
        struct slice name = row->component;
        struct slice resource = r->name;
        slice_split_once(r->name, TEXT("#"), &resource, nullptr);
        sink_sink_push(
            sink, type_error_new(TEXT("type-child-resource"),
                                 format("`{}` is the host's, one answer for the app, and `{}` is used here "
                                        "outside a route's `outlet`, where each use would own a row of it: "
                                        "render `{}` only through `routes`, or declare `resource {} = {}(…)` "
                                        "in `{}` and pass `{}` its value as a prop",
                                        r->source, name, name, resource, r->source, root, name),
                                 row->span));
    }
}
