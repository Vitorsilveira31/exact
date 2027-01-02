// session/verify/src/lib.rs::walked and session/src/startup.rs::SuitePlan::module_worker
#include "verify_providers.h"

#include "../../base/file.h"
#include "../../core-plan/core-plan.h"
#include "verify_process.h"

static bool verify_provider_is_file(struct slice path, bool *out, struct slice *error) {
    struct file_information information = {};
    struct file_error io = {};
    if (!file_status(path, &information, &io)) {
        if (io.kind == FILE_NOT_FOUND) {
            *out = false;
            return true;
        }
        *error = format("{}: {}", path, io.text);
        return false;
    }
    *out = information.kind == FILE_REGULAR;
    return true;
}

static bool verify_provider_has_process_transport(const struct verify_world_carrier *process) {
    return process && process->ask && process->receive;
}

bool verify_world_provider_new(const struct verify_world_provider_options *options,
                               struct verify_world **out,
                               enum verify_world_provider_kind *kind,
                               struct slice *error) {
    if (!out || !kind || !error)
        return false;
    *out = nullptr;
    *kind = VERIFY_WORLD_PROVIDER_NONE;
    *error = (struct slice){};

    if (!options || !options->plan) {
        *error = TEXT("the verification world needs an app plan");
        return false;
    }

    bool has_app_calls = queries_has_app_sources(options->plan);
    if (has_app_calls && options->built_host) {
        *error = TEXT("a host's build of an engine with app calls is not walked: walk it as the session builds it");
        return false;
    }
    if (!has_app_calls) {
        *out = verify_world_new(nullptr);
        return true;
    }
    if (options->answers) {
        if (!options->answers->answer && !options->answers->issued) {
            *error = TEXT("the supplied Answers provider has no answer handler");
            return false;
        }
        *out = verify_world_new(options->answers);
        *kind = VERIFY_WORLD_PROVIDER_ANSWERS;
        return true;
    }
    if (!options->app.length) {
        *error = TEXT("the verification world needs an app directory to select a carrier");
        return false;
    }

    struct slice app_ts = path_join(options->app, TEXT("app.ts"));
    struct slice data_manifest = path_join(options->app, TEXT("data/Cargo.toml"));
    bool has_app_ts = false, has_data_crate = false;
    if (!verify_provider_is_file(app_ts, &has_app_ts, error)
        || !verify_provider_is_file(data_manifest, &has_data_crate, error)) {
        *kind = VERIFY_WORLD_PROVIDER_SELECTION_REFUSED;
        return false;
    }

    // Rust selects Module::TypeScript only when app.ts exists and no data crate
    // takes ownership of app-source calls. C23 has no hostless Script runner yet.
    if (has_app_ts && !has_data_crate) {
        struct slice source = {};
        struct file_error io = {};
        if (!file_read_text(app_ts, &source, &io)) {
            *error = format("read app.ts: {}", io.text);
            return false;
        }
        *kind = VERIFY_WORLD_PROVIDER_SCRIPT_UNAVAILABLE;
        *error = TEXT("app.ts selects the desktop TypeScript worker, but C23 has no hostless .ibc compiler or Script runtime");
        return false;
    }

    // A prepared callback transport remains injectable. Otherwise, build the
    // app's carrier, spawn it over POSIX pipes, and transfer its owner to World.
    if (verify_provider_has_process_transport(options->process)) {
        *out = verify_world_new(options->process);
        *kind = VERIFY_WORLD_PROVIDER_PROCESS;
        return true;
    }
    struct verify_world_process_prepared prepared =
        verify_world_process_prepare(options->app, options->checkout);
    if (prepared.kind == VERIFY_WORLD_PROCESS_MODULE_ABSENT) {
        *kind = VERIFY_WORLD_PROVIDER_PROCESS_MODULE_ABSENT;
        *error = prepared.reason;
        return false;
    }
    if (prepared.kind == VERIFY_WORLD_PROCESS_BUILD_REFUSED) {
        *kind = VERIFY_WORLD_PROVIDER_PROCESS_BUILD_REFUSED;
        *error = prepared.reason;
        return false;
    }
    if (prepared.kind == VERIFY_WORLD_PROCESS_START_REFUSED) {
        *kind = VERIFY_WORLD_PROVIDER_PROCESS_START_REFUSED;
        *error = prepared.reason;
        return false;
    }
    *out = prepared.world;
    *kind = VERIFY_WORLD_PROVIDER_PROCESS;
    return *out != nullptr;
}
