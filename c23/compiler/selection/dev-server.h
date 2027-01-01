// cli/src/ops/dev/server.rs: the local HTTP development server.
#ifndef EXACT_SELECTION_DEV_SERVER_H
#define EXACT_SELECTION_DEV_SERVER_H
#include "cli-op.h"

struct dev_build_outcome {
    struct slice_list source_paths;
    bool passed;
    struct slice revision;
    struct slice summary;
    struct slice_list warnings;
    bool repeated;
};

struct dev_server;
struct dev_server *dev_server_bind(struct slice app, int64_t port, bool has_port, bool lan,
                                   struct slice *error);
struct slice dev_server_url(const struct dev_server *server);
uint16_t dev_server_port(const struct dev_server *server);
uint64_t dev_server_rebuilds(const struct dev_server *server);
struct dev_build_outcome dev_server_rebuild(struct dev_server *server);
struct dev_build_outcome dev_server_refresh(struct dev_server *server);
void dev_server_shutdown(struct dev_server *server);
#endif
