// session/verify/src/{walk.rs,properties.rs}; bridge walk state to named-property sites.
// Include after walk.inc, where its session-private structs and replay functions are defined.
#include "properties-sites.h"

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
    struct property_cert_linear_session linear_session = properties_cert_linear_session_new();
    verify_named_properties(app, walk, &sites, app->file,
                            app->expanded, &linear_session, properties);
    return true;
}

// The evaluator and property runtime dereference walk-private state types, so include
// both in this translation unit only. Do not compile either .c file separately.
#include "properties-eval.inc"
#include "properties.inc"
#include "properties.c"
