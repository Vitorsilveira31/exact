// TOML inputs and generated manifest for exact_engine_carrier::built.
#ifndef EXACT_SELECTION_VERIFY_PROCESS_CARRIER_TOML_H
#define EXACT_SELECTION_VERIFY_PROCESS_CARRIER_TOML_H

#include "verify_process_carrier_built.h"

struct verify_carrier_module {
    struct slice app, data, package, source;
};

bool verify_carrier_module_read(struct slice app, struct verify_carrier_module *out,
                                struct slice *error);
bool verify_carrier_manifest(const struct verify_carrier_module *module, struct slice checkout,
                             struct slice *out, struct slice *error);
bool verify_carrier_lock_joined(struct slice app_lock, bool has_app_lock, struct slice exact_lock,
                                struct slice *out, struct slice *error);
bool verify_carrier_lock_refusal(struct slice completed_lock, struct slice app_lock,
                                 bool has_app_lock, struct slice exact_lock,
                                 struct slice lock_manifest, struct slice cargo_error,
                                 bool has_cargo_error, struct slice *error);

#endif
