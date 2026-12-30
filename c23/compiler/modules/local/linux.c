// modules/schema/src/local/linux.rs
#include "../modules.h"

// Whether the schema's one local slice is a first-party notifications slice, which needs no grant.
static bool notifications_slices(const struct module_schema *schema) {
    if (schema->slices.count == 0)
        return false;
    for (uint32_t i = 0; i < schema->slices.count; i++) {
        if (!slice_in(schema->slices.at[i].name, "local", "dismiss"))
            return false;
    }
    return true;
}

static bool has_program_arg(struct field_decl_list args) {
    EACH (arg, args) {
        if (slice_equal(arg->name, PROGRAM) && arg->ty.kind == TYPE_REF_STRING)
            return true;
    }
    return false;
}

// The Debug text of a grant list, as `{:?}` prints a `Vec<GrantSpec>`.
static struct slice grant_list_debug(struct grant_spec_list grants) {
    struct builder b = {};
    put(&b, TEXT("["));
    for (uint32_t i = 0; i < grants.count; i++) {
        const struct grant_spec *grant = &grants.at[i];
        if (i)
            put(&b, TEXT(", "));
        switch (grant->kind) {
        case GRANT_SPEC_CAPABILITY:
            put(&b, TEXT("Capability { name: "));
            put_text_debug(&b, grant->capability.name);
            put(&b, TEXT(" }"));
            break;
        case GRANT_SPEC_PATH_PREFIX:
            put(&b, TEXT("PathPrefix { capability: "));
            put_text_debug(&b, grant->path_prefix.capability);
            put(&b, TEXT(", arg: "));
            put_text_debug(&b, grant->path_prefix.arg);
            put(&b, TEXT(" }"));
            break;
        case GRANT_SPEC_URL_ORIGIN:
            put(&b, TEXT("UrlOrigin { capability: "));
            put_text_debug(&b, grant->url_origin.capability);
            put(&b, TEXT(", arg: "));
            put_text_debug(&b, grant->url_origin.arg);
            put(&b, TEXT(" }"));
            break;
        }
    }
    put(&b, TEXT("]"));
    return built(&b);
}

static bool presentation_op(const struct operation_decl *op, enum linux_access access) {
    return op->affinity == EXECUTION_AFFINITY_MAIN && op->requires_foreground && op->requires_user_activation
           && (op->result.kind == TYPE_REF_BOOL
               || (access == LINUX_ACCESS_CAMERA
                   && (op->result.kind == TYPE_REF_ID || op->result.kind == TYPE_REF_STRING)));
}

// linux.rs:11-70
bool linux_access(const struct module_schema *schema, enum linux_access *out, struct slice *error) {
    struct slice id = schema->package_id;
    if (slice_equal(id, NOTIFICATIONS) && schema->kind == MODULES_MODULE_KIND_FIRST_PARTY
        && notifications_slices(schema)) {
        *out = LINUX_ACCESS_PLAIN;
        return true;
    }
    if (slice_equal(id, CLIPBOARD_PACKAGE_ID) && schema->kind == MODULES_MODULE_KIND_FIRST_PARTY) {
        *out = LINUX_ACCESS_PLAIN;
        return true;
    }
    if (schema->slices.count != 1) {
        *error = format("{} requires a single local slice", id);
        return false;
    }
    struct grant_spec_list grants = schema->slices.at[0].grants;
    enum linux_access access;
    if (grants.count == 0) {
        *out = LINUX_ACCESS_PLAIN;
        return true;
    }
    if (grants.count != 1 || grants.at[0].kind != GRANT_SPEC_CAPABILITY) {
        *error = format("{} requires unsupported Linux grants {}", id, grant_list_debug(grants));
        return false;
    }
    struct slice name = grants.at[0].capability.name;
    if (slice_is(name, "clipboard.write")) {
        access = LINUX_ACCESS_CLIPBOARD_WRITE;
    } else if (slice_equal(name, PROCESS_RUN)) {
        EACH (op, schema->operations) {
            if (!has_program_arg(op->args)) {
                *error = format(
                    "`{}` of {} requires {}. Give it the argument `{}: string`, which the grant is compared "
                    "with",
                    op->name, id, PROCESS_RUN, PROGRAM);
                return false;
            }
        }
        EACH (st, schema->streams) {
            if (!has_program_arg(st->args)) {
                *error = format(
                    "`{}` of {} requires {}. Give it the argument `{}: string`, which the grant is compared "
                    "with",
                    st->name, id, PROCESS_RUN, PROGRAM);
                return false;
            }
        }
        *out = LINUX_ACCESS_PLAIN;
        return true;
    } else if (slice_is(name, "media.camera")) {
        access = LINUX_ACCESS_CAMERA;
    } else {
        *error = format("{} requires unsupported Linux grants {}", id, grant_list_debug(grants));
        return false;
    }
    if (access == LINUX_ACCESS_CAMERA && schema->views.count == 0) {
        *error = format("{} needs a view to receive camera frames", id);
        return false;
    }
    bool presentation = schema->operations.count > 0;
    EACH (op, schema->operations) {
        if (!presentation_op(op, access))
            presentation = false;
    }
    if (!presentation) {
        *error = format("{} needs a foreground presentation with a supported result", id);
        return false;
    }
    *out = access;
    return true;
}
