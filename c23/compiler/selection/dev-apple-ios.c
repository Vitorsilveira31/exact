// cli/src/ops/dev/ios.rs and apple/stamp/src/stamp.rs: offline iOS development staging.
#include "dev-apple-ios.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../plan/plan.h"
#include <string.h>

static bool ios_refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static struct slice ios_pack(const struct cli_session_params *params) {
    struct slice_option configured = environment(TEXT("EXACT_IOS_DEV_HOST_PACK"));
    if (configured.some && configured.value.length)
        return configured.value;
    struct slice root = {};
    EACH (ancestor, path_ancestors(params->cwd))
        if (path_is_file(path_join(*ancestor, TEXT("loop/tables/units.toml")))
            && path_is_file(path_join(*ancestor, TEXT("cli/tables/operations.toml")))) {
            root = *ancestor;
            break;
        }
    if (!root.length)
        return (struct slice){};
    return path_join(root, TEXT("target/dev-ios/ios-dev-host"));
}

static struct slice ios_bundle_in_pack(struct slice pack, struct slice *executable_name) {
    struct slice manifest_path = path_join(path_join(pack, TEXT("apple")), TEXT("manifest.json"));
    struct slice text = {};
    struct file_error io = {};
    struct slice parse_error = {};
    struct json manifest = {};
    if (!file_read_text(manifest_path, &text, &io)
        || !json_parse(text, &manifest, &parse_error) || manifest.kind != JSON_OBJECT)
        return (struct slice){};
    const struct json *hosts = json_get(&manifest, TEXT("hosts"));
    if (!hosts || hosts->kind != JSON_ARRAY)
        return (struct slice){};
    EACH (host, hosts->array) {
        if (host->kind != JSON_OBJECT)
            continue;
        const struct json *id = json_get(host, TEXT("id"));
        const struct json *flavor = json_get(host, TEXT("flavor"));
        const struct json *bundle = json_get(host, TEXT("bundle_dir"));
        if (id && flavor && bundle && id->kind == JSON_STRING && flavor->kind == JSON_STRING
            && bundle->kind == JSON_STRING && slice_is(id->string, "dev-sim")
            && slice_is(flavor->string, "development")) {
            const struct json *executable = json_get(host, TEXT("executable_name"));
            if (executable && executable->kind == JSON_STRING)
                *executable_name = executable->string;
            return path_join(pack, bundle->string);
        }
    }
    return (struct slice){};
}

static bool ios_safe_tree(struct slice path, struct slice *error) {
    struct file_information info = {};
    struct file_error io = {};
    if (!file_link_status(path, &info, &io))
        return ios_refuse(error, format("inspect iOS host pack entry `{}`: {}", path, io.text));
    if (info.kind != FILE_DIRECTORY && info.kind != FILE_REGULAR)
        return ios_refuse(error, format("iOS host pack contains a link or special file at `{}`", path));
    if (info.kind == FILE_REGULAR) {
        if (info.links != 1)
            return ios_refuse(error, format("iOS host pack file `{}` has hard links", path));
        return true;
    }
    struct directory_entry_list entries = {};
    if (!directory_entries(path, &entries, &io))
        return ios_refuse(error, format("read iOS host pack directory `{}`: {}", path, io.text));
    EACH (entry, entries) {
        struct slice name = text_caseless(entry->name);
        struct slice extension = {};
        bool private_name = slice_in(name, ".exact", ".git", ".git-credentials", ".ssh", ".aws",
                                     ".netrc", ".npmrc", ".env", ".secrets", "secrets",
                                     "secrets.json", "credentials.json", "app.json")
                            || slice_starts(name, TEXT(".env."))
                            || (slice_rsplit_once(name, TEXT("."), nullptr, &extension)
                                && slice_in(extension, "key", "pem", "p8", "p12", "pfx"));
        if (private_name)
            return ios_refuse(error, format("keep private configuration and signing keys outside iOS bundle resources (`{}`)",
                                            entry->path));
        if (!ios_safe_tree(entry->path, error))
            return false;
    }
    return true;
}

static bool ios_validate_pack(struct slice pack, struct slice bundle, struct slice executable_name,
                              struct slice *error) {
    struct slice manifest_path = path_join(path_join(pack, TEXT("apple")), TEXT("manifest.json"));
    struct file_information manifest_info = {};
    struct file_error io = {};
    if (!file_link_status(manifest_path, &manifest_info, &io)
        || manifest_info.kind != FILE_REGULAR || manifest_info.links != 1)
        return ios_refuse(error, format("iOS host pack manifest `{}` must be a regular, unlinked file: {}",
                                        manifest_path, io.text));
    struct slice canonical_pack = {}, canonical_manifest = {};
    if (!path_canonical(pack, &canonical_pack, &io)
        || !path_canonical(manifest_path, &canonical_manifest, &io)
        || !path_strip_prefix(canonical_manifest, canonical_pack).some)
        return ios_refuse(error, format("iOS host pack manifest `{}` escapes pack root `{}`",
                                        manifest_path, pack));
    struct slice text = {};
    struct slice parse_error = {};
    struct json manifest = {};
    if (!file_read_text(manifest_path, &text, &io) || !json_parse(text, &manifest, &parse_error)
        || manifest.kind != JSON_OBJECT)
        return ios_refuse(error, format("read or parse iOS host pack manifest `{}`: {}",
                                        manifest_path, parse_error.length ? parse_error : io.text));
    const struct json *version = json_get(&manifest, TEXT("schema_version"));
    const struct json *target = json_get(&manifest, TEXT("target"));
    const struct json *format_version = json_get(&manifest, TEXT("plan_format_version"));
    const struct json *contract = json_get(&manifest, TEXT("plan_format_contract"));
    const struct json *kernel = json_get(&manifest, TEXT("kernel_schema_digest"));
    const struct json *hosts = json_get(&manifest, TEXT("hosts"));
    if (!version || version->kind != JSON_UNSIGNED || version->whole != 1
        || !target || target->kind != JSON_STRING
        || !slice_equal(target->string, TEXT("aarch64-apple-ios-sim"))
        || !format_version || format_version->kind != JSON_UNSIGNED
        || format_version->whole != FORMAT_VERSION)
        return ios_refuse(error, TEXT("iOS Simulator host pack target, manifest schema or Plan Format version does not match this compiler."));
    struct slice core = format("{:016x}", (uint64_t)FORMAT_DIGEST);
    const struct json *core_digest = contract && contract->kind == JSON_OBJECT
                                         ? json_get(contract, TEXT("core_digest")) : nullptr;
    if (!core_digest || core_digest->kind != JSON_STRING || !slice_equal(core_digest->string, core))
        return ios_refuse(error, TEXT("iOS host pack Plan Format core digest does not match this compiler."));
    struct slice schema = format("{:016x}", (uint64_t)SCHEMA_DIGEST);
    if (!kernel || kernel->kind != JSON_STRING || !slice_equal(kernel->string, schema))
        return ios_refuse(error, TEXT("iOS host pack kernel schema digest does not match this compiler."));
    struct slice expected_digest = {};
    if (hosts && hosts->kind == JSON_ARRAY)
        EACH (host, hosts->array) {
            const struct json *id = host->kind == JSON_OBJECT ? json_get(host, TEXT("id")) : nullptr;
            const struct json *flavor = host->kind == JSON_OBJECT ? json_get(host, TEXT("flavor")) : nullptr;
            if (id && flavor && id->kind == JSON_STRING && flavor->kind == JSON_STRING
                && slice_is(id->string, "dev-sim") && slice_is(flavor->string, "development")) {
                const struct json *digest = json_get(host, TEXT("executable_sha256"));
                if (digest && digest->kind == JSON_STRING)
                    expected_digest = digest->string;
                break;
            }
        }
    if (!ios_safe_tree(bundle, error))
        return false;
    struct slice executable = path_join(bundle, executable_name);
    struct u8_list bytes = {};
    if (!expected_digest.length || !file_read(executable, &bytes, &io))
        return ios_refuse(error, format("iOS host pack has no readable development executable or SHA-256 record at `{}`.", executable));
    struct u8_x32 digest = sha256(text_of_bytes(bytes));
    if (!slice_equal(expected_digest, hex_text(digest.at, sizeof digest.at)))
        return ios_refuse(error, TEXT("iOS development host executable SHA-256 does not match its Rust host manifest."));
    return true;
}

static bool ios_copy_tree(struct slice from, struct slice to, struct slice *error) {
    struct file_error io = {};
    if (!directory_make_all(to, &io))
        return ios_refuse(error, format("create iOS staging directory `{}`: {}", to, io.text));
    struct directory_entry_list entries = {};
    if (!directory_entries(from, &entries, &io))
        return ios_refuse(error, format("read iOS host pack bundle `{}`: {}", from, io.text));
    EACH (entry, entries) {
        struct slice destination = path_join(to, entry->name);
        if (entry->kind == FILE_DIRECTORY) {
            if (!ios_copy_tree(entry->path, destination, error))
                return false;
        } else if (entry->kind == FILE_REGULAR && !file_copy(entry->path, destination, &io))
            return ios_refuse(error, format("copy iOS host pack file `{}`: {}", entry->path, io.text));
        else if (entry->kind != FILE_REGULAR)
            return ios_refuse(error, format("iOS host pack contains an unsupported bundle entry `{}`",
                                            entry->path));
    }
    return true;
}

static struct slice ios_xml_text(struct slice text) {
    struct builder xml = {};
    for (uint32_t i = 0; i < text.length; ++i)
        switch (text.at[i]) {
        case '&': put_text(&xml, "&amp;"); break;
        case '<': put_text(&xml, "&lt;"); break;
        case '>': put_text(&xml, "&gt;"); break;
        case '"': put_text(&xml, "&quot;"); break;
        case '\'': put_text(&xml, "&apos;"); break;
        default: put_byte(&xml, text.at[i]); break;
        }
    return built(&xml);
}

static bool ios_plist_set(struct slice *plist, struct slice key, struct slice value,
                          bool insert_if_missing, struct slice *error) {
    struct slice key_xml = ios_xml_text(key);
    struct slice value_xml = ios_xml_text(value);
    struct slice start = format("<key>{}</key>", key_xml);
    uint32_t at = slice_find(*plist, start, 0);
    if (at == NONE && !insert_if_missing)
        return ios_refuse(error, format("iOS development host Info.plist has no `{}` key", key));
    if (at == NONE) {
        struct slice before = {}, after = {};
        if (!slice_rsplit_once(*plist, TEXT("</dict>"), &before, &after))
            return ios_refuse(error, TEXT("iOS development host Info.plist has no closing dictionary."));
        *plist = format("{}<key>{}</key><string>{}</string></dict>{}", before, key_xml,
                        value_xml, after);
        return true;
    }
    struct slice after = slice_from(*plist, at + start.length);
    struct slice open = TEXT("<string>"), close = TEXT("</string>");
    uint32_t begin = slice_find(after, open, 0);
    if (begin == NONE)
        return ios_refuse(error, format("iOS development host Info.plist `{}` is not a string", key));
    struct slice tail = slice_from(after, begin + open.length);
    uint32_t end = slice_find(tail, close, 0);
    if (end == NONE)
        return ios_refuse(error, format("iOS development host Info.plist `{}` string is incomplete", key));
    if (slice_equal(slice_to(tail, end), value_xml))
        return true;
    struct slice old_entry = slice_to(tail, end + close.length);
    struct slice new_entry = format("{}</string>", value_xml);
    struct slice replaced_tail = slice_replace_first(tail, old_entry, new_entry);
    if (slice_equal(replaced_tail, tail))
        return ios_refuse(error, format("cannot stamp `{}` in iOS development host Info.plist", key));
    struct builder updated = {};
    put(&updated, slice_to(*plist, at + start.length + begin + open.length));
    put(&updated, replaced_tail);
    *plist = built(&updated);
    return true;
}

bool dev_apple_build_ios(const struct cli_session_params *params, uint64_t generation,
                         struct dev_apple_ios_product *product, struct slice *error) {
    if (!params || !product || !error)
        return false;
    *product = (struct dev_apple_ios_product){};
    *error = (struct slice){};
    struct slice pack = ios_pack(params);
    struct slice manifest = path_join(path_join(pack, TEXT("apple")), TEXT("manifest.json"));
    if (!pack.length || !path_is_file(manifest))
        return ios_refuse(error, format(
            "iOS development host pack is missing; provide an unsigned local ios-dev-host pack with EXACT_IOS_DEV_HOST_PACK (looked for `{}`).",
            manifest.length ? manifest : TEXT("target/dev-ios/ios-dev-host/apple/manifest.json")));
    struct slice executable_name = {};
    struct slice bundle = ios_bundle_in_pack(pack, &executable_name);
    if (!bundle.length || !executable_name.length)
        return ios_refuse(error, TEXT("iOS Simulator host pack manifest has no `dev-sim` bundle with its declared regular executable."));
    struct slice canonical_pack = {}, canonical_bundle = {};
    struct file_error canonical_error = {};
    if (!path_canonical(pack, &canonical_pack, &canonical_error)
        || !path_canonical(bundle, &canonical_bundle, &canonical_error)
        || !path_strip_prefix(canonical_bundle, canonical_pack).some)
        return ios_refuse(error, format("iOS host pack bundle `{}` escapes its pack root `{}`",
                                        bundle, pack));
    if (!path_is_file(path_join(bundle, executable_name)))
        return ios_refuse(error, TEXT("iOS Simulator host pack `dev-sim` bundle has no declared regular executable."));
    if (!ios_validate_pack(pack, bundle, executable_name, error))
        return false;

    struct slice entry = path_join(params->cwd, TEXT("app.contract"));
    struct compile_session compile =
        compile_session_for_target((struct slice_option){true, TEXT("ios")});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_compile_path_ported_for_target(&compile, entry, TEXT("ios"),
                                                        &compiled, &errors)) {
        struct builder diagnostic = {};
        EACH (item, errors)
            put(&diagnostic, format("{}{}\n", item->id.length ? format("{}: ", item->id)
                                                               : (struct slice){},
                                    item->message));
        return ios_refuse(error, built(&diagnostic));
    }
    if (compiled.kind != PORT_COMPILED_ORDINARY)
        return ios_refuse(error, TEXT("iOS development staging currently requires an ordinary Plan; collection bundle stamping is not available in C23."));

    struct manifest app_manifest = {};
    if (!manifest_read(params->cwd, &app_manifest, error))
        return false;
    const struct json *app = json_get(&app_manifest.json, TEXT("app"));
    const struct json *app_id = app && app->kind == JSON_OBJECT ? json_get(app, TEXT("id")) : nullptr;
    const struct json *host = json_get(&app_manifest.json, TEXT("host"));
    const struct json *ios = host && host->kind == JSON_OBJECT ? json_get(host, TEXT("ios")) : nullptr;
    const struct json *ios_id = ios && ios->kind == JSON_OBJECT ? json_get(ios, TEXT("bundleId")) : nullptr;
    if (ios_id && ios_id->kind == JSON_STRING)
        app_id = ios_id;
    if (!app_id || app_id->kind != JSON_STRING || !app_id->string.length)
        return ios_refuse(error, TEXT("set `app.id` or `host.ios.bundleId` in app.json before staging an iOS development bundle."));
    const struct json *app_name = json_get(&app_manifest.json, TEXT("name"));
    if (!app_name || app_name->kind != JSON_STRING || !app_name->string.length)
        app_name = app && app->kind == JSON_OBJECT ? json_get(app, TEXT("name")) : nullptr;
    if (!app_name || app_name->kind != JSON_STRING || !app_name->string.length)
        return ios_refuse(error, TEXT("set `app.name` in app.json before staging an iOS development bundle."));

    struct slice cache = path_join(path_join(params->cwd, TEXT(".exact")), TEXT("dev-ios"));
    struct file_error io = {};
    if (!directory_make_all(cache, &io))
        return ios_refuse(error, format("create iOS development staging root `{}`: {}", cache, io.text));
    struct slice destination = path_join(cache, format("prepared-gen-{}", generation));
    if (path_exists(destination))
        return ios_refuse(error, format("iOS development staging bundle `{}` already exists; choose a new generation", destination));
    if (!ios_copy_tree(bundle, destination, error))
        return false;
    struct slice app_assets = path_join(params->cwd, TEXT("assets"));
    if (path_is_directory(app_assets)) {
        struct slice staged_assets = path_join(destination, TEXT("assets"));
        if (path_exists(staged_assets)) {
            (void)directory_remove_all(destination, nullptr);
            return ios_refuse(error, TEXT("the iOS host pack already contains `assets`; app resources cannot replace host resources."));
        }
        if (!ios_safe_tree(app_assets, error) || !ios_copy_tree(app_assets, staged_assets, error)) {
            (void)directory_remove_all(destination, nullptr);
            return false;
        }
    } else if (path_exists(app_assets)) {
        (void)directory_remove_all(destination, nullptr);
        return ios_refuse(error, TEXT("app `assets` must be a regular directory, not a link or special file."));
    }

    struct slice plist_path = path_join(destination, TEXT("Info.plist"));
    struct slice plist = {};
    if (!file_read_text(plist_path, &plist, &io)) {
        (void)directory_remove_all(destination, nullptr);
        return ios_refuse(error, format("read staged iOS Info.plist `{}`: {}", plist_path, io.text));
    }
    if (!ios_plist_set(&plist, TEXT("CFBundleIdentifier"), app_id->string, false, error)
        || !ios_plist_set(&plist, TEXT("CFBundleDisplayName"), app_name->string, true, error)
        || !ios_plist_set(&plist, TEXT("CFBundleName"), app_name->string, false, error)) {
        (void)directory_remove_all(destination, nullptr);
        return false;
    }
    if (!file_write_text(plist_path, plist, &io)) {
        (void)directory_remove_all(destination, nullptr);
        return ios_refuse(error, format("write staged iOS Info.plist `{}`: {}", plist_path, io.text));
    }
    struct u8_list bytes = plan_encode(&compiled.ordinary.first);
    struct slice plan_path = path_join(destination, TEXT("hello.plan"));
    if (!file_write(plan_path, bytes, &io)) {
        (void)directory_remove_all(destination, nullptr);
        return ios_refuse(error, format("write staged iOS Plan `{}`: {}", plan_path, io.text));
    }
    product->bundle = destination;
    product->executable = path_join(destination, executable_name);
    product->identifier = app_id->string;
    return true;
}
