// android/tool/src/native_views/libraries.rs
#include "apk-stage-libraries.h"
#include "apk-stage-approvals.h"
#include "apk-stage.h"
#include "apk-stage-manifest.h"
#include "apk-assets.h"
#include "../base/command.h"

static struct slice field(const struct json *object, struct slice name) {
    struct json value = json_member(object, name);
    return value.kind == JSON_STRING ? value.string : (struct slice){};
}

static void initialize(struct apk_stage_libraries *libs) {
    if (libs->approvals)
        return;
    libs->approvals = NEW(struct apk_stage_approvals);
    *libs->approvals = (struct apk_stage_approvals){};
    libs->services = libs->resources = libs->files = libs->classes = json_object();
    libs->approved = libs->assets = libs->natives = libs->pins = libs->origins = json_object();
    libs->artifacts = libs->rules = json_array((struct json_list){});
}

static void allow(struct apk_stage_libraries *libs, struct slice owner, struct slice entry) {
    if (!json_get(&libs->approved, owner))
        json_set(&libs->approved, owner, json_object());
    struct json *entries = json_get(&libs->approved, owner);
    if (!json_get(entries, entry))
        json_set(entries, entry, json_bool(false));
}

static bool contributions(struct apk_stage_libraries *libs, struct slice app, struct slice *error) {
    struct slice path, text;
    struct json root;
    struct file_error io;
    TRY(local_child(app, TEXT("app.json"), &path, error));
    if (!file_read_text(path, &text, &io)) {
        *error = io.text;
        return false;
    }
    if (!json_parse(text, &root, error)) {
        *error = format("app.json: {}", *error);
        return false;
    }
    struct json android = json_member(&root, TEXT("android"));
    struct json entries = json_member(&android, TEXT("contributions"));
    if (entries.kind == JSON_NULL)
        return true;
    if (entries.kind != JSON_OBJECT)
        goto invalid;
    EACH (owner, entries.object) {
        if (owner->value.kind != JSON_ARRAY)
            goto invalid;
        EACH (item, owner->value.array) {
            if (item->kind != JSON_STRING)
                goto invalid;
            allow(libs, owner->key, item->string);
        }
    }
    return true;
invalid:
    *error = TEXT("app.json android.contributions: expected a map of lists of strings. "
                  "List the approved entries of each library.");
    return false;
}

bool apk_stage_libraries_init(struct apk_stage_libraries *libs, struct slice app, struct slice_slice_map routes,
                              struct slice *error) {
    initialize(libs);
    TRY(contributions(libs, app, error));
    return apk_stage_approvals_init(libs->approvals, app, routes, &libs->refusals, error);
}

static void add_native(struct apk_stage_libraries *libs, struct slice id, struct json row, struct slice dir) {
    struct slice source = format("{} -> {}", id, field(&row, TEXT("source")));
    struct slice owner = field(&row, TEXT("owner")), entry = field(&row, TEXT("entry"));
    struct slice digest = field(&row, TEXT("digest"));
    struct json entries = json_member(&libs->approved, owner);
    struct json *used = json_get(&entries, entry);
    if (!used) {
        PUSH(&libs->refusals, format("{}: missing approval for a native library. Add {:?} to the list for {:?} "
                                    "in app.json android.contributions or use a library without native code.",
                                    source, entry, owner));
        return;
    }
    *used = json_bool(true);
    struct slice name = path_file_name(entry).value;
    const struct json *first = json_get(&libs->natives, name);
    if (first) {
        if (!slice_equal(digest, field(first, TEXT("digest"))))
            PUSH(&libs->refusals, format("{}: this file differs from {}. Select one version of {}.",
                                        source, field(first, TEXT("source")), name));
        return;
    }
    json_set(&row, TEXT("source"), json_text(source));
    json_set(&libs->natives, name, row);
    json_set(&libs->files, name, json_text(digest));
    if (dir.length) {
        struct file_error io;
        struct u8_list bytes;
        if (!file_read(path_join(path_join(dir, TEXT("jni")), name), &bytes, &io)) {
            PUSH(&libs->refusals, format("{}: {}", source, io.text));
            return;
        }
        struct slice error;
        struct apk_entry file = {.name = name, .data = text_of_bytes(bytes)};
        if (!apk_elf(&file, &error))
            PUSH(&libs->refusals, format("{}: {}, or use another version of the library.", source, error));
    }
}

static bool inside(struct slice path, struct slice folder) {
    struct slice rest;
    return slice_strip_prefix(path, folder, &rest) && rest.length && rest.at[0] == '/';
}

static void add_asset(struct apk_stage_libraries *libs, struct slice id, struct json row,
                      struct slice work, struct slice dir) {
    struct slice source = format("{} -> {}", id, field(&row, TEXT("source")));
    struct slice entry = field(&row, TEXT("entry")), digest = field(&row, TEXT("digest"));
    bool invalid = false;
    for (uint32_t i = 0; i < entry.length;) {
        uint32_t c = next_code_point(entry, &i);
        invalid |= c == '\\' || c == ':' || is_control(c);
    }
    EACH (part, slice_split(entry, TEXT("/")))
        invalid |= slice_in(*part, "", ".", "..");
    if (invalid) {
        PUSH(&libs->refusals, format("{:?}: unsupported asset path. Use a library with other asset names.", source));
        return;
    }
    if (apk_host_asset(entry)) {
        PUSH(&libs->refusals, format("{}: Exact has a file of its own at {}. Use a library without it.", source, entry));
        return;
    }
    struct slice key = slice_lower(entry);
    EACH (other, libs->assets.object) {
        if (inside(other->key, key) || inside(key, other->key)) {
            PUSH(&libs->refusals, format("{}: this path is a file here and a folder in {}, or the other way round. "
                                        "Select one of the libraries.", source, field(&other->value, TEXT("source"))));
            return;
        }
    }
    const struct json *first = json_get(&libs->assets, key);
    if (first) {
        if (!slice_equal(digest, field(first, TEXT("digest"))) || !slice_equal(entry, field(first, TEXT("entry"))))
            PUSH(&libs->refusals, format("{}: this file differs from {}. Select libraries that agree on {}.",
                                        source, field(first, TEXT("source")), entry));
        return;
    }
    if (dir.length) {
        struct file_error io;
        struct slice target = path_join(dir, entry);
        if (!directory_make_all(path_parent(target).value, &io)
            || !file_copy(path_join(work, format("asset-{}", digest)), target, &io)) {
            PUSH(&libs->refusals, format("{}: {}", source, io.text));
            return;
        }
    }
    json_set(&row, TEXT("source"), json_text(source));
    json_set(&libs->assets, key, row);
    json_set(&libs->files, entry, json_text(digest));
}

static bool merge(struct apk_stage_libraries *libs, struct slice owner, struct slice key, struct json pin) {
    struct slice via = format("{} -> {}", owner, field(&pin, TEXT("via")));
    struct slice digest = field(&pin, TEXT("digest"));
    struct json version = json_member(&pin, TEXT("version"));
    bool maven = version.kind == JSON_STRING;
    if (maven)
        via = format("{} ({} sha256 {})", via, version.string, digest);
    struct json *pins = maven ? &libs->pins : &libs->resources;
    struct json *first = json_get(pins, key);
    if (!first) {
        json_set(pins, key, OBJECT({TEXT("via"), json_text(via)}, {TEXT("version"), version},
                                  {TEXT("digest"), json_text(digest)}));
        return true;
    }
    if (json_equal(json_member(first, TEXT("version")), version) && slice_equal(field(first, TEXT("digest")), digest))
        return true;
    struct slice subject = maven ? format("SDK pins for {}:", key) : format("namespace {} in", key);
    struct slice error = format("conflicting Android {} {} and {}", subject, field(first, TEXT("via")), via);
    if (maven)
        error = format("{}. Align the locked versions and checksums or use compileOnly for the host runtime.", error);
    PUSH(&libs->refusals, error);
    return false;
}

static void add_runtime(struct apk_stage_libraries *libs, struct slice id, const struct json *runtime) {
    EACH (item, json_member(runtime, TEXT("classes")).object)
        json_set(&libs->classes, item->key, item->value);
    struct json rules = json_member(runtime, TEXT("rules"));
    EXTEND(&libs->rules.array, rules.array);
    EACH (origin, json_member(runtime, TEXT("origins")).object)
        json_set(&libs->origins, origin->key, json_text(format("{} -> {}", id, origin->value.string)));
    EACH (service, json_member(runtime, TEXT("services")).object) {
        if (!json_get(&libs->services, service->key))
            json_set(&libs->services, service->key, json_array((struct json_list){}));
        struct json *selected = json_get(&libs->services, service->key);
        EACH (provider, service->value.array) {
            bool found = false;
            EACH (known, selected->array)
                found |= json_equal(*known, *provider);
            if (!found)
                PUSH(&selected->array, *provider);
        }
    }
    EACH (item, json_member(runtime, TEXT("artifacts")).array) {
        struct json artifact = *item;
        struct slice via = field(item, TEXT("via"));
        struct slice owner = slice_is(via, "KOTLIN_STDLIB") ? TEXT("host") : id;
        struct json key = json_member(item, TEXT("module"));
        if (key.kind == JSON_STRING && !merge(libs, owner, key.string, artifact))
            continue;
        json_set(&artifact, TEXT("via"), json_text(format("{} -> {}", owner, via)));
        PUSH(&libs->artifacts.array, artifact);
    }
}

// android/tool/src/native_views/gradle.rs
static bool resolve(struct slice sdk, struct slice_list inputs, struct slice work, bool offline, struct slice *error) {
    struct slice root = path_join(work, TEXT("SDK"));
    struct file_error io;
    EACH (source, inputs) {
        struct slice_option relative = path_strip_prefix(*source, sdk);
        if (!relative.some)
            continue;
        struct slice target = path_join(root, relative.value);
        if (!directory_make_all(path_parent(target).value, &io) || !file_copy(*source, target, &io)) {
            *error = format("{}: {}", *source, io.text);
            return false;
        }
    }
    EACH (name, TEXTS(TEXT("gradle.lockfile"), TEXT("gradle/verification-metadata.xml"))) {
        if (!path_is_file(path_join(root, *name))) {
            *error = format("android/SDK needs {}. Run Gradle with --write-locks --write-verification-metadata sha256.", *name);
            return false;
        }
    }
    if (!path_is_file(path_join(root, TEXT("build.gradle"))) && !path_is_file(path_join(root, TEXT("build.gradle.kts")))) {
        *error = TEXT("android/SDK needs a Gradle library build");
        return false;
    }
    static const char gradle[] = {
#embed "apk-stage-libraries.gradle"
    };
    struct slice init = path_join(work, TEXT("export.gradle"));
    if (!file_write_text(init, (struct slice){gradle, sizeof gradle}, &io)) {
        *error = io.text;
        return false;
    }
    struct process command = {.directory = root, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
    PUSH(&command.words, TEXT("gradle"));
    if (offline)
        PUSH(&command.words, TEXT("--offline"));
    struct slice_list args = TEXTS(TEXT("--build-cache"), TEXT("--no-daemon"), TEXT("--max-workers=2"),
                                  TEXT("--console=plain"), TEXT("--dependency-verification=strict"),
                                  TEXT("--init-script"), init, TEXT(":exactExport"));
    EXTEND(&command.words, args);
    struct process_result result;
    if (!process_run(&command, &result, &io)) {
        *error = format("android/SDK requires Gradle on PATH: {}", io.text);
        return false;
    }
    if (result.code) {
        *error = format("the Gradle build of android/SDK failed: {}{}", lossy_utf8(result.output.at, result.output.length),
                        lossy_utf8(result.errors.at, result.errors.length));
        return false;
    }
    if (!path_is_file(path_join(work, TEXT("graph.json")))) {
        *error = TEXT("Gradle did not export android/SDK's locked runtime classpath");
        return false;
    }
    return true;
}

static bool stage(struct apk_stage_libraries *libs, struct slice id, struct slice work, struct slice dir,
                  struct slice_list artifacts, struct json *result, struct slice *error) {
    static const char python[] = {
#embed "apk-stage-libraries.py"
    };
    struct slice kotlin = TEXT("org.jetbrains.kotlin:kotlin-stdlib");
    struct json pin = json_member(&libs->pins, kotlin);
    struct process cmd = {.output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
    cmd.words = TEXTS(TEXT("python3"), TEXT("-I"), TEXT("-c"), ((struct slice){python, sizeof python}),
                      work, kotlin, field(&pin, TEXT("digest")));
    EXTEND(&cmd.words, artifacts);
    struct process_result execution;
    struct file_error io;
    if (!process_run(&cmd, &execution, &io)) {
        *error = format("{}: {}", id, io.text);
        return false;
    }
    if (execution.code) {
        *error = format("{}: {}", id, lossy_utf8(execution.errors.at, execution.errors.length));
        return false;
    }
    TRY(json_parse(execution.output, result, error));
    EACH (asset, json_member(result, TEXT("assets")).array)
        add_asset(libs, id, *asset, work, dir);
    EACH (notice, json_member(result, TEXT("notices")).array) {
        if (!slice_set_add(&libs->seen_notices, notice->string))
            continue;
        struct u8_list bytes;
        if (!file_read(path_join(work, notice->string), &bytes, &io)) {
            *error = format("{} license text: {}", id, io.text);
            return false;
        }
        put(&libs->notices, text_of_bytes(bytes));
    }
    EACH (line, json_member(result, TEXT("refusals")).array)
        PUSH(&libs->refusals, format("{} -> {}", id, line->string));
    return true;
}

static bool collect(struct apk_stage_libraries *libs, struct slice id, struct slice android,
                    struct slice_list inputs, struct slice dir, bool local, struct json *result, struct slice *error) {
    struct slice sdk = path_join(android, TEXT("SDK"));
    bool has_sdk = false, binary = false;
    struct slice_list artifacts = {};
    EACH (file, inputs) {
        has_sdk |= path_starts_with(*file, sdk);
        struct slice_option parent = path_parent(*file), extension = path_extension(*file);
        if (parent.some && path_same(parent.value, android) && extension.some && !slice_is(extension.value, "kt")) {
            PUSH(&artifacts, *file);
            binary |= !path_ends_with(*file, TEXT("AndroidManifest.xml"));
        }
    }
    libs->approvals->pending_sdk |= has_sdk && !dir.length;
    struct file_error io;
    if (binary || (has_sdk && dir.length)) {
        struct slice work = {};
        if (dir.length && !temporary_directory_new((struct temporary_options){.directory = dir}, &work, &io)) {
            *error = io.text;
            return false;
        }
        bool ok = true;
        if (has_sdk && dir.length && !resolve(sdk, inputs, work, local, error)) {
            *error = format("{}: {}", id, *error);
            ok = false;
        }
        if (ok)
            ok = stage(libs, id, work, dir, artifacts, result, error);
        if (work.length)
            directory_remove_all(work, nullptr);
        return ok;
    }
    struct json_list manifests = {};
    EACH (file, artifacts) {
        struct slice name = path_file_name(*file).value;
        struct u8_list bytes;
        if (!file_read(*file, &bytes, &io)) {
            *error = format("{} -> {}: {}", id, name, io.text);
            return false;
        }
        struct json_list data = {};
        EACH (byte, bytes)
            PUSH(&data, json_u64(*byte));
        PUSH(&manifests, JSON_LIST(json_text(name), json_array(data), json_null()));
    }
    *result = OBJECT({TEXT("manifests"), json_array(manifests)});
    return true;
}

static void combine(struct apk_stage_libraries *libs, struct slice id, struct slice dir, struct json result) {
    const struct json *runtime = json_get(&result, TEXT("runtime"));
    if (runtime)
        add_runtime(libs, id, runtime);
    EACH (native, json_member(&result, TEXT("natives")).array)
        add_native(libs, id, *native, dir);
    EACH (pin, json_member(&result, TEXT("pins")).array)
        merge(libs, id, field(pin, TEXT("key")), *pin);
}

bool apk_stage_inspect(struct slice app, struct slice module, struct slice dir, struct module_schema *schema,
                       uint32_t min_sdk, struct slice_list *approved, struct apk_stage_libraries *libs,
                       struct slice *error) {
    initialize(libs);
    struct slice id = schema->package_id;
    struct local_interface_slice_list_pair read;
    TRY(workspace_read(app, id, &read, error));
    struct json result;
    TRY(collect(libs, id, path_join(module, TEXT("android")), read.second, dir, true, &result, error));
    TRY(apk_stage_approvals_inspect(libs->approvals, app, schema, json_member(&result, TEXT("manifests")),
                                    min_sdk, approved, &libs->refusals, error));
    combine(libs, id, dir, result);
    return true;
}

static bool link_project(struct apk_stage_libraries *libs, struct slice id, struct slice_slice_pair_list files,
                         struct slice reviewed, const struct slice_slice_pair *native, struct slice dir,
                         struct slice project, uint32_t min_sdk, struct slice *error) {
    struct slice sdk = path_join(project, TEXT("SDK"));
    struct file_error io;
    if (!directory_make_all(path_join(sdk, TEXT("gradle")), &io)) {
        *error = io.text;
        return false;
    }
    struct slice_list paths = {};
    EACH (file, files) {
        TRY(apk_stage_write(sdk, file->first, file->second, error));
        PUSH(&paths, path_join(sdk, file->first));
    }
    if (native)
        allow(libs, native->first, native->second);
    struct json result;
    TRY(collect(libs, id, project, paths, dir, false, &result, error));
    TRY(apk_stage_approvals_package(libs->approvals, id, reviewed, json_member(&result, TEXT("manifests")),
                                    min_sdk, &libs->refusals, error));
    combine(libs, id, dir, result);
    return true;
}

bool apk_stage_link_package(struct apk_stage_libraries *libs, struct slice id, struct slice_slice_pair_list files,
                            struct slice reviewed, const struct slice_slice_pair *native, struct slice dir,
                            uint32_t min_sdk, struct slice *error) {
    initialize(libs);
    struct file_error io;
    struct slice project;
    if (!temporary_directory_new((struct temporary_options){.directory = dir}, &project, &io)) {
        *error = io.text;
        return false;
    }
    bool ok = link_project(libs, id, files, reviewed, native, dir, project, min_sdk, error);
    directory_remove_all(project, nullptr);
    return ok;
}

static bool write_services(struct slice dir, const struct json *services, struct slice *error) {
    if (!services->object.count)
        return true;
    struct slice folder = path_join(dir, TEXT("META-INF/services"));
    struct file_error io;
    if (!directory_make_all(folder, &io)) {
        *error = io.text;
        return false;
    }
    EACH (named, services->object) {
        int32_t fd;
        struct file_options options = {.write = true, .create_new = true};
        if (!file_open(path_join(folder, named->key), options, &fd, &io)) {
            *error = io.text;
            return false;
        }
        struct builder lines = {};
        EACH (item, named->value.array) {
            put(&lines, item->string);
            put_byte(&lines, '\n');
        }
        bool ok = file_write_to(fd, built(&lines), &io);
        file_close(fd);
        if (!ok) {
            *error = io.text;
            return false;
        }
    }
    return true;
}

static void features(struct apk_stage_libraries *libs) {
    bool extensions = false;
    EACH (item, libs->selected) {
        if (item->kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT
            && slice_is(item->android_component.element, "uses-library")
            && slice_is(item->android_component.name, "androidx.window.extensions"))
            extensions = true;
    }
    if (libs->folds && !extensions) {
        static const char xml[] = {
#embed "../../../android/tool/src/native_views/window-extensions.xml"
        };
        PUSH(&libs->selected, {.kind = BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT,
                               .android_manifest_fragment = {TEXT("src/native_views/window-extensions.xml"),
                                                             {xml, sizeof xml}}});
    }
    if (libs->camera) {
        EACH (name, TEXTS(TEXT("android.hardware.camera"), TEXT("android.hardware.camera.autofocus"))) {
            struct bundle_contribution feature = {.kind = BUNDLE_CONTRIBUTION_ANDROID_FEATURE,
                                                  .android_feature = {*name, false}};
            bool known = false;
            EACH (item, libs->selected)
                known |= bundle_contribution_equal(item, &feature);
            if (!known)
                PUSH(&libs->selected, feature);
        }
    }
}

static void service(struct apk_stage_libraries *libs, struct slice name) {
    EACH (jar, libs->classes.object)
        EACH (type, jar->value.array)
            if (slice_equal(type->string, name))
                return;
    PUSH(&libs->refusals, format("{}: missing service class {}. Supply its JAR or remove the service declaration.",
                                field(&libs->origins, name), name));
}

static void check_inputs(struct apk_stage_libraries *libs) {
    EACH (entry, libs->services.object) {
        service(libs, entry->key);
        EACH (provider, entry->value.array)
            service(libs, provider->string);
    }
    EACH (owner, libs->approved.object) {
        EACH (entry, owner->value.object) {
            if (!entry->value.boolean)
                PUSH(&libs->refusals, format("app.json android.contributions: no selected library {:?} has {:?}. "
                                            "Correct the entry or remove it.", owner->key, entry->key));
        }
    }
}

static bool report(const struct apk_stage_libraries *libs, struct slice *error) {
    if (!libs->refusals.count)
        return true;
    *error = slice_join(libs->refusals, TEXT("\n"));
    return false;
}

bool apk_stage_libraries_check(struct apk_stage_libraries *libs, struct slice package, struct slice *error) {
    initialize(libs);
    apk_stage_approvals_check(libs->approvals, package, &libs->refusals);
    if (!libs->approvals->pending_sdk)
        check_inputs(libs);
    return report(libs, error);
}

bool apk_stage_publish(struct apk_stage_libraries *libs, struct slice dir, struct slice_set permissions,
                       bool playback, struct slice *manifest, struct slice_option *package, struct slice *error) {
    initialize(libs);
    TRY(apk_stage_approvals_publish(libs->approvals, permissions, playback, package, &libs->refusals, error));
    libs->selected = libs->approvals->selected;
    check_inputs(libs);
    struct slice keep = apk_stage_runtime(libs, dir);
    TRY(report(libs, error));
    if (keep.length)
        TRY(apk_stage_write(dir, TEXT("activities.pro"), keep, error));
    TRY(write_services(dir, &libs->services, error));
    features(libs);
    static const char base[] = {
#embed "../../../android/hybrid/app/src/main/AndroidManifest.xml"
    };
    struct slice xml = slice_replace((struct slice){base, sizeof base}, TEXT("android:minSdkVersion=\"29\""),
                                     format("android:minSdkVersion=\"{}\"", libs->min_sdk));
    TRY(apk_stage_assemble_manifest(xml, libs->selected, manifest, error));
    if (package->some)
        *manifest = slice_replace(*manifest, TEXT("${applicationId}"), package->value);
    return true;
}
