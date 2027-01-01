// host/macos/src/build.rs, publish.rs and compatibility.rs: stamp a Mac dev host.
#include "dev-apple-build.h"
#include "../base/command.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../macos/macos.h"
#include "../plan/plan.h"
#include "../core-plan/core-plan.h"
#include <string.h>

#pragma weak macos_compile_stage
#pragma weak macos_compile_stage_with_plan
#pragma weak macos_parse_config
#pragma weak macos_executable_name

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static struct slice plist_string(struct slice key, struct slice value) {
    struct builder xml = {};
    put_text(&xml, "  <key>");
    put(&xml, key);
    put_text(&xml, "</key>\n  <string>");
    for (uint32_t i = 0; i < value.length; ++i) {
        switch (value.at[i]) {
        case '&': put_text(&xml, "&amp;"); break;
        case '<': put_text(&xml, "&lt;"); break;
        case '>': put_text(&xml, "&gt;"); break;
        case '"': put_text(&xml, "&quot;"); break;
        case '\'': put_text(&xml, "&apos;"); break;
        default: put_byte(&xml, value.at[i]); break;
        }
    }
    put_text(&xml, "</string>\n");
    return built(&xml);
}

static bool checkout_root(struct slice path, struct slice *root) {
    EACH (ancestor, path_ancestors(path))
        if (path_is_file(path_join(*ancestor, TEXT("loop/tables/units.toml")))
            && path_is_file(path_join(*ancestor, TEXT("cli/tables/operations.toml")))) {
            *root = *ancestor;
            return true;
        }
    return false;
}

static struct slice template_from_root(struct slice root) {
    return path_join(root, TEXT("target/dev-macos/dynamic/.dynamic-template/ExactDevHost.template.app"));
}

bool dev_apple_macos_template(struct slice app, struct slice *bundle, struct slice *error) {
    if (!bundle || !error)
        return false;
    *bundle = (struct slice){};
    *error = (struct slice){};
    struct slice_option configured = environment(TEXT("EXACT_MACOS_DEV_TEMPLATE"));
    struct slice candidate = configured.some && configured.value.length
                                 ? configured.value
                                 : (struct slice){};
    if (!candidate.length) {
        struct slice root = {};
        if (checkout_root(app, &root))
            candidate = template_from_root(root);
        else {
            struct slice executable = {};
            struct file_error io = {};
            if (program_path(&executable, &io) && checkout_root(executable, &root))
                candidate = template_from_root(root);
        }
    }
    if (!candidate.length || !path_is_directory(candidate)) {
        *error = format(
            "macOS development template is missing. Expected `{}` or set EXACT_MACOS_DEV_TEMPLATE to an existing ExactDevHost.template.app bundle.",
            candidate.length ? candidate
                             : TEXT("target/dev-macos/dynamic/.dynamic-template/ExactDevHost.template.app"));
        return false;
    }
    struct slice executable = path_join(candidate, TEXT("Contents/MacOS/ExactDevHost"));
    struct file_information info = {};
    if (!file_link_status(executable, &info, nullptr) || info.kind != FILE_REGULAR) {
        *error = format("macOS development template has no regular host executable at `{}`", executable);
        return false;
    }
    *bundle = candidate;
    return true;
}

static struct slice dev_cache(struct slice app) {
    struct slice_list ancestors = path_ancestors(app);
    EACH (ancestor, ancestors) {
        struct slice_option name = path_file_name(*ancestor);
        if (!name.some || !slice_equal(name.value, TEXT("apps")))
            continue;
        struct slice_option root = path_parent(*ancestor);
        struct slice_option relative = root.some ? path_strip_prefix(app, root.value)
                                                 : (struct slice_option){};
        if (root.some && relative.some && path_is_file(path_join(root.value, TEXT("loop/tables/units.toml")))
            && path_is_file(path_join(root.value, TEXT("cli/tables/operations.toml"))))
            return path_join(path_join(path_join(root.value, TEXT("target/dev-macos/apps")),
                                       relative.value),
                             TEXT("host"));
    }
    return path_join(app, TEXT(".exact/dev-macos"));
}

static bool app_config(struct slice app, struct macos_app_config *config, struct slice *error) {
    struct manifest manifest = {};
    if (!manifest_read(app, &manifest, error))
        return false;
    struct slice_option slug = path_file_name(app);
    if (!macos_parse_config || !macos_executable_name)
        return refuse(error, TEXT("this C23 CLI was not linked with the C macOS bundle staging APIs (build it with MACOS_STAGE=1)."));
    if (!macos_parse_config(&manifest.json, slug.some ? slug.value : TEXT("exact-app"), config, error))
        return false;
    return macos_validate_config(config, error);
}

static bool validate_macos_template(struct slice bundle, const struct plan *plan,
                                    const struct macos_app_config *config, struct slice *error) {
    struct slice executable = path_join(bundle, TEXT("Contents/MacOS/ExactDevHost"));
    struct u8_list bytes = {};
    struct file_error io = {};
    if (!file_read(executable, &bytes, &io))
        return refuse(error, format("read macOS template executable `{}`: {}", executable, io.text));
    struct slice record_path = path_join(path_parent(bundle).value, TEXT(".host-key"));
    struct u8_list record_bytes = {};
    if (!file_read(record_path, &record_bytes, &io))
        return refuse(error, format("macOS template has no Rust compatibility record `{}`: {}",
                                    record_path, io.text));
    struct json record = {};
    struct slice parse_error = {};
    if (!json_parse(text_of_bytes(record_bytes), &record, &parse_error))
        return refuse(error, format("parse macOS template compatibility record `{}`: {}",
                                    record_path, parse_error));
    struct slice recorded_executable = json_member(&record, TEXT("executable")).string;
    struct u8_x32 digest = sha256(text_of_bytes(bytes));
    if (!slice_equal(recorded_executable, hex_text(digest.at, sizeof digest.at)))
        return refuse(error, TEXT("macOS development template executable does not match its Rust .host-key digest."));
    const struct json *manifest = json_get(&record, TEXT("manifest"));
    const struct json *plan_format = manifest ? json_get(manifest, TEXT("plan_format")) : nullptr;
    const struct json *minimum = manifest ? json_get(manifest, TEXT("minimum_os")) : nullptr;
    const struct json *target = manifest ? json_get(manifest, TEXT("target")) : nullptr;
    if (!plan_format || plan_format->kind != JSON_STRING
        || !slice_equal(plan_format->string, format("{:016x}", (uint64_t)FORMAT_DIGEST)))
        return refuse(error, TEXT("macOS development template Plan Format digest does not match this compiler."));
    if (!minimum || minimum->kind != JSON_STRING
        || !slice_equal(minimum->string, config->minimum_os))
        return refuse(error, TEXT("macOS development template minimum OS does not match this app."));
#if defined(__aarch64__) || defined(__arm64__)
    struct slice expected_target = TEXT("aarch64-apple-darwin");
#elif defined(__x86_64__)
    struct slice expected_target = TEXT("x86_64-apple-darwin");
#else
    return refuse(error, TEXT("macOS development template validation does not support this CPU architecture."));
#endif
    if (!target || target->kind != JSON_STRING || !slice_equal(target->string, expected_target))
        return refuse(error, TEXT("macOS development template target does not match this process architecture."));
    (void)plan;
    return true;
}

static bool stage_macos_plan_resources(struct slice app, struct slice contents,
                                       const struct plan *plan,
                                       const struct macos_app_config *config,
                                       struct slice *error) {
    struct slice resources = path_join(contents, TEXT("Resources"));
    if (queries_has_app_sources(plan)) {
        struct slice source = path_join(app, TEXT("app.ibc"));
        if (!path_is_file(source))
            return refuse(error, TEXT("this plan calls app sources and needs app.ibc beside app.contract."));
        struct file_error io = {};
        if (!file_copy(source, path_join(resources, TEXT("app.ibc")), &io))
            return refuse(error, format("stage app.ibc: {}", io.text));
    }
    if (plan->sounds.count) {
        struct slice_list files = {};
        EACH (sound, plan->sounds)
            PUSH(&files, plan_str(plan, sound->src));
        struct slice json = json_print(json_texts(files));
        struct file_error io = {};
        if (!file_write_text(path_join(resources, TEXT("sounds.json")), json, &io))
            return refuse(error, format("stage sounds.json: {}", io.text));
        struct json audio_session = json_member(&config->document, TEXT("audio_session"));
        struct slice session = audio_session.kind == JSON_STRING
                                   ? audio_session.string : TEXT("ambient");
        if (!slice_in(session, "ambient", "playback", "playback-mix"))
            return refuse(error, TEXT("app.json audio_session must be ambient, playback or playback-mix."));
        if (!file_write_text(path_join(resources, TEXT("audio_session")), session, &io))
            return refuse(error, format("stage audio_session: {}", io.text));
    }
    return true;
}

static bool sign_bundle(struct slice bundle, struct slice *error) {
    struct slice_list words =
        TEXTS(TEXT("/usr/bin/codesign"), TEXT("--force"), TEXT("--sign"), TEXT("-"));
    PUSH(&words, bundle);
    struct process_result result = {};
    struct file_error io = {};
    if (!process_run(&(struct process){.words = words,
                                       .output = PROCESS_CAPTURED,
                                       .errors = PROCESS_CAPTURED},
                     &result, &io))
        return refuse(error, format("start codesign for `{}`: {}", bundle, io.text));
    if (result.code != 0) {
        *error = result.errors.length ? result.errors
                                      : format("codesign failed with status {}", result.code);
        return false;
    }
    return true;
}

bool dev_apple_build_macos(const struct cli_session_params *params, uint64_t generation,
                           struct dev_apple_macos_product *product, struct slice *error) {
    if (!params || !product || !error)
        return false;
    *product = (struct dev_apple_macos_product){};
    *error = (struct slice){};
#if !defined(__APPLE__)
    return refuse(error, TEXT("building a native macOS development host requires macOS."));
#else
    struct slice template = {};
    if (!dev_apple_macos_template(params->cwd, &template, error))
        return false;
    if (!macos_compile_stage_with_plan)
        return refuse(error, TEXT("this C23 CLI was not linked with the C macOS bundle staging API (build it with MACOS_STAGE=1)."));
    struct macos_app_config config = {};
    if (!app_config(params->cwd, &config, error))
        return false;
    struct slice cache = dev_cache(params->cwd);
    struct file_error io = {};
    if (!directory_make_all(cache, &io))
        return refuse(error, format("create macOS development output `{}`: {}", cache, io.text));
    struct temporary_options options = {.directory = cache, .prefix = TEXT(".stage-dev-")};
    struct slice stage = {};
    if (!temporary_directory_new(options, &stage, &io))
        return refuse(error, format("create private macOS staging directory: {}", io.text));
    struct slice bundle_name = format("ExactDevHost.app.gen-{}", generation);
    struct slice staged_bundle = path_join(stage, bundle_name);
    struct slice contents = path_join(staged_bundle, TEXT("Contents"));
    if (!directory_make_all(staged_bundle, &io)) {
        *error = format("create staged app bundle `{}`: {}", staged_bundle, io.text);
        goto failed;
    }
    struct slice ignored_name = {};
    struct plan plan = {};
    if (!macos_compile_stage_with_plan(path_join(params->cwd, TEXT("app.contract")), contents,
                                       &ignored_name, &plan, error))
        goto failed;
    if (!validate_macos_template(template, &plan, &config, error)
        || !stage_macos_plan_resources(params->cwd, contents, &plan, &config, error))
        goto failed;
    struct slice source = path_join(template, TEXT("Contents/MacOS/ExactDevHost"));
    struct slice target = path_join(path_join(contents, TEXT("MacOS")), TEXT("ExactDevHost"));
    if (!file_copy(source, target, &io)) {
        *error = format("copy template executable `{}` to `{}`: {}", source, target, io.text);
        goto failed;
    }
    struct slice plist_path = path_join(contents, TEXT("Info.plist"));
    struct slice plist = {};
    if (!file_read_text(plist_path, &plist, &io)) {
        *error = format("read staged Info.plist `{}`: {}", plist_path, io.text);
        goto failed;
    }
    struct slice stamped_plist = plist;
    struct slice keys[] = {TEXT("CFBundleExecutable"), TEXT("CFBundleDisplayName"),
                           TEXT("CFBundleName")};
    struct slice old_values[] = {macos_executable_name(&config), config.name, config.name};
    struct slice new_values[] = {TEXT("ExactDevHost"), TEXT("ExactDevHost"), TEXT("ExactDevHost")};
    for (uint32_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        struct slice prior_entry = plist_string(keys[i], old_values[i]);
        struct slice next_entry = plist_string(keys[i], new_values[i]);
        struct slice updated = slice_replace_first(stamped_plist, prior_entry, next_entry);
        if (slice_equal(updated, stamped_plist)) {
            *error = format("stamp {} in `{}`: expected plist entry was not found",
                            keys[i], plist_path);
            goto failed;
        }
        stamped_plist = updated;
    }
    if (!file_write_text(plist_path, stamped_plist, &io)) {
        *error = format("write stamped Info.plist `{}`: {}", plist_path, io.text);
        goto failed;
    }
    if (!sign_bundle(staged_bundle, error))
        goto failed;
    struct slice published = path_join(cache, bundle_name);
    if (path_exists(published)) {
        *error = format("development bundle `{}` already exists; choose a new generation", published);
        goto failed;
    }
    if (!file_rename(staged_bundle, published, &io)) {
        *error = format("publish macOS development bundle `{}`: {}", published, io.text);
        goto failed;
    }
    (void)directory_remove_all(stage, nullptr);
    product->bundle = published;
    product->executable =
        path_join(path_join(published, TEXT("Contents/MacOS")), TEXT("ExactDevHost"));
    product->identifier = config.bundle_id;
    return true;

failed:
    (void)directory_remove_all(stage, nullptr);
    return false;
#endif
}
