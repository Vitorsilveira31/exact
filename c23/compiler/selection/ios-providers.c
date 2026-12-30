// modules/schema/src/local.rs and local/apple.rs. Verify stored plans before generating Swift decoders.
#include "ios-providers.h"
#include "apk-resources.h"
#include "../base/file.h"
#include <stdlib.h>

static struct slice digest(struct slice source) {
    struct u8_x32 hash = sha256(source);
    return hex_text(hash.at, sizeof hash.at);
}

struct slice ios_sdk_root(struct slice package) {
    const char *root = getenv("EXACT_ROOT");
    struct slice name;
    if (!slice_strip_prefix(package, TEXT("@exact/"), &name))
        return (struct slice){};
    return path_join(root ? slice_of(root) : TEXT("."), format("modules/packages/{}", name));
}

bool ios_linked_slice(const struct plan *plan, struct slice id, struct module_schema *schema,
                      struct slice declaration, struct slice *error) {
    struct slice hash = digest(declaration);
    struct slice_set selected = {}, streams = {};
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), id))
            continue;
        struct slice name = plan_str(plan, row->declared);
        struct slice part = {};
        bool live = false;
        EACH (op, schema->operations)
            if (slice_equal(op->name, name))
                part = op->slice;
        EACH (stream, schema->streams) {
            if (slice_equal(stream->name, name)) {
                live = true;
                part = stream->slice;
                slice_set_add(&streams, name);
            }
        }
        if (!part.length) {
            *error = format("{} has no provider for {}", id, name);
            return false;
        }
        struct slice pin = format("schema:{}:{}", part, hash);
        if (row->send == live || row->live != live || !slice_equal(plan_str(plan, row->request), pin)) {
            *error = format("Recompile {} with the installed {} schema", id, part);
            return false;
        }
        slice_set_add(&selected, part);
    }
    struct module_schema result = *schema;
    result.slices = (struct slice_decl_list){};
    result.operations = (struct operation_decl_list){};
    result.streams = (struct stream_decl_list){};
    result.views = (struct view_decl_list){};
    EACH (part, schema->slices)
        if (slice_set_has(selected, part->name))
            PUSH(&result.slices, *part);
    if (!result.slices.count) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    EACH (op, schema->operations)
        if (slice_set_has(selected, op->slice))
            PUSH(&result.operations, *op);
    EACH (stream, schema->streams)
        if (slice_set_has(streams, stream->name))
            PUSH(&result.streams, *stream);
    *schema = result;
    return true;
}

static bool sources(struct ios_sdk *sdk, struct slice *error) {
    if (sdk->sources.count)
        return true;
    struct slice_set paths = {};
    EACH (slice, sdk->schema.slices) {
        bool found = false;
        EACH (item, slice->contributions) {
            if (item->kind != BUNDLE_CONTRIBUTION_ADAPTER_SOURCES
                || item->adapter_sources.target != MODULES_TARGET_IOS)
                continue;
            EACH (path, item->adapter_sources.paths)
                slice_set_add(&paths, *path);
            found = true;
        }
        if (!found) {
            *error = format("No {} provider for ios", sdk->schema.package_id);
            return false;
        }
    }
    sdk->sources = (struct slice_list){paths.at, paths.count, paths.room};
    return true;
}

bool ios_linked_providers(struct slice app, const struct plan *plan, struct module_schema_list *schemas,
                          struct slice_slice_map *digests, struct builder *sdk_files, struct slice *error) {
    struct slice_set seen = {};
    EACH (package, apk_package_extensions(plan)) {
        struct slice id = package->value;
        struct slice key = local_provider_interface(id);
        if (!slice_starts(id, TEXT("local/")) || slice_starts(key, TEXT("local/"))
            || slice_equal(id, MAPS_PROVIDER) || !slice_set_add(&seen, id))
            continue;
        struct ios_sdk sdk = {};
        bool swift = slice_equal(key, MEDIA_PACKAGE_ID) || slice_equal(key, NOTIFICATIONS);
        if (swift)
            TRY(ios_sdk_media(app, plan, id, &sdk, error));
        else if (slice_equal(key, CLIPBOARD_PACKAGE_ID) || slice_equal(key, BROWSER_PACKAGE_ID)
                 || slice_equal(key, SCANNER_PACKAGE_ID) || slice_equal(key, WEBVIEW_PACKAGE_ID))
            TRY(ios_sdk_views(app, plan, id, &sdk, error));
        else
            TRY(ios_sdk_ops(app, plan, id, &sdk, error));
        TRY(sources(&sdk, error));
        // Only compiled package declarations supply paths to the build.
        struct slice name;
        if (!slice_equal(sdk.schema.package_id, key)
            || !slice_strip_prefix(sdk.schema.package_id, TEXT("@exact/"), &name)) {
            *error = format("Expected {} provider, got {}", key, sdk.schema.package_id);
            return false;
        }
        struct slice base = ios_sdk_root(key);
        if (swift) {
            base = path_join(base, TEXT("swift"));
            name = path_join(name, TEXT("swift"));
        }
        put_format(sdk_files, "IOS_SDK_SOURCES_{} :=", names_pascal_slug(sdk.schema.package_id));
        EACH (path, sdk.sources) {
            struct u8_list contents;
            struct file_error io;
            if (!file_read(path_join(base, *path), &contents, &io)) {
                *error = format("{} needs {} ({}). Reinstall the Apple toolchain.", key, *path, io.text);
                return false;
            }
            slice_slice_map_put(digests, format("{}/{}", key, *path), digest(text_of_bytes(contents)));
            put_format(sdk_files, " {}/{}", name, *path);
        }
        put_text(sdk_files, "\n");
        PUSH(schemas, sdk.schema);
    }
    return true;
}
