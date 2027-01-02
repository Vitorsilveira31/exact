// Inputs::carrier and rust::crates/settings for the generated carrier package.
#ifndef EXACT_SELECTION_VERIFY_PROCESS_CARRIER_INPUTS_H
#define EXACT_SELECTION_VERIFY_PROCESS_CARRIER_INPUTS_H

#include "verify_process_carrier_toml.h"

struct verify_carrier_inputs {
    struct slice data, tree, lock_folder;
    struct slice manifest, exact_lock, app_lock;
    bool has_app_lock;
    struct slice_set crates, files;
};

bool verify_carrier_inputs_new(const struct verify_carrier_module *module, struct slice tree,
                               struct slice generated_manifest,
                               struct verify_carrier_inputs *out, struct slice *error);
bool verify_carrier_inputs_digest(const struct verify_carrier_inputs *inputs, struct slice source,
                                  struct slice *out, struct slice *error);

#endif
