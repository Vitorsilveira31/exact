// contract/lower/src/root_names.rs
#include "lower.h"

// root_names.rs:6-12
struct slice_size_map root_names_first(struct slice_list names) {
    struct slice_size_map index = {};
    for (uint32_t i = 0; i < names.count; i++) {
        bool fresh;
        size_t *first = slice_size_map_entry(&index, names.at[i], &fresh);
        if (fresh)
            *first = i;
    }
    return index;
}

// root_names.rs:16-26
struct slice_size_size_result_map root_names_slots(const struct ast_component *root) {
    struct slice_list mutations = {};
    EACH (mutation, root->mutations)
        PUSH(&mutations, mutation->name);
    struct slice_list states = {};
    EACH (state, root->states)
        PUSH(&states, state->name);

    struct slice_size_size_result_map index = {};
    EACH (entry, root_names_first(mutations))
        slice_size_size_result_map_put(&index, entry->key,
                                       (struct size_size_result){.ok = false, .error = entry->value});
    EACH (entry, root_names_first(states))
        slice_size_size_result_map_put(&index, entry->key,
                                       (struct size_size_result){.ok = true, .value = entry->value});
    return index;
}
