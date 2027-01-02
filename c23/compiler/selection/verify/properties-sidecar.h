// contract/cli/src/properties.rs; parsed values remain in the caller's session arena.
#ifndef EXACT_VERIFY_PROPERTIES_SIDECAR_H
#define EXACT_VERIFY_PROPERTIES_SIDECAR_H
#include "../../syntax/syntax.h"
struct property_sidecar_result { bool ok, missing; struct property_decl_list properties; struct slice error; };
struct property_sidecar_result properties_sidecar_read(struct slice app_directory);
struct property_decl_ref { const struct ast_component *component; const struct property_decl *property; };
LIST(property_decl_ref_list, struct property_decl_ref);
void properties_declarations_add(struct property_decl_ref_list *, const struct ast_component *,
                                 const struct property_decl_list *);
void properties_declarations_sidecar(struct property_decl_ref_list *, const struct ast_component *,
                                     const struct property_decl_list *);
#endif
