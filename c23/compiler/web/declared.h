#ifndef COMPILER_WEB_DECLARED_H
#define COMPILER_WEB_DECLARED_H
#include "projection.h"

struct web_entries {
    struct slice_set known;
    struct slice_list enumerated;
    struct json_list rows;
    uint64_t concrete, limit;
    bool explicit_added, path_heads;
    struct slice_set query_shells;
};

bool web_declarations(struct web_projection *context, struct web_entries *entries, struct slice *error);
bool web_check_declared_paths(const struct plan *plan, const struct json *manifest, struct slice *error);
bool web_entries_begin(struct web_projection *context, struct web_entries *entries,
                       struct slice_slice_pair_list pages, struct slice *error);
bool web_entries_expand(struct web_projection *context, struct web_entries *entries,
                        struct slice_slice_pair_list *pages, bool last, struct slice *error);
bool web_entry_rows(struct web_projection *context, const struct web_entries *entries,
                    struct slice_slice_pair_list *pages, struct slice *error);
bool web_check_external_files(const struct web_projection *context, struct slice *error);
#endif
