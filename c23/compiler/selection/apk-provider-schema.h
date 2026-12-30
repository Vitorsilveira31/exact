#ifndef COMPILER_SELECTION_APK_PROVIDER_SCHEMA_H
#define COMPILER_SELECTION_APK_PROVIDER_SCHEMA_H
#include "apk-providers.h"

#define APK_SOURCE(name) ((struct slice){name, sizeof name})
#define APK_FIELD(name, ty, optional, doc) ((struct field_decl){TEXT(name), ty, optional, TEXT(doc)})

static inline struct type_ref apk_named(struct slice name) {
    return (struct type_ref){.kind = TYPE_REF_NAMED, .named = {name}};
}

static inline struct type_ref apk_optional(struct type_ref inner) {
    return (struct type_ref){.kind = TYPE_REF_OPTION, .option = {BOX(inner)}};
}

static inline struct provider_decl apk_provider(struct slice name, struct slice binding,
                                                 enum receipt_class receipt) {
    struct target_support support = {
        .target = MODULES_TARGET_ANDROID,
        .supported = true,
        .binding = {true, binding},
        .receipt_class = receipt,
    };
    return (struct provider_decl){
        .name = name,
        .default_for_targets = LIST_OF(struct modules_target_list, MODULES_TARGET_ANDROID),
        .targets = LIST_OF(struct target_support_list, support),
    };
}

static inline struct bundle_contribution apk_sources(enum modules_target target, struct slice_list paths) {
    return (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_ADAPTER_SOURCES, .adapter_sources = {target, paths}};
}

static inline struct slice apk_declaration_digest(struct slice declaration) {
    struct u8_x32 digest = sha256(declaration);
    return hex_text(digest.at, sizeof digest.at);
}

bool apk_reminders(const struct plan *plan, struct slice id, struct module_schema *out, struct slice *error);
bool apk_scanner(const struct plan *plan, struct module_schema *out, struct slice *error);
bool apk_map_schema(enum level level, struct module_schema *out, struct slice *error);

static inline uint32_t apk_map_source_count(enum level level) {
    return 1 + (level != LEVEL_CAMERA) + (level == LEVEL_POINTS || level == LEVEL_POINTS_AND_USER);
}
#endif
