// host/macos/src/resources.rs. The unsigned stage accepts ordinary resources only.
#include "macos.h"
#include "../base/file.h"
#include "../base/outside.h"
#if defined(__unix__) || defined(__APPLE__)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool io_error(struct slice *error, struct slice name) {
    struct file_error e = file_error_last();
    return refuse(error, format("stage {}: {}", name, e.text));
}

static bool component(struct slice name, bool source, struct slice *error) {
    bool valid = name.length && !slice_ends(name, TEXT(".")) && !slice_starts(name, TEXT("~"))
                 && slice_equal(name, slice_trim(name)) && !slice_contains(name, TEXT("\\"))
                 && !slice_contains(name, TEXT(":"));
    for (uint32_t i = 0; valid && i < name.length;)
        valid = !is_control(next_code_point(name, &i));
    if (!valid)
        return refuse(error, format("host.macos.resources: use a relative path of unambiguous names "
                                    "separated by / instead of {:?}",
                                    name));
    if (!source)
        return true;
    struct slice key = text_caseless(name), extension;
    if (slice_in(key, ".exact", ".git", ".git-credentials", ".ssh", ".aws", ".netrc", ".npmrc", ".env",
                 ".secrets", "secrets", "secrets.json", "secrets.slot0.json", "secrets.slot1.json",
                 "credentials.json", "app.json")
        || slice_starts(key, TEXT(".env.")) || slice_starts(key, TEXT(".secrets."))
        || (slice_rsplit_once(key, TEXT("."), nullptr, &extension)
            && slice_in(extension, "key", "pem", "p8", "p12", "pfx")))
        return refuse(error, format("host.macos.resources: keep build state, private configuration and "
                                    "signing keys outside resource trees ({:?})",
                                    name));
    return true;
}

struct macos_destination {
    struct slice spelling;
    bool leaf;
};
MAP(macos_destinations, struct slice, struct macos_destination, slice_order);

static bool reserve(struct slice to, struct macos_destinations *reserved, struct slice_list *parts,
                    struct slice *error) {
    struct slice rest;
    if (slice_starts(to, TEXT("Helpers/")))
        return refuse(error, TEXT("host.macos.resources with a helper requires exact build macos --release "
                                  "--profile direct without --unsigned"));
    if (!slice_strip_prefix(to, TEXT("Resources/"), &rest))
        return refuse(error, TEXT("host.macos.resources: choose a path under Resources/"));
    *parts = slice_split(rest, TEXT("/"));
    struct slice root = text_caseless(parts->at[0]);
    if (slice_ends(root, TEXT(".lproj"))
        || slice_in(root, "plan.bin", "origin.plan", "app.ibc", "exactappicon.icns", "vectors.bin",
                    "font-stacks.json", "assets", "exactimages", "webviews", "delivery.json",
                    "delivery-assets.json", "info.plist", "infoplist.strings", "coderesources",
                    "_codesignature"))
        return refuse(
            error,
            format("host.macos.resources: choose a name outside the host's reserved bundle resources ({:?})",
                   to));
    uint32_t end = 0;
    EACH (name, *parts) {
        TRY(component(*name, false, error));
        end += name->length;
        struct slice prefix = slice_to(rest, end);
        bool leaf = end == rest.length;
        struct slice folded = text_caseless(prefix);
        struct macos_destination *other = macos_destinations_get(*reserved, folded);
        if (other) {
            if (leaf || other->leaf || !slice_equal(other->spelling, prefix))
                return refuse(error, format("host.macos.resources: choose distinct, non-overlapping "
                                            "destinations with consistent spelling ({:?})",
                                            to));
        } else
            macos_destinations_put(reserved, folded, (struct macos_destination){prefix, leaf});
        ++end;
    }
    return true;
}

static void release_descriptor(int *fd) {
    if (*fd >= 0)
        close(*fd);
}
#define DESCRIPTOR [[gnu::cleanup(release_descriptor)]] int
enum { directory_flags = O_CLOEXEC | O_NOFOLLOW | O_RDONLY | O_DIRECTORY };

static bool names(int dir, struct slice_slice_map *out, struct slice *error) {
    int copy = openat(dir, ".", directory_flags);
    if (copy < 0)
        return io_error(error, TEXT("resource directory"));
    DIR *stream = fdopendir(copy);
    if (!stream) {
        bool result = io_error(error, TEXT("resource directory"));
        close(copy);
        return result;
    }
    bool ok = true;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(stream);
        if (!entry) {
            if (errno)
                ok = io_error(error, TEXT("resource directory"));
            break;
        }
        struct slice name = slice_of(entry->d_name);
        if (slice_in(name, ".", ".."))
            continue;
        if (!text_is_utf8(name)) {
            ok = refuse(error, TEXT("Use UTF-8 names for bundle resources."));
            break;
        }
        name = slice_copy(name);
        struct slice folded = text_caseless(name);
        if (slice_slice_map_has(*out, folded)) {
            ok = refuse(error, format("rename colliding resource {:?}", name));
            break;
        }
        slice_slice_map_put(out, folded, name);
    }
    closedir(stream);
    return ok;
}

static bool source(int parent, struct slice name, int *out, struct slice *error) {
    const char *path = slice_c(name);
    struct stat st;
    if (fstatat(parent, path, &st, AT_SYMLINK_NOFOLLOW) != 0)
        return io_error(error, name);
    int flags;
    if (S_ISDIR(st.st_mode))
        flags = directory_flags;
    else if (S_ISREG(st.st_mode) && st.st_nlink == 1)
        flags = O_NOFOLLOW | O_CLOEXEC | O_RDONLY | O_NONBLOCK;
    else
        return refuse(
            error, format("use a regular file or directory instead of a link or special file at {:?}", name));
    *out = openat(parent, path, flags);
    if (*out < 0)
        return io_error(error, name);
    struct stat opened;
    if (fstat(*out, &opened) != 0)
        return io_error(error, name);
    if (opened.st_ino != st.st_ino || opened.st_dev != st.st_dev
        || (S_ISREG(opened.st_mode) && opened.st_nlink != 1))
        return refuse(error, format("source changed for {:?}, rebuild with stable inputs", name));
    return true;
}

static bool resolve(int app, struct slice_list path, int *out, struct slice *error) {
    int dir = app;
    EACH (part, path) {
        DESCRIPTOR next = -1;
        TRY(source(dir, *part, &next, error));
        release_descriptor(out);
        *out = dir = next;
        next = -1;
    }
    return true;
}

LIST(macos_resource_list, struct macos_resource);
struct macos_resource {
    struct slice name;
    struct file_information id;
    struct macos_resource_list children;
};

static bool identity(int fd, struct file_information *id, struct slice *error) {
    struct file_error e;
    if (!file_status_of(fd, id, &e))
        return refuse(error, e.text);
    if (id->kind != FILE_DIRECTORY && (id->kind != FILE_REGULAR || id->links != 1))
        return refuse(error, TEXT("Use ordinary files without hard links."));
    return true;
}

static bool unchanged(int input, const struct macos_resource *tree, struct slice *error) {
    struct file_information current;
    TRY(identity(input, &current, error));
    const struct file_information *id = &tree->id;
    if (current.device != id->device || current.node != id->node || current.changed != id->changed
        || current.size != id->size || current.kind != id->kind)
        return refuse(error, format("source changed for {:?}, rebuild with stable inputs", tree->name));
    return true;
}

static bool inspect(int fd, struct macos_resource *tree, const struct file_information *output,
                    struct slice *error) {
    TRY(identity(fd, &tree->id, error));
    if (tree->id.kind != FILE_DIRECTORY)
        return true;
    if (tree->id.device == output->device && tree->id.node == output->node)
        return refuse(error, TEXT("choose a build output outside host.macos.resources sources"));
    struct slice_slice_map entries = {};
    TRY(names(fd, &entries, error));
    EACH (entry, entries) {
        struct macos_resource child = {.name = entry->value};
        TRY(component(child.name, true, error));
        DESCRIPTOR file = -1;
        TRY(source(fd, child.name, &file, error));
        TRY(inspect(file, &child, output, error));
        PUSH(&tree->children, child);
    }
    return unchanged(fd, tree, error);
}

static bool copy_bytes(int input, int out, const struct macos_resource *tree, struct slice *error) {
    char buffer[65536];
    uint64_t left = tree->id.size;
    while (left) {
        ssize_t n = read(input, buffer, left < sizeof buffer ? (size_t)left : sizeof buffer);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0)
            return io_error(error, tree->name);
        if (!n)
            return refuse(error, format("source changed for {:?}, rebuild with stable inputs", tree->name));
        struct file_error e;
        if (!file_write_to(out, (struct slice){buffer, (uint32_t)n}, &e))
            return refuse(error, format("write {}: {}", tree->name, e.text));
        left -= (uint64_t)n;
    }
    if (fchmod(out, tree->id.mode & 0777) != 0)
        return io_error(error, tree->name);
    return true;
}

static bool copy_tree(int input, int parent, const struct macos_resource *tree, struct slice name,
                      struct slice *error) {
    TRY(unchanged(input, tree, error));
    const char *path = slice_c(name);
    if (tree->id.kind == FILE_DIRECTORY) {
        if (mkdirat(parent, path, 0755) != 0)
            return io_error(error, name);
        DESCRIPTOR dir = openat(parent, path, directory_flags);
        if (dir < 0)
            return io_error(error, name);
        EACH (child, tree->children) {
            DESCRIPTOR file = -1;
            TRY(source(input, child->name, &file, error));
            TRY(copy_tree(file, dir, child, child->name, error));
        }
    } else {
        DESCRIPTOR out = openat(parent, path, O_CLOEXEC | O_NOFOLLOW | O_CREAT | O_WRONLY | O_EXCL, 0600);
        if (out < 0)
            return io_error(error, name);
        TRY(copy_bytes(input, out, tree, error));
    }
    return unchanged(input, tree, error);
}

struct mapping {
    struct slice_list from, to;
    struct macos_resource tree;
};
LIST(mapping_list, struct mapping);

static bool mappings(const struct json *manifest, struct mapping_list *rows, struct slice *error) {
    struct json host = json_member(manifest, TEXT("host"));
    struct json mac = json_member(&host, TEXT("macos"));
    const struct json *resources = json_get(&mac, TEXT("resources"));
    if (!resources)
        return true;
    if (resources->kind != JSON_ARRAY)
        return refuse(error, TEXT("host.macos.resources must be an array of from/to objects"));
    struct macos_destinations reserved = {};
    EACH (item, resources->array) {
        struct json from = json_member(item, TEXT("from")), to = json_member(item, TEXT("to"));
        if (item->kind != JSON_OBJECT || item->object.count != 2 || from.kind != JSON_STRING
            || to.kind != JSON_STRING)
            return refuse(error, format("host.macos.resources[{}] must be an object with from and to paths",
                                        rows->count));
        struct mapping row = {.from = slice_split(from.string, TEXT("/")), .tree.name = from.string};
        EACH (part, row.from)
            TRY(component(*part, true, error));
        TRY(reserve(to.string, &reserved, &row.to, error));
        PUSH(rows, row);
    }
    return true;
}

bool macos_stage_resources(struct slice app_dir, struct slice contents, const struct json *manifest,
                           struct slice *error) {
    struct mapping_list rows = {};
    TRY(mappings(manifest, &rows, error));
    struct slice app;
    struct file_error e;
    if (!path_canonical(app_dir, &app, &e))
        return refuse(error, format("resolve {}: {}", app_dir, e.text));
    DESCRIPTOR root = open(slice_c(app), directory_flags);
    if (root < 0)
        return io_error(error, app_dir);
    struct stat assets;
    if (!fstatat(root, "assets", &assets, AT_SYMLINK_NOFOLLOW)) {
        if (S_ISLNK(assets.st_mode))
            return refuse(error, TEXT("Use an assets directory inside the app instead of a link."));
        if (S_ISDIR(assets.st_mode)) {
            struct slice_list path = TEXTS(TEXT("assets"));
            PUSH(&rows, (struct mapping){.from = path, .to = path, .tree.name = TEXT("assets")});
        }
    } else if (errno != ENOENT)
        return io_error(error, TEXT("assets"));
    if (!rows.count)
        return true;
    DESCRIPTOR stage = open(slice_c(contents), directory_flags);
    if (stage < 0)
        return io_error(error, contents);
    DESCRIPTOR resources = openat(stage, "Resources", directory_flags);
    if (resources < 0)
        return io_error(error, TEXT("Resources"));
    struct file_information output;
    TRY(identity(stage, &output, error));
    struct slice_slice_map existing = {};
    TRY(names(resources, &existing, error));
    EACH (row, rows) {
        struct slice first = row->to.at[0];
        if (slice_slice_map_has(existing, text_caseless(first)))
            return refuse(error, format("choose a new destination, Resources/{} already exists", first));
        DESCRIPTOR input = -1;
        TRY(resolve(root, row->from, &input, error));
        TRY(inspect(input, &row->tree, &output, error));
    }
    struct slice_set created = {};
    EACH (row, rows) {
        DESCRIPTOR parent = openat(resources, ".", directory_flags);
        if (parent < 0)
            return io_error(error, TEXT("Resources"));
        struct slice path = {};
        for (uint32_t i = 0; i + 1 < row->to.count; ++i) {
            struct slice part = row->to.at[i];
            path = path_join(path, part);
            const char *name = slice_c(part);
            if (slice_set_add(&created, path) && mkdirat(parent, name, 0755))
                return io_error(error, path);
            int next = openat(parent, name, directory_flags);
            if (next < 0)
                return io_error(error, path);
            close(parent);
            parent = next;
        }
        DESCRIPTOR input = -1;
        TRY(resolve(root, row->from, &input, error));
        TRY(copy_tree(input, parent, &row->tree, *LAST(row->to), error));
    }
    return true;
}
#else
bool macos_stage_resources(struct slice app_dir, struct slice, const struct json *manifest,
                           struct slice *error) {
    struct json host = json_member(manifest, TEXT("host"));
    struct json mac = json_member(&host, TEXT("macos"));
    const struct json *resources = json_get(&mac, TEXT("resources"));
    if (path_is_directory(path_join(app_dir, TEXT("assets")))
        || (resources && (resources->kind != JSON_ARRAY || resources->array.count))) {
        *error = TEXT("check bundle resources on a Unix host");
        return false;
    }
    return true;
}
#endif
