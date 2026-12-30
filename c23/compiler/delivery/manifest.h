#ifndef COMPILER_DELIVERY_MANIFEST_H
#define COMPILER_DELIVERY_MANIFEST_H
#include "trust.h"

struct delivery_config {
    struct slice root;
    struct delivery_embedded embedded;
    struct delivery_envelope envelope;
    struct trust_state bootstrap;
    uint32_t schema_version;
};
bool delivery_read_config(struct slice config, struct delivery_config *out, struct slice *error);
bool delivery_read_bootstrap(struct slice bootstrap, struct slice assets, struct delivery_config *out,
                             struct slice *error);
#endif
