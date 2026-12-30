// cli/src/ops/module.rs and modules/schema/src/local/install.rs
#ifndef _WIN32
#include "module-install.h"
#include "../base/file.h"
#include "../modules/modules.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

struct provider_file {
    const char *provider, *folder, *name, *source;
};

static const struct provider_file provider_files[] = {
    {"audio", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/audio/module.contract" suffix(, 0)
    }},
    {"audio", "ios", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/audio/Provider.swift" suffix(, 0)
    }},
    {"audio", "android", "Audio.kt", (const char[]){
#embed "../../../modules/schema/src/local/install/audio/Audio.kt" suffix(, 0)
    }},
    {"audio", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/audio/index.mjs" suffix(, 0)
    }},
    {"camera", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/camera/module.contract" suffix(, 0)
    }},
    {"camera", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/camera/Provider.swift" suffix(, 0)
    }},
    {"camera", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/camera/index.mjs" suffix(, 0)
    }},
    {"contacts", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/contacts/module.contract" suffix(, 0)
    }},
    {"contacts", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/contacts/Provider.swift" suffix(, 0)
    }},
    {"documents", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/documents/module.contract" suffix(, 0)
    }},
    {"documents", "android", "Documents.kt", (const char[]){
#embed "../../../modules/schema/src/local/install/documents/Documents.kt" suffix(, 0)
    }},
    {"group-storage", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/group-storage/module.contract" suffix(, 0)
    }},
    {"group-storage", "ios", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/group-storage/Provider.swift" suffix(, 0)
    }},
    {"group-storage", "ios", "Files.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/group-storage/Files.swift" suffix(, 0)
    }},
    {"maps", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/maps/module.contract" suffix(, 0)
    }},
    {"maps", nullptr, "package.json", (const char[]){
#embed "../../../modules/schema/src/local/install/maps/package.json" suffix(, 0)
    }},
    {"maps", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/maps/index.mjs" suffix(, 0)
    }},
    {"microphone", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/microphone/module.contract" suffix(, 0)
    }},
    {"microphone", "android", "AndroidManifest.xml", (const char[]){
#embed "../../../modules/schema/src/local/install/microphone/AndroidManifest.xml" suffix(, 0)
    }},
    {"microphone", "android", "Microphone.kt", (const char[]){
#embed "../../../modules/schema/src/local/install/microphone/Microphone.kt" suffix(, 0)
    }},
    {"microphone", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/microphone/index.mjs" suffix(, 0)
    }},
    {"midi", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/midi/module.contract" suffix(, 0)
    }},
    {"midi", "ios", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/midi/Provider.swift" suffix(, 0)
    }},
    {"midi", "android", "Midi.kt", (const char[]){
#embed "../../../modules/schema/src/local/install/midi/Midi.kt" suffix(, 0)
    }},
    {"midi", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/midi/index.mjs" suffix(, 0)
    }},
    {"reading-text", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/reading-text/module.contract" suffix(, 0)
    }},
    {"reading-text", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/reading-text/index.mjs" suffix(, 0)
    }},
    {"reminders", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/reminders/module.contract" suffix(, 0)
    }},
    {"reminders", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/reminders/Provider.swift" suffix(, 0)
    }},
    {"scanner", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/scanner/module.contract" suffix(, 0)
    }},
    {"scanner", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/scanner/Provider.swift" suffix(, 0)
    }},
    {"speech", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/speech/module.contract" suffix(, 0)
    }},
    {"speech", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/speech/Provider.swift" suffix(, 0)
    }},
    {"speech-synthesis", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/speech-synthesis/module.contract" suffix(, 0)
    }},
    {"speech-synthesis", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/speech-synthesis/Provider.swift" suffix(, 0)
    }},
    {"speech-synthesis", "android", "Speech.kt", (const char[]){
#embed "../../../modules/schema/src/local/install/speech-synthesis/Speech.kt" suffix(, 0)
    }},
    {"speech-synthesis", "android", "AndroidManifest.xml", (const char[]){
#embed "../../../modules/schema/src/local/install/speech-synthesis/AndroidManifest.xml" suffix(, 0)
    }},
    {"speech-synthesis", "web", "index.mjs", (const char[]){
#embed "../../../modules/schema/src/local/install/speech-synthesis/index.mjs" suffix(, 0)
    }},
    {"storage", nullptr, "module.contract", (const char[]){
#embed "../../../modules/schema/src/local/install/storage/module.contract" suffix(, 0)
    }},
    {"storage", "apple", "Provider.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/storage/Provider.swift" suffix(, 0)
    }},
    {"storage", "apple", "Files.swift", (const char[]){
#embed "../../../modules/schema/src/local/install/storage/Files.swift" suffix(, 0)
    }},
    {"storage", "android", "Storage.kt", (const char[]){
#embed "../../../modules/schema/src/local/install/storage/Storage.kt" suffix(, 0)
    }},
};

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool group_identifier(const struct json *doc, struct slice *id) {
    struct json grants = json_member(doc, TEXT("grants"));
    if (grants.kind != JSON_ARRAY)
        return false;
    EACH (grant, grants.array) {
        struct slice root, rest;
        if (grant->kind != JSON_STRING || !slice_strip_prefix(grant->string, TEXT("group:"), &root))
            continue;
        if (id->length || !slice_strip_suffix(root, TEXT("/"), id)
            || !slice_strip_prefix(*id, TEXT("group."), &rest))
            return false;
        struct slice_list parts = slice_split(rest, TEXT("."));
        EACH (part, parts) {
            if (!part->length)
                return false;
            for (uint32_t i = 0; i < part->length; ++i)
                if (!(is_ascii_alphanumeric(part->at[i]) || part->at[i] == '-'))
                    return false;
        }
    }
    return id->length != 0;
}

static bool add_package(struct json *doc, struct slice package, struct slice *error) {
    if (doc->kind != JSON_OBJECT)
        return refuse(error, TEXT("Expected an object in app.json."));
    struct json *packages = json_get(doc, TEXT("packages"));
    if (!packages || packages->kind == JSON_NULL) {
        json_set(doc, TEXT("packages"), JSON_LIST(json_text(package)));
        return true;
    }
    if (packages->kind == JSON_OBJECT) {
        if (json_get(packages, package))
            return refuse(error, format("app.json already declares {}", package));
        json_set(packages, package, json_object());
    } else if (packages->kind == JSON_ARRAY) {
        EACH (id, packages->array)
            if (id->kind == JSON_STRING && slice_equal(id->string, package))
                return refuse(error, format("app.json already declares {}", package));
        PUSH(&packages->array, json_text(package));
    } else {
        return refuse(error, TEXT("app.json packages must be an array or object"));
    }
    return true;
}

enum { DIRECTORY_FLAGS = O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW };

// Keep each created name relative to its open parent. Roll back only the entries we still own.
struct created_entry {
    int parent, fd;
    const char *name;
    bool directory;
};

struct installation {
    struct created_entry *at;
    uint32_t count, room;
};

static bool unchanged(int parent, const char *name, int fd) {
    struct stat current, original;
    return !fstat(fd, &original) && !fstatat(parent, name, &current, AT_SYMLINK_NOFOLLOW)
        && current.st_dev == original.st_dev && current.st_ino == original.st_ino;
}

static void finish(struct installation *installation, bool committed) {
    while (installation->count) {
        struct created_entry entry = *POP(installation);
        if (!committed && unchanged(entry.parent, entry.name, entry.fd))
            unlinkat(entry.parent, entry.name, entry.directory ? AT_REMOVEDIR : 0);
        close(entry.fd);
    }
}

static int create_entry(struct installation *installation, int parent, const char *name, bool directory) {
    int fd;
    if (directory) {
        if (mkdirat(parent, name, 0777))
            return -1;
        fd = openat(parent, name, DIRECTORY_FLAGS);
        if (fd < 0) {
            int reason = errno;
            unlinkat(parent, name, AT_REMOVEDIR);
            errno = reason;
        }
    } else {
        fd = openat(parent, name, O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0666);
    }
    if (fd >= 0)
        PUSH(installation, {parent, fd, name, directory});
    return fd;
}

static int host_folder(struct installation *installation, int module, const char *name) {
    if (!name)
        return module;
    EACH (entry, *installation)
        if (entry->directory && entry->parent == module && !strcmp(entry->name, name))
            return entry->fd;
    return create_entry(installation, module, name, true);
}

static bool write_sources(struct installation *installation, int modules, const char *name, struct slice group,
                          struct slice_list *paths, struct slice *error) {
    int module = create_entry(installation, modules, name, true);
    if (module < 0)
        return refuse(error, format("modules/{}: {}", slice_of(name), file_error_last().text));
    for (size_t i = 0; i < sizeof provider_files / sizeof *provider_files; ++i) {
        const struct provider_file *source = &provider_files[i];
        if (strcmp(source->provider, name))
            continue;
        int parent = host_folder(installation, module, source->folder);
        if (parent < 0)
            return refuse(error, file_error_last().text);
        int fd = create_entry(installation, parent, source->name, false);
        if (fd < 0)
            return refuse(error, file_error_last().text);
        struct slice bytes = slice_of(source->source);
        if (group.length)
            bytes = slice_replace(bytes, TEXT("GROUP_ID"), group);
        struct file_error problem;
        if (!file_write_to(fd, bytes, &problem))
            return refuse(error, problem.text);
        struct slice path = slice_of(source->name);
        if (source->folder)
            path = path_join(slice_of(source->folder), path);
        PUSH(paths, format("modules/{}/{}", slice_of(name), path));
    }
    return true;
}

static bool install_locked(int app, int manifest, const char *name, struct slice package,
                           struct slice_list *paths, struct slice *error) {
    struct stat info;
    if (fstat(manifest, &info) || !S_ISREG(info.st_mode))
        return refuse(error, TEXT("Expected a regular app.json file."));
    while (flock(manifest, LOCK_EX))
        if (errno != EINTR)
            return refuse(error, file_error_last().text);
    // A waiting installer may have acquired the lock on a replaced manifest.
    if (!unchanged(app, "app.json", manifest))
        return refuse(error, TEXT("app.json changed during module creation"));
    struct u8_list original, current;
    struct file_error problem;
    if (!file_read_from(manifest, &original, &problem))
        return refuse(error, problem.text);
    struct json doc;
    struct slice why;
    if (!text_is_utf8(text_of_bytes(original)))
        return refuse(error, TEXT("app.json: invalid unicode code point"));
    if (!json_parse(text_of_bytes(original), &doc, &why))
        return refuse(error, format("app.json: {}", why));
    bool known = false;
    for (size_t i = 0; i < sizeof provider_files / sizeof *provider_files; ++i)
        if (!strcmp(provider_files[i].provider, name))
            known = true;
    if (!known)
        return refuse(error, TEXT("Choose audio, camera, contacts, documents, group-storage, maps, microphone, "
                                  "midi, reading-text, reminders, scanner, speech, speech-synthesis or storage."));
    struct slice group = {};
    if (!strcmp(name, "group-storage") && !group_identifier(&doc, &group))
        return refuse(error, TEXT("Add one App Group root to app.json grants, for example "
                                  "\"group:group.org.example.shared/\"."));
    TRY(add_package(&doc, package, error));
    struct builder next = {};
    json_put_pretty(&next, doc);
    put_byte(&next, '\n');
    if (mkdirat(app, "modules", 0777) && errno != EEXIST)
        return refuse(error, file_error_last().text);
    int modules = openat(app, "modules", DIRECTORY_FLAGS);
    if (modules < 0)
        return refuse(error, TEXT("Expected a modules directory inside the app."));

    struct installation pending = {};
    bool committed = false;
    char temporary[48];
    snprintf(temporary, sizeof temporary, ".exact-module-%016llx", (unsigned long long)random_u64());
    int temp = create_entry(&pending, app, temporary, false);
    if (temp < 0 || fchmod(temp, info.st_mode & 0777)) {
        *error = file_error_last().text;
        goto done;
    }
    if (!file_write_to(temp, built(&next), &problem)) {
        *error = problem.text;
        goto done;
    }
    if (!write_sources(&pending, modules, name, group, paths, error))
        goto done;

    if (lseek(manifest, 0, SEEK_SET) < 0 || !file_read_from(manifest, &current, &problem)
        || !slice_equal(text_of_bytes(original), text_of_bytes(current)) || !unchanged(app, "app.json", manifest)) {
        *error = TEXT("app.json changed during module creation");
        goto done;
    }
    if (!unchanged(app, "modules", modules)) {
        *error = TEXT("The modules directory changed during module creation");
        goto done;
    }
    EACH (entry, pending) {
        if (!unchanged(entry->parent, entry->name, entry->fd)) {
            *error = TEXT("An output changed during module creation");
            goto done;
        }
    }
    if (renameat(app, temporary, app, "app.json"))
        *error = file_error_last().text;
    else
        committed = true;
done:
    finish(&pending, committed);
    close(modules);
    return committed;
}

static bool install(const char *directory, const char *name, struct slice package,
                    struct slice_list *paths, struct slice *error) {
    struct slice slug;
    TRY(local_slug(package, &slug, error));
    int app = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (app < 0)
        return refuse(error, format("app.json: {}", file_error_last().text));
    struct stat status;
    bool ok = false;
    if (fstatat(app, "app.json", &status, AT_SYMLINK_NOFOLLOW)) {
        *error = format("app.json: {}", file_error_last().text);
    } else if (!S_ISREG(status.st_mode)) {
        *error = TEXT("Expected a regular app.json file.");
    } else {
        int fd = openat(app, "app.json", O_RDWR | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
        if (fd >= 0) {
            ok = install_locked(app, fd, name, package, paths, error);
            close(fd);
        } else {
            *error = file_error_last().text;
        }
    }
    close(app);
    return ok;
}

struct request {
    const char *name, *app;
    bool json, strict;
};

static struct json report(const struct request *request, int argc, char **argv, struct json result,
                          struct slice error, int64_t started) {
    bool ok = !error.length;
    struct json none = json_array((struct json_list){});
    struct json findings = none, next = none;
    if (!ok) {
        struct json command = json_texts(TEXTS(TEXT("exact"), TEXT("help"), TEXT("module")));
        struct json title = json_text(TEXT("Check module creation arguments"));
        struct json applicability = json_text(TEXT("none"));
        struct json action = OBJECT({TEXT("kind"), json_text(TEXT("command"))}, {TEXT("argv"), command});
        struct json fix = OBJECT({TEXT("title"), title}, {TEXT("applicability"), applicability}, {TEXT("action"), action});
        struct json issue = OBJECT(
            {TEXT("id"), json_text(TEXT("cli.argument-malformed"))}, {TEXT("class"), json_text(TEXT("usage"))},
            {TEXT("severity"), json_text(TEXT("error"))}, {TEXT("message"), json_text(error)},
            {TEXT("range"), json_null()}, {TEXT("lost"), json_text(TEXT("No package was added to app.json."))},
            {TEXT("expected"), json_text(TEXT("an unused lowercase slug in an app directory"))},
            {TEXT("actual"), json_null()}, {TEXT("related"), none}, {TEXT("host_fact"), json_null()},
            {TEXT("fixes"), JSON_LIST(fix)}, {TEXT("doc"), json_text(TEXT("diag/REFERENCE.md#cli.argument-malformed"))},
            {TEXT("consequences"), none});
        findings = JSON_LIST(issue);
        next = JSON_LIST(OBJECT({TEXT("argv"), command}, {TEXT("why"), title}, {TEXT("applicability"), applicability}));
    }
    struct json args = OBJECT(
        {TEXT("app"), request->app ? json_text(slice_of(request->app)) : json_null()},
        {TEXT("name"), json_text(slice_of(request->name))}, {TEXT("receipt"), json_null()});
    struct json flags = OBJECT({TEXT("help"), json_bool(false)}, {TEXT("json"), json_bool(true)},
                               {TEXT("strict"), json_bool(request->strict)});
    struct json input = OBJECT({TEXT("args"), args}, {TEXT("flags"), flags}, {TEXT("host"), json_null()},
                               {TEXT("target"), json_text(TEXT("install"))});
    struct slice_list words = {};
    PUSH(&words, TEXT("exact"));
    PUSH(&words, TEXT("module"));
    PUSH(&words, TEXT("install"));
    for (int i = 0; i < argc; i++)
        PUSH(&words, slice_of(argv[i]));
    struct json receipt = OBJECT(
        {TEXT("tool"), json_text(TEXT("exact"))}, {TEXT("version"), json_text(TEXT("0.1.0"))},
        {TEXT("argv"), json_texts(words)}, {TEXT("input"), input},
        {TEXT("elapsed_ms"), json_u64((clock_monotonic() - started) / 1000000)});
    return OBJECT({TEXT("envelope"), json_u64(1)}, {TEXT("verb"), json_text(TEXT("module"))},
                  {TEXT("verdict"), json_text(ok ? TEXT("pass") : TEXT("usage"))},
                  {TEXT("exit_code"), json_u64(ok ? 0 : 2)}, {TEXT("result"), result},
                  {TEXT("findings"), findings}, {TEXT("next"), next}, {TEXT("artifacts"), none},
                  {TEXT("receipt"), receipt});
}

int module_install(int argc, char **argv) {
    int64_t started = clock_monotonic();
    struct request request = {};
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "--json") && !request.json)
            request.json = true;
        else if (!strcmp(argv[i], "--strict") && !request.strict)
            request.strict = true;
        else if (!strcmp(argv[i], "--app") && i + 1 < argc && !request.app)
            request.app = argv[++i];
        else if (argv[i][0] != '-' && !request.name)
            request.name = argv[i];
        else
            goto usage;
    }
    if (!request.name)
        goto usage;
    struct slice name = slice_of(request.name);
    struct slice package = format("local/{}", name);
    struct slice_list paths = {};
    struct slice error = {};
    bool ok = install(request.app ? request.app : ".", request.name, package, &paths, &error);
    if (request.json) {
        struct json result = ok ? OBJECT({TEXT("package"), json_text(package)}, {TEXT("files"), json_texts(paths)})
                                : json_null();
        print(format("{}\n", json_print_pretty(report(&request, argc, argv, result, error, started))));
    } else if (ok) {
        print(format("Created {} in modules/{}/.\n", package, name));
        struct slice_option root = environment(TEXT("EXACT_TOOLCHAIN_ROOT"));
        if (root.some) {
            struct slice guide = path_join(root.value, TEXT("examples/modules/AUTHORING.md"));
            if (path_is_file(guide))
                print(format("Guide and examples: {}\n", guide));
        }
    } else {
        print_error(format("[cli.argument-malformed] {}\nNo package was added to app.json.\n", error));
    }
    return ok ? 0 : 2;
usage:
    print_error(TEXT("usage: exact-c module install <provider> [--app <directory>] [--json]\n"));
    return 2;
}
#endif
