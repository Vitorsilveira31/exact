// contract/cli/src/module_targets.rs, web/src/modules.rs
#include "module-packages.h"
#include "../modules/modules.h"
#include "../base/file.h"

static void declaration(struct slice_slice_set_map *used, struct slice digest, struct slice part) {
    struct slice_set *slices = slice_slice_set_map_get(*used, digest);
    if (!slices) {
        slice_slice_set_map_put(used, digest, (struct slice_set){});
        slices = slice_slice_set_map_get(*used, digest);
    }
    slice_set_add(slices, part);
}

static struct slice_slice_set_map declarations(const struct plan *plan, struct slice package) {
    struct slice_slice_set_map used = {};
    EACH (row, plan->modules) {
        if (!slice_equal(local_provider_interface(plan_str(plan, row->package)), package))
            continue;
        struct slice request, digest, part;
        if (slice_strip_prefix(plan_str(plan, row->request), TEXT("schema:"), &request)
            && slice_split_once(request, TEXT(":"), &part, &digest))
            declaration(&used, digest, part);
    }
    EACH (view, plan->views) {
        struct slice id = plan_str(plan, view->package);
        if (!slice_equal(local_provider_interface(id), package))
            continue;
        struct slice extension = plan_str(plan, view->extension), prefix, part, digest = {};
        if (slice_equal(id, MAPS_PROVIDER)) {
            prefix = level_prefix(level_from_extension(extension));
            part = TEXT("core");
        } else {
            const struct standard_view *standard = local_standard_view(id);
            if (!standard)
                continue;
            part = standard->slice;
            prefix = standard_view_request(standard, TEXT(""));
        }
        slice_strip_prefix(extension, prefix, &digest);
        declaration(&used, digest, part);
    }
    return used;
}

static const struct slice *compiled_text(const struct sources_sources *sources, struct slice digest) {
    if (sources)
        for (uint32_t i = 0; i < sources->texts.count && i < sources->digests.count; ++i)
            if (slice_equal(sources->digests.at[i], digest))
                return sources->texts.at + i;
    return nullptr;
}

bool web_module_config(const struct web_projection *context, struct slice package, struct slice extension,
                       struct json *configs, struct slice *error) {
    const struct json *manifest = &context->manifest->json;
    struct json packages = json_member(manifest, TEXT("packages"));
    struct json provider = json_member(&packages, package);
    struct json web = json_member(&provider, TEXT("web"));
    struct json config = json_member(manifest, TEXT("config"));
    struct json fields = json_member(&config, package);
    if (fields.kind == JSON_OBJECT) {
        struct slice_slice_set_map used = declarations(context->plan, package);
        web = json_clone(web);
        EACH (row, used) {
            const struct slice *text = compiled_text(context->sources, row->key);
            if (!text) {
                *error = format("Cannot read the compiled declaration for {}", package);
                return false;
            }
            struct json document;
            struct module_requirements requirements = {};
            TRY(json_parse(*text, &document, error));
            TRY(module_requirements_read(&document, &requirements, error));
            EACH (key, module_requirements_web_config_keys(&requirements, row->value)) {
                const struct json *value = json_get(&fields, *key);
                if (!value) {
                    *error = format("Set {} for {}", *key, package);
                    return false;
                }
                if (web.kind != JSON_NULL && web.kind != JSON_OBJECT) {
                    *error = format("Expected web settings for {} to be an object", package);
                    return false;
                }
                json_set(&web, *key, *value);
            }
        }
    }
    if (web.kind != JSON_NULL)
        json_set(configs, extension, web);
    return true;
}

// Only the provider selected at admission may supply an interface's entry point.
bool web_interface_provider(const struct web_projection *context, struct slice package,
                            struct slice extension, struct slice_slice_map *files, struct slice *error) {
    if (context->sources) {
        EACH (record, context->sources->package_admission) {
            if (!slice_equal(record->name, package) || !record->selected_provider.some)
                continue;
            const struct web_provider_slice_result *selected = &record->selected_provider.value;
            if (!selected->ok) {
                *error = selected->error;
                return false;
            }
            struct json sources = json_member(&selected->value.declaration, TEXT("sources"));
            struct json javascript = json_member(&sources, TEXT("javascript"));
            const struct json *js = json_at(&javascript, 0);
            struct slice_option parent = path_parent(selected->value.file);
            if (!js || js->kind != JSON_STRING || !parent.some)
                break;
            struct slice entry = path_join(parent.value, js->string);
            struct u8_list bytes;
            struct file_error io;
            if (!file_read(entry, &bytes, &io)) {
                *error = format("Package {} web provider {}: {}", package, entry, io.text);
                return false;
            }
            slice_slice_map_put(files, format("{}.mjs", extension), text_of_bytes(bytes));
            return true;
        }
    }
    *error = format("Package {} ({}) has no web implementation available", package, extension);
    return false;
}
