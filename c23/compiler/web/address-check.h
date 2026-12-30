#ifndef COMPILER_WEB_ADDRESS_CHECK_H
#define COMPILER_WEB_ADDRESS_CHECK_H
#include "projection.h"

struct address_graph;
bool address_stack_effect(const struct plan *plan, struct bytecode_instruction op, uint32_t *arity,
                          bool *produces);
uint32_t address_param(const struct address_graph *graph, uint32_t action, uint32_t index);
uint32_t address_scope(const struct address_graph *graph, struct u32_option arm);
void address_edge(struct address_graph *graph, uint32_t read, uint32_t write);
bool address_code(struct address_graph *graph, struct plan_code code, uint32_t params, uint32_t frame,
                  struct u32_option action, uint32_t *value, struct slice *error);
bool web_address_check(const struct plan *plan, const struct source_map *map, struct slice directory,
                       struct web_build *build, struct slice *error);
#endif
