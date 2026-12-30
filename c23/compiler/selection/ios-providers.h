#ifndef COMPILER_SELECTION_IOS_PROVIDERS_H
#define COMPILER_SELECTION_IOS_PROVIDERS_H
#include "../modules/modules.h"

struct ios_sdk {
    struct module_schema schema;
    // Paths relative to the package folder, or its swift subdirectory for media and notifications.
    struct slice_list sources;
};

static inline struct provider_decl ios_provider(struct slice binding, enum receipt_class receipt) {
    struct target_support target = {
        .target = MODULES_TARGET_IOS,
        .supported = true,
        .binding = {true, binding},
        .receipt_class = receipt,
    };
    return (struct provider_decl){
        .name = TEXT("default"),
        .default_for_targets = LIST_OF(struct modules_target_list, MODULES_TARGET_IOS),
        .targets = LIST_OF(struct target_support_list, target),
    };
}

bool ios_linked_providers(struct slice app, const struct plan *plan, struct module_schema_list *schemas,
                          struct slice_slice_map *digests, struct builder *sdk_files, struct slice *error);
bool ios_linked_slice(const struct plan *plan, struct slice id, struct module_schema *schema,
                      struct slice declaration, struct slice *error);
struct slice ios_sdk_root(struct slice package);
bool ios_sdk_media(struct slice app, const struct plan *plan, struct slice id, struct ios_sdk *out,
                   struct slice *error);
bool ios_sdk_ops(struct slice app, const struct plan *plan, struct slice id, struct ios_sdk *out,
                 struct slice *error);
bool ios_sdk_views(struct slice app, const struct plan *plan, struct slice id, struct ios_sdk *out,
                   struct slice *error);
#endif
