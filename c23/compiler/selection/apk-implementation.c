// modules/schema/src/local/release.rs
#include "apk-implementation.h"
#include "../base/outside.h"

static bool rust_selected(const struct module_schema *schema, enum modules_target target) {
    EACH (slice, schema->slices) {
        EACH (c, slice->contributions) {
            if (c->kind != BUNDLE_CONTRIBUTION_ADAPTER_SOURCES || c->adapter_sources.target != target)
                continue;
            EACH (path, c->adapter_sources.paths)
                if (slice_equal(*path, RUST_ENTRY))
                    return true;
            break;
        }
    }
    return false;
}

static bool android_manifest(struct slice app, struct slice_option *xml, struct slice *error) {
    struct file_information info;
    struct file_error failure;
    if (!file_status(path_join(app, TEXT("android/AndroidManifest.xml")), &info, &failure)) {
        if (failure.kind == FILE_NOT_FOUND) {
            *xml = (struct slice_option){};
            return true;
        }
        *error = failure.text;
        return false;
    }
    struct slice dir, file;
    TRY(local_child(app, TEXT("android"), &dir, error));
    TRY(local_child(dir, TEXT("AndroidManifest.xml"), &file, error));
    struct u8_list bytes;
    if (!file_read(file, &bytes, &failure)) {
        *error = failure.text;
        return false;
    }
    *xml = (struct slice_option){true, text_of_bytes(bytes)};
    return true;
}

// Local crates can be siblings of the app. Keep their names independent of the checkout.
static struct slice relative(struct slice app, struct slice file) {
    struct slice_option inside = path_strip_prefix(file, app);
    if (inside.some)
        return inside.value;
    struct path_component_list base = path_components(app), target = path_components(file);
    uint32_t common = 0;
    while (common < base.count && common < target.count &&
           base.at[common].kind == target.at[common].kind &&
           slice_equal(base.at[common].text, target.at[common].text))
        common++;
    struct path_component_list path = {};
    for (uint32_t i = common; i < base.count; i++)
        PUSH(&path, {PATH_PARENT, TEXT("..")});
    for (uint32_t i = common; i < target.count; i++)
        PUSH(&path, target.at[i]);
    return path_of(path);
}

static int by_path(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

static struct slice finish(struct sha256 *hash) {
    struct u8_x32 result = sha256_finish(hash);
    return hex_text(result.at, sizeof result.at);
}

static bool implementation(struct slice app, struct slice root, struct slice_list files,
                           struct slice_set library, enum modules_target target,
                           struct slice *digest, struct slice *error) {
    struct sha256 hash = sha256_start();
    struct slice provider = path_join(root, modules_target_as_str(target));
    struct slice shared = path_join(root, TEXT("apple"));
    // Workspace files come first. The library also records empty folders and dangling links.
    struct slice_list others = {};
    EACH (path, library)
        if (!path_is_file(*path))
            PUSH(&others, *path);
    SORT(&others, by_path);
    EXTEND(&files, others);
    EACH (file, files) {
        bool in_library = slice_set_has(library, *file);
        if (!in_library && !path_starts_with(*file, provider)
            && !(modules_target_is_apple(target) && path_starts_with(*file, shared)))
            continue;
        struct slice name = relative(app, *file);
        if (!text_is_utf8(name)) {
            *error = TEXT("module path is not UTF-8");
            return false;
        }
        name = slice_replace(name, TEXT("\\"), TEXT("/"));
        struct slice link;
        if (in_library && file_read_link(*file, &link, nullptr)) {
            struct builder joined = {};
            put(&joined, name);
            put_byte(&joined, 0);
            put(&joined, lossy_utf8(link.at, link.length));
            name = built(&joined);
        }
        uint8_t length[8];
        for (uint32_t i = 0; i < 8; i++)
            length[7 - i] = (uint8_t)((uint64_t)name.length >> (8 * i));
        sha256_add(&hash, (struct slice){(const char *)length, sizeof length});
        sha256_add(&hash, name);
        if (path_is_directory(*file)) {
            sha256_add(&hash, TEXT("folder\0"));
        } else if (!in_library || path_is_file(*file)) {
            struct u8_list bytes;
            struct file_error failure;
            if (!file_read(*file, &bytes, &failure)) {
                *error = format("{}: {}", *file, failure.text);
                return false;
            }
            struct u8_x32 content = sha256(text_of_bytes(bytes));
            sha256_add(&hash, (struct slice){(const char *)content.at, sizeof content.at});
        }
    }
    *digest = finish(&hash);
    return true;
}

struct slice mobile_projection(struct slice digest, const struct local_interface *unit) {
    struct json defaults = json_object(), origins = json_object();
    EACH (view, unit->defaults) {
        struct json props = json_object();
        EACH (prop, view->value)
            json_set(&props, prop->key, prop->value);
        json_set(&defaults, view->key, props);
    }
    EACH (origin, unit->origins)
        json_set(&origins, origin->key, json_text(origin->value));
    struct u8_x32 hash = sha256(json_print(JSON_LIST(json_text(digest), defaults, origins)));
    return hex_text(hash.at, sizeof hash.at);
}

bool mobile_implementation(struct slice app, struct slice package, const struct plan *plan,
                           enum modules_target target, struct local_interface *unit, struct slice *digest,
                           bool *uses_swift_sdk, struct slice *error) {
    struct modules_target_list targets = LIST_OF(struct modules_target_list, target);
    struct local_interface_slice_list_pair inputs;
    TRY(workspace_read_inputs(app, package, targets, &inputs, error));
    TRY(local_check_operation_modes(plan, &inputs.first.schema, error));
    struct slice slug;
    TRY(local_slug(package, &slug, error));
    struct slice root = path_join(path_join(app, TEXT("modules")), slug);
    if (uses_swift_sdk) {
        struct slice sdk = path_join(path_join(root, modules_target_as_str(target)), TEXT("SDK"));
        EACH (file, inputs.second)
            *uses_swift_sdk |= path_starts_with(*file, sdk);
    }
    struct slice_set library = {};
    if (rust_selected(&inputs.first.schema, target))
        TRY(rust_inputs(root, &library, error));
    *unit = inputs.first;
    return implementation(app, root, inputs.second, library, target, digest, error);
}

bool apk_implementation(struct slice app, struct slice package, const struct plan *plan,
                        struct module_schema *schema, struct slice *digest, struct slice *error) {
    struct slice_option approvals;
    TRY(android_manifest(app, &approvals, error));
    struct slice code;
    struct local_interface unit;
    TRY(mobile_implementation(app, package, plan, MODULES_TARGET_ANDROID, &unit, &code, nullptr, error));
    if (approvals.some) {
        struct sha256 hash = sha256_start();
        sha256_add(&hash, code);
        sha256_add(&hash, approvals.value);
        code = finish(&hash);
    }
    *digest = mobile_projection(code, &unit);
    *schema = unit.schema;
    return true;
}
