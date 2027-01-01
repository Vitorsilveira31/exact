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
            && bundle->kind == JSON_STRING && slice_is(id->string, "dev-device")
            && slice_is(flavor->string, "development")) {
            const struct json *executable = json_get(host, TEXT("executable_name"));
            if (executable && executable->kind == JSON_STRING)
                *executable_name = executable->string;
            return path_join(pack, bundle->string);
        }
    }
    return (struct slice){};
}

static bool ios_validate_pack(struct slice pack, struct slice bundle, struct slice executable_name,
                              struct slice *error) {
    struct slice manifest_path = path_join(path_join(pack, TEXT("apple")), TEXT("manifest.json"));
    struct slice text = {};
    struct file_error io = {};
    struct slice parse_error = {};
    struct json manifest = {};
    if (!file_read_text(manifest_path, &text, &io) || !json_parse(text, &manifest, &parse_error)
        || manifest.kind != JSON_OBJECT)
        return ios_refuse(error, format("read or parse iOS host pack manifest `{}`: {}",
                                        manifest_path, parse_error.length ? parse_error : io.text));
    const struct json *version = json_get(&manifest, TEXT("schema_version"));
    const struct json *format_version = json_get(&manifest, TEXT("plan_format_version"));
    const struct json *contract = json_get(&manifest, TEXT("plan_format_contract"));
    const struct json *kernel = json_get(&manifest, TEXT("kernel_schema_digest"));
    const struct json *hosts = json_get(&manifest, TEXT("hosts"));
    if (!version || version->kind != JSON_UNSIGNED || version->whole != 1
        || !format_version || format_version->kind != JSON_UNSIGNED
        || format_version->whole != FORMAT_VERSION)
        return ios_refuse(error, TEXT("iOS host pack manifest schema or Plan Format version does not match this compiler."));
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
                && slice_is(id->string, "dev-device") && slice_is(flavor->string, "development")) {
                const struct json *digest = json_get(host, TEXT("executable_sha256"));
                if (digest && digest->kind == JSON_STRING)
                    expected_digest = digest->string;
                break;
            }
        }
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
    }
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
    if (!bundle.length || !executable_name.length || !path_is_file(path_join(bundle, executable_name)))
        return ios_refuse(error, TEXT("iOS host pack manifest has no development `dev-device` bundle with its declared regular executable."));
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

    struct slice cache = path_join(path_join(params->cwd, TEXT(".exact")), TEXT("dev-ios"));
    struct file_error io = {};
    if (!directory_make_all(cache, &io))
        return ios_refuse(error, format("create iOS development staging root `{}`: {}", cache, io.text));
    struct slice destination = path_join(cache, format("prepared-gen-{}", generation));
    if (path_exists(destination))
        return ios_refuse(error, format("iOS development staging bundle `{}` already exists; choose a new generation", destination));
    if (!ios_copy_tree(bundle, destination, error))
        return false;

    struct u8_list bytes = plan_encode(&compiled.ordinary.first);
    struct slice plan_path = path_join(destination, TEXT("hello.plan"));
    if (!file_write(plan_path, bytes, &io)) {
        (void)directory_remove_all(destination, nullptr);
        return ios_refuse(error, format("write staged iOS Plan `{}`: {}", plan_path, io.text));
    }
    product->bundle = destination;
    product->executable = path_join(destination, executable_name);
    return true;
}
