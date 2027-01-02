// session/verify/src/properties.rs; allocations are owned by the caller's session arena.
#ifndef EXACT_VERIFY_PROPERTIES_H
#define EXACT_VERIFY_PROPERTIES_H
#include "../cli-verify.h"
#include "../cli-verify-exact-state.h"
#include "../../syntax/syntax.h"
#include "properties-arrival.h"
#include "properties-cert-footprint.h"
#include "properties-cert-linear-producer.h"
struct verify_app;
struct verify_walk;
struct verify_state;
struct json verify_property_unknown_claim(const struct property_decl *, struct slice, struct slice);
struct verify_property_slot_binding { struct slice logical_slot, observed_slot; };
LIST(verify_property_slot_binding_list, struct verify_property_slot_binding);
struct verify_property_site {
    const struct ast_component *component;
    const struct property_decl *property;
    struct slice instance_id;
    uint32_t matching_instances;
    bool slot_scope_complete;
    struct verify_property_slot_binding_list slot_bindings;
    struct slice_list eligible_action_keys;
};
LIST(verify_property_site_list, struct verify_property_site);
void verify_named_properties(struct verify_app *, const struct verify_walk *,
                             const struct verify_property_site_list *,
                             const struct property_arrival_provenance_list *,
                             const struct ast_file *, const struct expanded *,
                             struct property_cert_linear_session *, struct json *);
bool verify_property_replay_state(struct verify_app *, const struct verify_walk *,
                                  const struct verify_state *, struct verify_state *,
                                  struct slice *checkpoint, struct slice *error);
#endif
