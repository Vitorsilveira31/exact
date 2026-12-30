// android/tool/src/native_views.rs
#include "apk-stage-source.h"
#include "apk-implementation.h"
#include "apk-stage-activity.h"
#include "apk-stage-bindings.h"
#include "apk-stage-libraries.h"

static const struct slice api = TEXT("package exact.android.app\n\nimport exact.android.*\n\n");

bool apk_stage_write(struct slice dir, struct slice name, struct slice data, struct slice *error) {
    struct file_error io;
    if (file_write_text(path_join(dir, name), data, &io))
        return true;
    *error = format("staging {}: {}", name, io.text);
    return false;
}

static struct slice kotlin_package(struct slice slug) {
    struct slice id = slice_replace(slug, TEXT("-"), TEXT("_"));
    if (slice_in(id, "as", "break", "class", "continue", "do", "else", "false", "for", "fun", "if",
                 "in", "interface", "is", "null", "object", "package", "return", "super", "this", "throw",
                 "true", "try", "typealias", "typeof", "val", "var", "when", "while"))
        return format("exact.local.`{}`", id);
    return format("exact.local.{}", id);
}

bool apk_stage_provider(struct apk_stage_context *s, uint32_t idx, struct slice id,
                        const struct module_schema *schema, struct slice pkg,
                        struct slice_list approved, struct slice *error) {
    struct slice_list literals = {};
    EACH (permission, approved) {
        struct slice name;
        TRY(apk_stage_literal(*permission, &name, error));
        PUSH(&literals, name);
        slice_set_add(&s->permissions, *permission);
    }
    struct slice names = slice_join(literals, TEXT(", "));
    EACH (op, schema->operations)
        if (op->requires_user_activation)
            put_format(&s->presentations, "        \"{}/{}\" -> setOf<String>({})\n", id, op->name, names);
    EACH (view, schema->views)
        put_format(&s->views, "            \"{}\" to ExactNativeFactory.bind(m{}, \"{}\"),\n",
                   local_view_tag(id, view->name), idx, view->name);
    if (schema->views.count) {
        put_format(&s->providers, "        private val m{} = lazy<ExactModule> {{ {}.exactModule(context) }}\n",
                   idx, pkg);
        put_format(&s->destroy, "            if (m{}.isInitialized()) runCatching {{ m{}.value.destroy() }}\n",
                   idx, idx);
    }
    struct slice_option source = {};
    TRY(apk_stage_bindings(schema, pkg, (struct slice){}, (struct slice){}, &source, error));
    if (source.some) {
        TRY(apk_stage_write(s->dir, format("bindings_{}.kt", idx), source.value, error));
        put_format(&s->calls, "        \"{}\" -> {}.invokeExact(context, operation, arguments, command) "
                              "{{ bytes, latest -> emitSample(context, bytes, latest) }}\n", id, pkg);
    }
    return true;
}

static bool copy_provider(struct apk_stage_context *s, struct slice root, struct slice slug,
                          const struct module_schema *schema, struct slice *error) {
    const struct slice_list *paths = nullptr;
    if (schema->slices.count) {
        EACH (part, schema->slices.at[0].contributions) {
            if (part->kind == BUNDLE_CONTRIBUTION_ADAPTER_SOURCES
                && part->adapter_sources.target == MODULES_TARGET_ANDROID) {
                paths = &part->adapter_sources.paths;
                break;
            }
        }
    }
    if (!paths) {
        *error = format("missing Android source for {}", schema->package_id);
        return false;
    }
    // Preserve original file names for stack traces and R8 maps across providers.
    struct slice provider = path_join(s->dir, format("provider_{}", slug));
    struct file_error io;
    if (!directory_make(provider, &io)) {
        *error = io.text;
        return false;
    }
    EACH (path, *paths) {
        if (slice_equal(*path, RUST_ENTRY)) {
            *error = format("{} needs the Android Rust module library", schema->package_id);
            return false;
        }
        struct slice_option name = path_file_name(*path);
        if (!name.some || !slice_contains(*path, TEXT("/"))) {
            *error = TEXT("missing Kotlin file name");
            return false;
        }
        struct slice source;
        if (!file_read_text(path_join(root, *path), &source, &io)) {
            *error = format("{}/{}: {}", schema->package_id, *path, io.text);
            return false;
        }
        TRY(apk_stage_write(provider, name.value, source, error));
        s->sources++;
    }
    return true;
}

bool apk_stage_local(struct apk_stage_context *s, uint32_t idx, struct slice extension, struct slice id,
                     struct slice *error) {
    if (!slice_equal(extension, id)) {
        *error = format("invalid local Android binding for {}", id);
        return false;
    }
    struct module_schema schema;
    struct slice digest, slug;
    TRY(apk_implementation(s->app, id, s->plan, &schema, &digest, error));
    TRY(local_slug(id, &slug, error));
    struct slice root = path_join(path_join(s->app, TEXT("modules")), slug);
    TRY(copy_provider(s, root, slug, &schema, error));
    struct slice_list approved = {};
    struct slice refusal;
    if (!apk_stage_inspect(s->app, root, s->dir, &schema, s->min_sdk, &approved, s->libs, &refusal)) {
        PUSH(&s->libs->refusals, refusal);
        return true;
    }
    return apk_stage_provider(s, idx, id, &schema, kotlin_package(slug), approved, error);
}

static bool views_entry(struct apk_stage_context *s, struct slice *error) {
    struct builder out = {};
    put(&out, api);
    put(&out, TEXT("class GeneratedExactModuleEntry : ExactModuleEntry {\n"
                   "    override fun create(context: ExactModuleContext) = object : ExactModule(context) {\n"));
    put(&out, built(&s->providers));
    put(&out, TEXT("        override val views = mapOf(\n"));
    put(&out, built(&s->views));
    put(&out, TEXT("        )\n        override fun destroy() {\n"));
    put(&out, built(&s->destroy));
    put(&out, TEXT("        }\n    }\n}\n"));
    return apk_stage_write(s->dir, TEXT("nv_entry.kt"), built(&out), error);
}

static bool calls_entry(struct apk_stage_context *s, struct slice *error) {
    static const char local_values[] = {
#embed "../../../android/tool/src/LocalValues.kt"
    };
    TRY(apk_stage_write(s->dir, TEXT("LocalValues.kt"), (struct slice){local_values, sizeof local_values}, error));
    struct builder out = {};
    put(&out, api);
    put(&out, TEXT("class GeneratedLocalCalls : ExactOperationEntry"));
    if (!s->held.length)
        put(&out, TEXT(" {\n"));
    else {
        put(&out, TEXT(", AutoCloseable {\n"));
        put(&out, built(&s->held));
        put_format(&out, "    override fun close() {{ {} }}\n\n", slice_join(s->closes, TEXT("; ")));
    }
    put(&out, built(&s->account));
    if (s->prompts.length) {
        put(&out, TEXT("    override fun prompts(packageId: String, operation: String, slot: ExactPromptSlot) {\n"
                       "        slot.allow(when (\"$packageId/$operation\") {\n"));
        put(&out, built(&s->prompts));
        put(&out, TEXT("        else -> return\n        })\n    }\n"));
    }
    put(&out, TEXT("    override fun presentation(packageId: String, operation: String): Set<String>? = "
                   "when (\"$packageId/$operation\") {\n"));
    put(&out, built(&s->presentations));
    put(&out, TEXT("        else -> null\n    }\n"
                   "    override suspend fun invoke(context: ExactModuleContext, packageId: String, "
                   "operation: String, arguments: ByteArray, command: ExactCommand): ByteArray = when (packageId) {\n"));
    put(&out, built(&s->calls));
    put(&out, TEXT("        else -> error(\"Unknown local package\")\n    }\n}\n"));
    return apk_stage_write(s->dir, TEXT("calls.kt"), built(&out), error);
}

bool apk_stage_entries(struct apk_stage_context *s, bool native_views, bool local, struct slice *error) {
    if (native_views && !s->views.length) {
        *error = TEXT("A native view tag alone has no Android implementation. Import the view from local/<slug> "
                      "and add its provider under modules/<slug>/android/");
        return false;
    }
    if (s->views.length)
        TRY(views_entry(s, error));
    if (s->calls.length)
        TRY(calls_entry(s, error));
    if (local && !s->views.length && !s->calls.length) {
        *error = TEXT("no supported Android call or view for the selected local package");
        return false;
    }
    return true;
}
