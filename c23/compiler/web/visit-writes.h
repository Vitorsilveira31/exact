#ifndef COMPILER_WEB_VISIT_WRITES_H
#define COMPILER_WEB_VISIT_WRITES_H
#include "address-check.h"

enum address_kind {
    ADDRESS_ROUTE,
    ADDRESS_COMMAND,
    ADDRESS_RESOURCE,
    ADDRESS_MUTATION,
    ADDRESS_PROPERTY,
};

struct address_sink {
    enum address_kind kind;
    uint32_t owner, target;
    size_t pc;
    struct str_id name;
    uint32_t vertex;
};
LIST(address_sinks, struct address_sink);

struct address_action {
    uint32_t params;
    struct u32_u32_map captures;
};

struct address_graph {
    const struct plan *plan;
    uint32_t derives, arms, clean;
    struct address_action *actions;
    struct u32_list_list edges;
    struct address_sinks sinks;
    struct u32_u32_set_map url_args;
};

bool address_walk(struct address_graph *graph, struct slice *error);
#endif
