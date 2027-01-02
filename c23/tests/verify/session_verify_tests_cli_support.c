// session/verify/tests/cli.rs: isolated app fixtures for the C CLI integration cases.
#include "session_verify_tests_cli_support.h"
#define json_member json_envelope_member
#include "session_verify_tests_support_program.h"
#undef json_member

#include <errno.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool session_verify_tests_cli_write(struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

bool session_verify_tests_cli_write_file(struct slice app, struct slice name,
                                         struct slice contents) {
    return session_verify_tests_cli_write(path_join(app, name), contents);
}

static bool session_verify_tests_cli_remove_path(struct slice path) {
    DIR *dir = opendir(slice_c(path));
    if (!dir)
        return unlink(slice_c(path)) == 0 || rmdir(slice_c(path)) == 0;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (slice_is(slice_of(entry->d_name), ".") || slice_is(slice_of(entry->d_name), ".."))
            continue;
        struct slice child = path_join(path, slice_of(entry->d_name));
        struct stat info = {};
        if (lstat(slice_c(child), &info) != 0) {
            ok = false;
        } else if (S_ISDIR(info.st_mode)) {
            ok = session_verify_tests_cli_remove_path(child) && ok;
        } else {
            ok = unlink(slice_c(child)) == 0 && ok;
        }
    }
    ok = closedir(dir) == 0 && ok;
    return rmdir(slice_c(path)) == 0 && ok;
}

bool session_verify_tests_cli_remove(struct slice app) {
    return session_verify_tests_cli_remove_path(app);
}

static bool session_verify_tests_cli_copy_path(struct slice from, struct slice to) {
    struct stat info = {};
    if (lstat(slice_c(from), &info) != 0)
        return false;
    if (S_ISDIR(info.st_mode)) {
        struct stat destination = {};
        if (lstat(slice_c(to), &destination) != 0) {
            if (errno != ENOENT || mkdir(slice_c(to), info.st_mode & 0777) != 0)
                return false;
        } else if (!S_ISDIR(destination.st_mode)) {
            return false;
        }
        DIR *dir = opendir(slice_c(from));
        if (!dir)
            return false;
        bool ok = true;
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (slice_is(slice_of(entry->d_name), ".") || slice_is(slice_of(entry->d_name), ".."))
                continue;
            ok = session_verify_tests_cli_copy_path(path_join(from, slice_of(entry->d_name)),
                                                    path_join(to, slice_of(entry->d_name)))
                 && ok;
        }
        return closedir(dir) == 0 && ok;
    }
    if (S_ISLNK(info.st_mode)) {
        char target[4096];
        ssize_t size = readlink(slice_c(from), target, sizeof target);
        if (size < 0 || (size_t)size == sizeof target)
            return false;
        target[size] = 0;
        return symlink(target, slice_c(to)) == 0;
    }
    if (!S_ISREG(info.st_mode))
        return false;
    FILE *input = fopen(slice_c(from), "rb");
    FILE *output = fopen(slice_c(to), "wb");
    if (!input || !output) {
        if (input)
            fclose(input);
        if (output)
            fclose(output);
        return false;
    }
    uint8_t bytes[16384];
    bool ok = true;
    size_t got;
    while ((got = fread(bytes, 1, sizeof bytes, input)) != 0) {
        if (fwrite(bytes, 1, got, output) != got) {
            ok = false;
            break;
        }
    }
    ok = !ferror(input) && fclose(input) == 0 && fclose(output) == 0 && ok;
    return ok;
}

struct session_verify_tests_cli_app session_verify_tests_cli_app_copy(struct slice source) {
    struct slice root = path_join(slice_of("."), source);
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T";
    struct slice pattern = format("{}/exact-verify-cli-copy-XXXXXX", slice_of(tmp));
    char *created = mkdtemp((char *)pattern.at);
    if (!created)
        return (struct session_verify_tests_cli_app){};
    struct slice app = slice_of(created);
    bool ok = session_verify_tests_cli_copy_path(root, app);
    if (!ok) {
        session_verify_tests_cli_remove_path(app);
        return (struct session_verify_tests_cli_app){};
    }
    return (struct session_verify_tests_cli_app){.path = app, .live = true};
}

struct session_verify_tests_cli_app session_verify_tests_cli_app_new(
    struct slice contract, struct slice test_contract, struct slice manifest) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T";
    struct slice pattern = format("{}/exact-verify-cli-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return (struct session_verify_tests_cli_app){};
    struct slice app = slice_of(root);
    bool ok = session_verify_tests_cli_write(path_join(app, TEXT("app.contract")), contract);
    if (ok && test_contract.length)
        ok = session_verify_tests_cli_write(path_join(app, TEXT("app.test.contract")), test_contract);
    if (ok && manifest.length)
        ok = session_verify_tests_cli_write(path_join(app, TEXT("app.json")), manifest);
    if (!ok) {
        session_verify_tests_cli_remove_path(app);
        return (struct session_verify_tests_cli_app){};
    }
    return (struct session_verify_tests_cli_app){.path = app, .live = true};
}

static const Json *session_verify_tests_cli_envelope_member(const Json *object,
                                                            const char *key) {
    if (!object || object->kind != J_OBJECT)
        return nullptr;
    for (const Json *item = object->first; item; item = item->next)
        if (item->key && strcmp(item->key, key) == 0)
            return item;
    return nullptr;
}

static struct json session_verify_tests_cli_import_json(const Json *value) {
    if (!value)
        return json_null();
    switch (value->kind) {
    case J_NULL:
        return json_null();
    case J_STRING:
        return json_text(slice_of(value->text ? value->text : ""));
    case J_NUMBER:
        return json_u64(value->number < 0 ? 0 : (uint64_t)value->number);
    case J_BOOL:
        return json_bool(value->number != 0);
    case J_ARRAY: {
        struct json_list items = {};
        for (const Json *item = value->first; item; item = item->next)
            PUSH(&items, session_verify_tests_cli_import_json(item));
        return json_array(items);
    }
    case J_OBJECT: {
        struct json object = json_object();
        for (const Json *item = value->first; item; item = item->next) {
            if (item->key)
                json_set(&object, slice_of(item->key), session_verify_tests_cli_import_json(item));
        }
        return object;
    }
    default:
        return json_null();
    }
}

static struct cli_outcome session_verify_tests_cli_import_envelope(const Json *envelope) {
    const Json *result = session_verify_tests_cli_envelope_member(envelope, "result");
    const Json *findings = session_verify_tests_cli_envelope_member(envelope, "findings");
    const Json *next = session_verify_tests_cli_envelope_member(envelope, "next");
    struct cli_outcome out = {.result = session_verify_tests_cli_import_json(result)};
    if (findings && findings->kind == J_ARRAY) {
        for (const Json *item = findings->first; item; item = item->next)
            PUSH(&out.findings, session_verify_tests_cli_import_json(item));
    }
    if (next && next->kind == J_ARRAY) {
        for (const Json *item = next->first; item; item = item->next) {
            const Json *argv_json = session_verify_tests_cli_envelope_member(item, "argv");
            const Json *why_json = session_verify_tests_cli_envelope_member(item, "why");
            struct cli_next row = {.why = why_json && why_json->text
                                               ? slice_of(why_json->text)
                                               : (struct slice){}};
            if (argv_json && argv_json->kind == J_ARRAY)
                for (const Json *word = argv_json->first; word; word = word->next)
                    if (word->kind == J_STRING)
                        PUSH(&row.argv, slice_of(word->text));
            PUSH(&out.next, row);
        }
    }
    return out;
}

struct cli_outcome session_verify_tests_cli_command(struct slice app, struct slice_list args) {
    struct file_error error = {};
    struct slice running = {}, executable = {};
    if (!program_path(&running, &error)
        || !verify_session_verify_tests_support_program_exact(running, &executable))
        return (struct cli_outcome){};
    struct slice_list words = {};
    PUSH(&words, executable);
    for (uint32_t i = 0; i < args.count; i++)
        PUSH(&words, args.at[i]);
    struct process process = {
        .words = words,
        .directory = app,
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result output = {};
    if (!process_run(&process, &output, &error))
        return (struct cli_outcome){};
    Document document = {};
    struct slice status = format("exit {}", output.code);
    struct slice parse_error = {};
    const Json *envelope = verify_session_verify_tests_support_program_envelope(
        &document, output.output, status, output.errors, &parse_error);
    const Json *exit_code =
        session_verify_tests_cli_envelope_member(envelope, "exit_code");
    if (!exit_code || exit_code->kind != J_NUMBER || exit_code->number != output.code)
        return (struct cli_outcome){};
    return session_verify_tests_cli_import_envelope(envelope);
}

static struct cli_outcome session_verify_tests_cli_run_command(struct slice app, uint64_t depth,
                                                               bool handle) {
    struct slice depth_text = format("{}", depth);
    struct slice_list args = {};
    PUSH(&args, TEXT("verify"));
    PUSH(&args, TEXT("--json"));
    PUSH(&args, TEXT("--depth"));
    PUSH(&args, depth_text);
    if (handle)
        PUSH(&args, TEXT("--handle"));
    return session_verify_tests_cli_command(app, args);
}

struct cli_outcome session_verify_tests_cli_run(struct slice app, uint64_t depth) {
    return session_verify_tests_cli_run_command(app, depth, false);
}

struct cli_outcome session_verify_tests_cli_run_states(struct slice app, uint64_t depth,
                                                       uint64_t states) {
    struct slice depth_text = format("{}", depth);
    struct slice states_text = format("{}", states);
    struct slice_list args = {};
    PUSH(&args, TEXT("verify"));
    PUSH(&args, TEXT("--json"));
    PUSH(&args, TEXT("--depth"));
    PUSH(&args, depth_text);
    PUSH(&args, TEXT("--states"));
    PUSH(&args, states_text);
    return session_verify_tests_cli_command(app, args);
}

struct cli_outcome session_verify_tests_cli_run_handle(struct slice app, uint64_t depth) {
    return session_verify_tests_cli_run_command(app, depth, true);
}

const struct json *session_verify_tests_cli_claim(const struct cli_outcome *outcome,
                                                  struct slice fact) {
    const struct slice names[] = {TEXT("properties"), TEXT("claims")};
    for (uint32_t j = 0; j < sizeof names / sizeof names[0]; j++) {
        const struct json *list = json_get(&outcome->result, names[j]);
        if (!list || list->kind != JSON_ARRAY)
            continue;
        for (uint32_t i = 0; i < list->array.count; i++) {
            const struct json *name = json_get(&list->array.at[i], TEXT("fact"));
            if (name && name->kind == JSON_STRING && slice_equal(name->string, fact))
                return &list->array.at[i];
        }
    }
    return nullptr;
}

bool session_verify_tests_cli_is(const struct json *value, struct slice expected) {
    return value && value->kind == JSON_STRING && slice_equal(value->string, expected);
}

bool session_verify_tests_cli_contains(const struct json *value, struct slice expected) {
    return value && value->kind == JSON_STRING && slice_contains(value->string, expected);
}
