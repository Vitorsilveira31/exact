// engine/carrier/src/build.rs::built. The transport adapter is intentionally not
// included: this function builds and returns an executable path only.
#include "verify_process_carrier_built.h"
#include "verify_process_carrier_inputs.h"

#include "../../base/file.h"
#include "../../base/outside.h"

#include <stdlib.h>

#define MARKER "carrier.key"

static bool is_cancelled(void *token, bool (*cancelled)(void *)) {
    return cancelled && cancelled(token);
}

static bool refuse(struct slice *error, struct slice why) {
    *error = why;
    return false;
}

static struct slice construct_source(struct slice source) {
    struct slice path = format("app_data::{}", source);
    uint32_t split = NONE;
    for (uint32_t i = 0; i + 1 < path.length; ++i)
        if (path.at[i] == ':' && path.at[i + 1] == ':') split = i;
    struct slice folder = split == NONE ? TEXT("app_data") : slice_range(path, 0, split);
    struct slice name = split == NONE ? source :
        slice_range(path, split + 2, path.length);
    return format("{{ use exact_engine_carrier::source::*; const {}: () = (); (&Of::<{}>::new()).make({{ use {}::*; {} }}) }}",
                  name, path, folder, name);
}

static bool write_text(struct slice path, struct slice text, struct slice *error) {
    struct file_error io = {};
    if (!file_write_text(path, text, &io))
        return refuse(error, format("{}: {}", path, io.text));
    return true;
}

static struct slice cargo_error_tail(struct slice text) {
    struct slice_list lines = {};
    for (uint32_t start = 0; start < text.length;) {
        uint32_t end = start;
        while (end < text.length && text.at[end] != '\n') ++end;
        PUSH(&lines, slice_range(text, start, end));
        start = end + (end < text.length);
    }
    struct builder tail = {};
    uint32_t first = lines.count > 20 ? lines.count - 20 : 0;
    for (uint32_t i = first; i < lines.count; ++i) {
        if (i > first) put_byte(&tail, '\n');
        put(&tail, lines.at[i]);
    }
    return built(&tail);
}

static bool run_cargo(struct slice cwd, struct slice_list words, struct slice *stdout_text,
                      struct slice *stderr_text, struct slice *error,
                      void *token, bool (*cancelled)(void *)) {
    struct process command = {
        .words = words,
        .directory = cwd,
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result = {};
    struct file_error io = {};
    if (!process_run_cancellable(&command, &result, &io, token, cancelled))
        return refuse(error, is_cancelled(token, cancelled) ? TEXT("cancelled") :
                      format("cargo did not run: {}", io.text));
    *stdout_text = result.output;
    *stderr_text = result.errors;
    if (result.code != 0) return refuse(error, cargo_error_tail(result.errors));
    return true;
}

static void cargo_base(struct slice_list *words, struct slice action, struct slice manifest) {
    PUSH(words, TEXT("cargo"));
    PUSH(words, action);
    PUSH(words, TEXT("--quiet"));
    PUSH(words, TEXT("--manifest-path"));
    PUSH(words, manifest);
    PUSH(words, TEXT("--config"));
    PUSH(words, TEXT("profile.dev.panic=\"unwind\""));
    PUSH(words, TEXT("--config"));
    PUSH(words, TEXT("profile.release.panic=\"unwind\""));
}

static bool complete_lock(const struct verify_carrier_inputs *inputs, struct slice dir,
                          struct slice *error, void *token, bool (*cancelled)(void *)) {
    struct slice joined;
    if (!verify_carrier_lock_joined(inputs->app_lock, inputs->has_app_lock,
                                    inputs->exact_lock, &joined, error)) return false;
    struct slice lock_path = path_join(dir, TEXT("Cargo.lock"));
    if (!write_text(lock_path, joined, error)) return false;

    struct slice manifest = path_join(dir, TEXT("Cargo.toml"));
    struct slice_list update = {};
    cargo_base(&update, TEXT("update"), manifest);
    PUSH(&update, TEXT("--workspace"));
    PUSH(&update, TEXT("--offline"));
    struct slice stdout_text = {}, stderr_text = {};
    struct slice why = {};
    bool has_cargo_error = !run_cargo(inputs->data, update, &stdout_text, &stderr_text, &why, token, cancelled);
    if (is_cancelled(token, cancelled)) return refuse(error, TEXT("cancelled"));
    if (has_cargo_error && inputs->has_app_lock) {
        struct slice_list online = {};
        cargo_base(&online, TEXT("update"), manifest);
        PUSH(&online, TEXT("--workspace"));
        has_cargo_error = !run_cargo(inputs->data, online, &stdout_text, &stderr_text, &why, token, cancelled);
    }
    struct slice lock_text;
    struct file_error io = {};
    if (!file_read_text(lock_path, &lock_text, &io))
        return refuse(error, format("{}: {}", lock_path, io.text));
    return verify_carrier_lock_refusal(
        lock_text, inputs->app_lock, inputs->has_app_lock, inputs->exact_lock,
        path_join(inputs->lock_folder, TEXT("Cargo.toml")), why, has_cargo_error, error);
}

static struct slice artifact_from_messages(struct slice messages, struct slice *error) {
    for (uint32_t start = 0; start < messages.length;) {
        uint32_t end = start;
        while (end < messages.length && messages.at[end] != '\n') ++end;
        struct json message = {};
        struct slice ignored = {};
        if (json_parse(slice_range(messages, start, end), &message, &ignored) &&
            message.kind == JSON_OBJECT) {
            struct json reason = json_member(&message, TEXT("reason"));
            struct json target = json_member(&message, TEXT("target"));
            struct json target_name = json_member(&target, TEXT("name"));
            struct json executable = json_member(&message, TEXT("executable"));
            if (reason.kind == JSON_STRING && slice_is(reason.string, "compiler-artifact") &&
                target_name.kind == JSON_STRING && slice_is(target_name.string, "exact-carrier") &&
                executable.kind == JSON_STRING)
                return executable.string;
        }
        start = end + (end < messages.length);
    }
    *error = TEXT("Cargo did not report the exact-carrier executable");
    return (struct slice){};
}

static bool build_product(const struct verify_carrier_module *module,
                          const struct verify_carrier_inputs *inputs, struct slice dir,
                          struct slice target, struct slice *product, struct slice *error,
                          void *token, bool (*cancelled)(void *)) {
    struct slice manifest = path_join(dir, TEXT("Cargo.toml"));
    struct slice source = path_join(dir, TEXT("main.rs"));
    struct slice main = format("#![allow(warnings)]\nfn main() {{\n    exact_engine_carrier::serve({});\n}}\n",
                               construct_source(module->source));
    if (!write_text(manifest, inputs->manifest, error) || !write_text(source, main, error) ||
        !complete_lock(inputs, dir, error, token, cancelled)) return false;

    struct slice_list build = {};
    cargo_base(&build, TEXT("build"), manifest);
    if (inputs->has_app_lock)
        PUSH(&build, TEXT("--locked"));
    else
        PUSH(&build, TEXT("--offline"));
    PUSH(&build, TEXT("--message-format=json-render-diagnostics"));
    PUSH(&build, TEXT("--target-dir"));
    PUSH(&build, target);
    struct slice stdout_text = {}, stderr_text = {};
    if (!run_cargo(inputs->data, build, &stdout_text, &stderr_text, error, token, cancelled))
        return refuse(error, format("the data crate did not build:\n{}", *error));
    *product = artifact_from_messages(stdout_text, error);
    return product->length != 0;
}

static bool cache_lock(struct slice root, int32_t *fd, struct slice *error,
                       void *token, bool (*cancelled)(void *)) {
    struct slice lock_path = path_join(root, TEXT("build.lock"));
    struct file_error io = {};
    if (!file_open(lock_path, (struct file_options){.read = true, .write = true, .create = true},
                   fd, &io))
        return refuse(error, format("{}: {}", lock_path, io.text));
    for (;;) {
        if (is_cancelled(token, cancelled)) {
            file_close(*fd);
            return refuse(error, TEXT("cancelled"));
        }
        if (file_try_lock(*fd, &io)) return true;
        if (io.kind != FILE_WOULD_BLOCK) {
            file_close(*fd);
            return refuse(error, format("{}: {}", lock_path, io.text));
        }
        pause_for(INT64_C(10000000));
    }
}

static struct slice cached(struct slice root, struct slice key) {
    struct slice dir = path_join(root, key);
    struct slice executable = path_join(dir, TEXT("carrier"));
    struct slice marker = path_join(dir, TEXT(MARKER));
    struct slice recorded = {};
    struct file_error io = {};
    if (path_is_file(executable) && file_read_text(marker, &recorded, &io) &&
        slice_equal(recorded, key)) return executable;
    return (struct slice){};
}

static bool keep_product(struct slice product, struct slice root, struct slice key,
                         struct slice *executable, struct slice *error) {
    struct slice dir = path_join(root, key);
    struct slice final = path_join(dir, TEXT("carrier"));
    struct slice stage = format("{}.{}.new", final, (uint64_t)process_id());
    struct file_error io = {};
    if (!file_copy(product, stage, &io)) {
        *error = format("{}: {}", stage, io.text);
        return false;
    }
    if (!file_rename(stage, final, &io)) {
        (void)file_remove(stage, nullptr);
        *error = format("{}: {}", final, io.text);
        return false;
    }
    if (!write_text(path_join(dir, TEXT(MARKER)), key, error)) {
        (void)file_remove(final, nullptr);
        return false;
    }
    *executable = final;
    return true;
}

struct verify_carrier_build_result verify_carrier_built_for_app_cancellable(
    struct slice app, struct slice checkout, void *token, bool (*cancelled)(void *)) {
    struct verify_carrier_build_result result = {.kind = VERIFY_CARRIER_NO_APP};
    struct verify_carrier_module module = {};
    struct slice error = {};
    if (!verify_carrier_module_read(app, &module, &error)) {
        if (!error.length) result.kind = VERIFY_CARRIER_NO_MODULE;
        else result.refusal = error;
        return result;
    }
    struct slice tree;
    struct file_error io = {};
    if (!path_canonical(checkout, &tree, &io)) {
        result.refusal = format("Rust SDK {}: {}", checkout, io.text);
        return result;
    }

    struct slice generated_manifest;
    if (!verify_carrier_manifest(&module, tree, &generated_manifest, &error)) {
        result.refusal = error;
        return result;
    }
    struct slice root = path_join(module.app, TEXT(".exact/carrier"));
    if (!directory_make_all(root, &io)) {
        result.refusal = format("{}: {}", root, io.text);
        return result;
    }
    struct slice absolute_root;
    if (!path_canonical(root, &absolute_root, &io)) {
        result.refusal = format("{}: {}", root, io.text);
        return result;
    }
    root = absolute_root;
    struct verify_carrier_inputs inputs = {};
    if (!verify_carrier_inputs_new(&module, tree, generated_manifest, &inputs, &error)) {
        result.refusal = error;
        return result;
    }
    inputs.manifest = generated_manifest;
    struct slice key;
    if (!verify_carrier_inputs_digest(&inputs, module.source, &key, &error)) {
        result.refusal = error;
        return result;
    }

    int32_t lock_fd = -1;
    if (!cache_lock(root, &lock_fd, &error, token, cancelled)) {
        result.refusal = error;
        return result;
    }
    struct slice executable = cached(root, key);
    if (!executable.length) {
        struct slice dir = path_join(root, key);
        if (!directory_make_all(dir, &io)) {
            error = format("{}: {}", dir, io.text);
        } else {
            struct slice product = {};
            struct slice target = path_join(root, TEXT("target"));
            if (build_product(&module, &inputs, dir, target, &product, &error, token, cancelled))
                (void)keep_product(product, root, key, &executable, &error);
        }
    }
    file_unlock(lock_fd);
    file_close(lock_fd);
    if (!executable.length) {
        result.refusal = error;
        return result;
    }
    result.kind = VERIFY_CARRIER_BUILT;
    result.executable = executable;
    return result;
}

struct verify_carrier_build_result verify_carrier_built_for_app(struct slice app,
                                                                struct slice checkout) {
    return verify_carrier_built_for_app_cancellable(app, checkout, nullptr, nullptr);
}
