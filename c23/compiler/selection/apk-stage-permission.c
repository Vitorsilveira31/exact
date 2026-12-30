#include "apk-stage-permission.h"
#include "apk-provider-schema.h"
#include "apk-stage-media.h"
#include "apk-stage-personal.h"
#include "apk-stage-system.h"

static void optional_fields(struct field_decl_list fields) {
    EACH(field, fields) {
        if (field->optional && field->ty.kind != TYPE_REF_OPTION)
            field->ty = apk_optional(field->ty);
        field->optional = false;
    }
}

bool apk_stage_granted(const struct apk_stage_context *s, struct slice id, struct module_schema *schema,
                       struct slice_list *permissions, struct slice *error) {
    *schema = (struct module_schema){};
    *permissions = (struct slice_list){};
    const struct plan *plan = s->plan;
    struct slice pkg = local_provider_interface(id);
    if (slice_equal(pkg, CLIPBOARD_PACKAGE_ID) || slice_equal(pkg, CONTACTS_PACKAGE_ID)) {
        TRY(apk_stage_personal_schema(plan, id, schema, error));
    } else if (slice_equal(pkg, NOTIFICATIONS)) {
        TRY(apk_reminders(plan, id, schema, error));
    } else if (slice_equal(pkg, SCANNER_PACKAGE_ID)) {
        TRY(apk_scanner(plan, schema, error));
    } else if (slice_equal(pkg, MEDIA_PACKAGE_ID)) {
        TRY(apk_stage_media_schema(plan, id, schema, error));
    } else {
        TRY(apk_stage_system_schema(plan, id, schema, error));
    }

    bool films = false;
    EACH(part, schema->slices)
        films |= slice_equal(schema->package_id, MEDIA_PACKAGE_ID) && slice_equal(part->name, VIDEO);
    EACH(part, schema->slices) {
        EACH(c, part->contributions) {
            if (c->kind != BUNDLE_CONTRIBUTION_ANDROID_PERMISSION) continue;
            struct slice name = c->android_permission.name;
            if (!permissions->count || (films && !slice_list_has(*permissions, name)))
                PUSH(permissions, name);
        }
        EACH(grant, part->grants) {
            if (grant->kind == GRANT_SPEC_CAPABILITY && !local_approves(&s->config, grant->capability.name)) {
                *error = format("Add {} to app.json grants for {}", grant->capability.name, id);
                return false;
            }
        }
    }
    struct json explanations = json_member(&s->config, TEXT("permissions"));
    EACH(permission, *permissions) {
        struct json value = json_member(&explanations, *permission);
        if (value.kind != JSON_STRING || !slice_trim(value.string).length) {
            *error = format("Explain {} in app.json permissions for {}", *permission, id);
            return false;
        }
    }

    EACH(shape, schema->shapes) optional_fields(shape->fields);
    EACH(op, schema->operations) optional_fields(op->args);
    return true;
}

bool apk_stage_permitted(const struct apk_stage_context *s, struct slice id, struct module_schema *schema,
                         struct slice *permission, struct slice *error) {
    struct slice_list permissions = {};
    TRY(apk_stage_granted(s, id, schema, &permissions, error));
    if (!permissions.count) {
        *error = format("Missing permission declaration in {}", id);
        return false;
    }
    *permission = permissions.at[permissions.count - 1];
    return true;
}
