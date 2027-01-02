// contract/certify/src/vc.rs; caller owns all values in its session arena.
#ifndef EXACT_VERIFY_PROPERTIES_CERT_LINEAR_ACTIONS_H
#define EXACT_VERIFY_PROPERTIES_CERT_LINEAR_ACTIONS_H
#include "properties-cert-linear-state.h"

struct property_cert_linear_state_list { struct property_cert_linear_state *at; uint32_t count, room; };
typedef bool (*property_cert_linear_hook)(void *, const struct property_cert_linear_state *,
                                          struct slice, struct expr_list,
                                          struct property_cert_linear_budget *);
bool properties_cert_linear_exec(const struct property_cert_linear_state *,
                                 struct stmt_list, const struct property_cert_linear_env *,
                                 struct property_cert_linear_budget *,
                                 property_cert_linear_hook, void *,
                                 struct property_cert_linear_state_list *, struct slice *);

bool properties_cert_linear_pre_state(const struct ast_component *, const struct ast_action *,
                                      struct slice_list capabilities,
                                      struct property_cert_linear_state *,
                                      struct property_cert_linear_env *,
                                      struct slice *);
#endif
