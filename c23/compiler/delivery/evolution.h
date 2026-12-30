// delivery/src/evolution.rs
#ifndef COMPILER_DELIVERY_EVOLUTION_H
#define COMPILER_DELIVERY_EVOLUTION_H
#include "../base/common.h"

struct delivery_format {
    uint32_t format_version;
    struct slice core_digest, mask;
    struct slice_slice_map optional_table_digests;
};
struct delivery_range {
    uint32_t min_reader_version, written_version;
};
struct delivery_collection {
    bool sourced;
    uint64_t shape_digest;
    struct delivery_range shape;
    struct delivery_range *outbox_ops;
};
MAP(delivery_collections, struct slice, struct delivery_collection, slice_order);
struct delivery_evolution {
    struct delivery_collections collections;
    struct delivery_range byte_store;
    struct delivery_range *game_save;
};

bool delivery_parse_format(const struct json *input, bool host, struct delivery_format *out,
                           struct slice *error);
bool delivery_check_plan_format(const struct delivery_format *host, const struct delivery_format *bundle,
                                struct slice *error);
bool delivery_parse_evolution(const struct json *input, struct delivery_evolution *out, struct slice *error);
bool delivery_range_reads(struct delivery_range range, uint32_t version);
bool delivery_check_beta_ota_evolution(const struct delivery_evolution *recovery,
                                       const struct delivery_evolution *candidate, struct slice *error);
bool delivery_check_ga_ota_evolution(const struct delivery_evolution *staged,
                                     const struct delivery_evolution *active,
                                     const struct delivery_evolution *candidate, bool *used_staged,
                                     struct slice *error);
#endif
