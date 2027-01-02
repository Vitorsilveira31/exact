// session/verify/src/{walk.rs,properties.rs}; bridge walk state to named-property sites.
// Include after walk.inc, where its session-private structs and replay functions are defined.
#include "properties-sites.h"

static struct slice verify_properties_action_base(struct slice key) {
    for (size_t i = 0; i < key.length; i++)
        if (key.at[i] == '#')
            return (struct slice){key.at, i};
    return key;
}

static bool verify_properties_resolve_action(const struct expanded *expanded,
                                             struct slice runtime_key,
                                             struct property_arrival_action *out) {
    if (expanded->root.actions.count != expanded->action_instances.count
        || !runtime_key.length)
        return false;
    uint32_t exact = UINT32_MAX;
    for (uint32_t i = 0; i < expanded->root.actions.count; i++) {
        if (!slice_equal(expanded->root.actions.at[i].name, runtime_key))
            continue;
        if (exact != UINT32_MAX
            && expanded->action_instances.at[exact] != expanded->action_instances.at[i])
            return false;
        exact = i;
    }
    if (exact != UINT32_MAX)
        return properties_sites_action_origin(expanded, exact, out);

    struct slice component = {}, action = runtime_key;
    for (size_t i = 0; i + 1 < runtime_key.length; i++) {
        if (runtime_key.at[i] == ':' && runtime_key.at[i + 1] == ':') {
            component = (struct slice){runtime_key.at, i};
            action = (struct slice){runtime_key.at + i + 2, runtime_key.length - i - 2};
            break;
        }
    }
    uint32_t match = UINT32_MAX, owner = UINT32_MAX;
    for (uint32_t i = 0; i < expanded->root.actions.count
                        && i < expanded->action_instances.count; i++) {
        uint32_t candidate_owner = expanded->action_instances.at[i];
        if (candidate_owner >= expanded->instances.count)
            return false;
        if (component.length
            && !slice_equal(expanded->instances.at[candidate_owner].component, component))
            continue;
        if (!slice_equal(verify_properties_action_base(expanded->root.actions.at[i].name),
                         verify_properties_action_base(action)))
            continue;
        if (owner != UINT32_MAX && owner != candidate_owner)
            return false;
        if (match != UINT32_MAX && match != i)
            return false;
        match = i;
        owner = candidate_owner;
    }
    return match != UINT32_MAX && properties_sites_action_origin(expanded, match, out);
}

static bool verify_properties_append_action(const struct expanded *expanded,
                                            struct slice_option runtime_key,
                                            struct property_arrival_action_list *actions) {
    if (!runtime_key.some)
        return true;
    struct property_arrival_action action = {};
    if (!verify_properties_resolve_action(expanded, runtime_key.value, &action))
        return false;
    for (uint32_t i = 0; i < actions->count; i++)
        if (slice_equal(actions->at[i].action_key, action.action_key)
            && slice_equal(actions->at[i].instance_id, action.instance_id))
            return true;
    PUSH(actions, action);
    return true;
}

static struct property_arrival_provenance_list
verify_properties_arrival_provenance(const struct expanded *expanded,
                                     const struct verify_walk *walk) {
    struct property_arrival_provenance_list out = {};
    for (uint32_t i = 0; i < walk->arrivals.count; i++) {
        const struct verify_arrival *arrival = &walk->arrivals.at[i];
        struct property_arrival_provenance converted = {
            .parent_state = arrival->parent,
            .target_state = arrival->target,
            .input = &arrival->input,
            .actions_complete = true,
        };
        converted.actions_complete &=
            verify_properties_append_action(expanded, arrival->actions.handler,
                                            &converted.ran_actions);
        converted.actions_complete &=
            verify_properties_append_action(expanded, arrival->actions.change_handler,
                                            &converted.ran_actions);
        PUSH(&out, converted);
    }
    return out;
}

bool verify_property_replay_state(struct verify_app *app, const struct verify_walk *walk,
                                  const struct verify_state *recorded, struct verify_state *out,
                                  struct slice *checkpoint, struct slice *error) {
    struct verify_drive_result replay = {};
    struct slice_list unanswered = walk->unanswered;
    if (!verify_drive(app, walk->world, &unanswered, &recorded->path, &replay, error))
        return false;
    if (!replay.ok) {
        if (error && !error->length)
            *error = replay.error;
        return false;
    }
    if (replay.observed.key != recorded->observed.key) {
        if (error)
            *error = TEXT("state key changed");
        return false;
    }
    *out = (struct verify_state){
        .path = recorded->path,
        .observed = replay.observed,
        .exact = replay.exact,
        .projection = replay.projection,
    };
    if (checkpoint)
        *checkpoint = replay.checkpoint;
    return true;
}

bool verify_properties_receipt(struct verify_app *app, const struct verify_walk *walk,
                               struct json *properties, struct slice *error) {
    if (!app || !app->file || !app->expanded) {
        if (error)
            *error = TEXT("named properties require the parsed app AST and successful expansion");
        return false;
    }
    struct verify_property_site_list sites = {};
    struct property_sites_result built =
        properties_sites_read_and_build(app->app, app->file, app->expanded, &sites);
    if (!built.ok) {
        if (error)
            *error = built.error;
        return false;
    }
    struct property_arrival_provenance_list provenance =
        verify_properties_arrival_provenance(app->expanded, walk);
    struct property_cert_linear_session linear_session = properties_cert_linear_session_new();
    verify_named_properties(app, walk, &sites, &provenance, app->file,
                            app->expanded, &linear_session, properties);
    return true;
}

// The evaluator and property runtime dereference walk-private state types, so include
// both in this translation unit only. Do not compile either .c file separately.
#include "properties-eval.inc"
#include "properties.inc"
#include "properties.c"
