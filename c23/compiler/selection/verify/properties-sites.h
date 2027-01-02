// session/verify/src/properties.rs; site pointers and generated keys live in the caller's session arena.
#ifndef EXACT_VERIFY_PROPERTIES_SITES_H
#define EXACT_VERIFY_PROPERTIES_SITES_H
#include "properties.h"
#include "properties-sidecar.h"
#include "../../syntax/syntax.h"

struct property_sites_result { bool ok; struct slice error; };
struct property_sites_result properties_sites_build(
    const struct ast_file *, const struct expanded *, const struct property_decl_list *,
    struct verify_property_site_list *);
struct property_sites_result properties_sites_read_and_build(
    struct slice app_directory, const struct ast_file *, const struct expanded *,
    struct verify_property_site_list *);
struct slice properties_sites_instance_id(uint32_t instance_index);
bool properties_sites_action_origin(const struct expanded *, uint32_t action_index,
                                    struct property_arrival_action *);
#endif
