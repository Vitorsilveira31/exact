// cli/governs/src/tree.rs
#include "cli-governs-internal.h"

struct slice_option governs_find_root(struct slice cwd) {
    struct slice_option result = {};
    struct slice_list ancestors = path_ancestors(cwd);
    EACH (dir, ancestors)
        if (path_exists(path_join(*dir, TEXT("llp")))) {
            result.some = true;
            result.value = *dir;
            return result;
        }
    return result;
}

static struct slice_list normal_parts(struct slice path) {
    struct slice_list parts = {};
    struct path_component_list components = path_components(path);
    EACH (component, components) {
        switch (component->kind) {
        case PATH_PREFIX:
            parts.count = 0;
            PUSH(&parts, component->text);
            break;
        case PATH_ROOT:
            PUSH(&parts, (struct slice){"", 0});
            break;
        case PATH_CURRENT:
            break;
        case PATH_PARENT:
            if (parts.count > 1)
                parts.count--;
            break;
        case PATH_NORMAL:
            PUSH(&parts, component->text);
            break;
        }
    }
    return parts;
}

struct slice_option governs_relative(struct slice root, struct slice cwd, struct slice arg) {
    struct slice_option result = {};
    struct slice_list parts = normal_parts(path_join(cwd, arg));
    struct slice_list base = normal_parts(root);
    if (parts.count < base.count)
        return result;
    for (uint32_t i = 0; i < base.count; i++)
        if (!slice_equal(parts.at[i], base.at[i]))
            return result;
    struct slice_list rest = SUBLIST(parts, base.count, parts.count);
    result.some = true;
    result.value = slice_join(rest, TEXT("/"));
    return result;
}

struct governs_ignore governs_ignore_read(struct slice root) {
    struct governs_ignore ignore = {};
    struct slice text = {};
    struct file_error error = {};
    if (!file_read_text(path_join(root, TEXT(".gitignore")), &text, &error))
        text = (struct slice){};
    struct slice_list lines = slice_lines(text);
    EACH (line, lines) {
        struct slice trimmed = slice_trim(*line);
        struct slice name = trimmed;
        if (name.length && name.at[name.length - 1] == '/')
            name.length--;
        bool starts_suffix = name.length && name.at[0] == '*';
        if (starts_suffix) {
            struct slice suffix = slice_from(name, 1);
            bool good = true;
            for (uint32_t i = 0; i < suffix.length && good; i++) {
                char c = suffix.at[i];
                if (c == '*' || c == '/' || c == '?' || c == '[')
                    good = false;
            }
            if (good)
                PUSH(&ignore.suffixes, suffix);
        } else if (name.length) {
            bool good = true;
            for (uint32_t i = 0; i < name.length && good; i++) {
                char c = name.at[i];
                if (c == '*' || c == '/' || c == '?' || c == '[' || c == '!' || c == '#')
                    good = false;
            }
            if (good)
                PUSH(&ignore.names, name);
        }
    }
    return ignore;
}

bool governs_ignore_skips(const struct governs_ignore *ignore, struct slice name) {
    if (name.length && name.at[0] == '.')
        return true;
    if (slice_list_has(ignore->names, name))
        return true;
    EACH (suffix, ignore->suffixes)
        if (slice_ends(name, *suffix))
            return true;
    return false;
}

enum governs_kind governs_kind_of(struct slice root, struct slice rel) {
    struct slice path = path_join(root, rel);
    if (path_is_directory(path))
        return GOVERNS_KIND_DIRECTORY;
    if (path_exists(path))
        return GOVERNS_KIND_FILE;
    return GOVERNS_KIND_ABSENT;
}

const char *governs_kind_word(enum governs_kind kind) {
    switch (kind) {
    case GOVERNS_KIND_FILE: return "file";
    case GOVERNS_KIND_DIRECTORY: return "directory";
    case GOVERNS_KIND_ABSENT: return "absent";
    }
    UNREACHABLE("kind");
}

const char *governs_source_word(enum governs_source source) {
    switch (source) {
    case GOVERNS_SOURCE_GIT: return "git";
    case GOVERNS_SOURCE_WALK: return "walk";
    }
    UNREACHABLE("source");
}

static bool run_git(struct slice root, struct slice_list args, struct process_result *out) {
    struct slice_list words = {};
    PUSH(&words, TEXT("git"));
    PUSH(&words, TEXT("-C"));
    PUSH(&words, root);
    EACH (arg, args)
        PUSH(&words, *arg);
    struct process process = {
        .words = words,
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct file_error error = {};
    return process_run(&process, out, &error);
}

static bool in_git(struct slice root) {
    if (path_exists(path_join(root, TEXT(".git"))))
        return true;
    struct process_result result = {};
    struct slice_list args = {};
    PUSH(&args, TEXT("rev-parse"));
    PUSH(&args, TEXT("--show-prefix"));
    if (!run_git(root, args, &result) || result.code != 0)
        return false;
    if (!governs_trim_ascii(result.output).length)
        return true;
    args = (struct slice_list){};
    PUSH(&args, TEXT("check-ignore"));
    PUSH(&args, TEXT("-q"));
    PUSH(&args, TEXT("."));
    return run_git(root, args, &result) && result.code == 1;
}

static bool git_files(struct slice root, struct slice rel, struct slice_list *out) {
    struct slice spec = rel.length ? rel : TEXT(".");
    struct slice_list args = {};
    PUSH(&args, TEXT("--literal-pathspecs"));
    PUSH(&args, TEXT("ls-files"));
    PUSH(&args, TEXT("-z"));
    PUSH(&args, TEXT("--cached"));
    PUSH(&args, TEXT("--others"));
    PUSH(&args, TEXT("--exclude-standard"));
    PUSH(&args, TEXT("--"));
    PUSH(&args, spec);
    struct process_result result = {};
    if (!run_git(root, args, &result) || result.code != 0)
        return false;
    struct slice text = lossy_utf8((const char *)result.output.at, result.output.length);
    static const char NUL = 0;
    struct slice_list pieces = slice_split(text, (struct slice){&NUL, 1});
    EACH (piece, pieces) {
        if (!piece->length)
            continue;
        if (path_is_file(path_join(root, *piece)))
            PUSH(out, *piece);
    }
    return true;
}

static struct slice_list walk_files(struct slice root, struct slice rel, const struct governs_ignore *ignore) {
    struct slice_list out = {};
    struct slice_list stack = {};
    PUSH(&stack, rel);
    while (stack.count) {
        struct slice *popped = POP(&stack);
        if (!popped)
            break;
        struct slice dir = *popped;
        struct directory_entry_list entries = {};
        struct file_error error = {};
        if (!directory_entries(path_join(root, dir), &entries, &error))
            continue;
        EACH (entry, entries) {
            if (governs_ignore_skips(ignore, entry->name))
                continue;
            struct slice path = dir.length ? format("{}/{}", dir, entry->name) : entry->name;
            if (entry->kind == FILE_DIRECTORY)
                PUSH(&stack, path);
            else if (entry->kind == FILE_REGULAR)
                PUSH(&out, path);
        }
    }
    return out;
}

struct governs_listing governs_tree_files(struct slice root, struct slice rel) {
    enum governs_source source = in_git(root) ? GOVERNS_SOURCE_GIT : GOVERNS_SOURCE_WALK;
    struct governs_listing listing = {.source = source};
    switch (governs_kind_of(root, rel)) {
    case GOVERNS_KIND_ABSENT:
        break;
    case GOVERNS_KIND_FILE:
        PUSH(&listing.files, rel);
        break;
    case GOVERNS_KIND_DIRECTORY: {
        bool git_listed = false;
        if (source == GOVERNS_SOURCE_GIT && git_files(root, rel, &listing.files)) {
            git_listed = true;
        }
        if (!git_listed) {
            listing.source = GOVERNS_SOURCE_WALK;
            struct governs_ignore ignore = governs_ignore_read(root);
            listing.files = walk_files(root, rel, &ignore);
        }
        break;
    }
    }
    SORT(&listing.files, slice_order);
    return listing;
}
