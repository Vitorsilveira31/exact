// contract/cli/src/declaration/permissions.rs
#include "../driver.h"

struct permissions_reads {
    struct json_list permissions;
    struct slice target;
};

// The permission with the name `name`, the first one that has it.
static const struct json *permissions_find(struct json_list permissions, struct slice name) {
    for (uint32_t i = 0; i < permissions.count; i++) {
        struct json value = json_member(&permissions.at[i], TEXT("name"));
        struct slice text;
        if (json_is_text(&value, &text) && slice_equal(text, name))
            return &permissions.at[i];
    }
    return nullptr;
}

// The permissions `name`'s state reads on the target, each with its step.
static struct slice_slice_pair_list permissions_reads_of(void *context, struct slice name) {
    const struct permissions_reads *reads = context;
    struct slice_slice_pair_list out = {};
    const struct json *p = permissions_find(reads->permissions, name);
    if (!p)
        return out;
    struct json granted = json_member(p, TEXT("grantedBy"));
    struct slice by;
    if (json_is_text(&granted, &by) && !slice_equal(by, name))
        PUSH(&out, ((struct slice_slice_pair){by, format("`{}` is granted by `{}`", name, by)}));
    struct json requires = json_member(p, TEXT("requires"));
    struct json required = json_member(&requires, reads->target);
    struct json_list *list = json_is_array(&required);
    for (uint32_t i = 0; list && i < list->count; i++) {
        struct slice r;
        if (json_is_text(&list->at[i], &r) && !slice_equal(r, name))
            PUSH(&out,
                 ((struct slice_slice_pair){r, format("`{}` requires `{}` on {}", name, r, reads->target)}));
    }
    return out;
}

// permissions.rs:11-48
bool permissions_acyclic(struct json_list permissions, struct slice *error) {
    struct slice_list targets = {};
    for (uint32_t i = 0; i < permissions.count; i++) {
        struct json requires = json_member(&permissions.at[i], TEXT("requires"));
        const struct slice_json_map *by = json_is_object(&requires);
        for (uint32_t j = 0; by && j < by->count; j++)
            PUSH(&targets, by->at[j].key);
    }
    SORT(&targets, slice_order);
    DEDUP(&targets, slice_order);
    // `grantedBy` alone, on every target.
    if (!targets.count)
        PUSH(&targets, TEXT(""));
    for (uint32_t t = 0; t < targets.count; t++) {
        struct permissions_reads context = {permissions, targets.at[t]};
        for (uint32_t i = 0; i < permissions.count; i++) {
            struct json name_value = json_member(&permissions.at[i], TEXT("name"));
            struct slice name;
            if (!json_is_text(&name_value, &name))
                continue;
            struct slice_list names = {}, steps = {};
            struct slice_list_option cycle =
                permissions_cycle(name, permissions_reads_of, &context, &names, &steps);
            if (cycle.some) {
                *error = format("the declared permissions' states rest on each other: {}",
                                slice_join(cycle.value, TEXT(", and ")));
                return false;
            }
        }
    }
    return true;
}

// permissions.rs:52-73
struct slice_list_option permissions_cycle(struct slice name,
                                           struct slice_slice_pair_list (*reads)(void *context, struct slice),
                                           void *context, struct slice_list *names,
                                           struct slice_list *steps) {
    PUSH(names, name);
    struct slice_slice_pair_list next_steps = reads(context, name);
    for (uint32_t i = 0; i < next_steps.count; i++) {
        struct slice next = next_steps.at[i].first;
        struct slice step = next_steps.at[i].second;
        uint32_t at = 0;
        while (at < names->count && !slice_equal(names->at[at], next))
            at++;
        if (at < names->count) {
            struct slice_list found = {};
            for (uint32_t k = at; k < steps->count; k++)
                PUSH(&found, steps->at[k]);
            PUSH(&found, step);
            return (struct slice_list_option){true, found};
        }
        PUSH(steps, step);
        struct slice_list_option found = permissions_cycle(next, reads, context, names, steps);
        if (found.some)
            return found;
        POP(steps);
    }
    POP(names);
    return (struct slice_list_option){};
}
