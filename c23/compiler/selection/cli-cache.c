// cli/src/ops/cache.rs and js/native-cache/src/lib.rs (LLP 1172.008.002)
#include "cli-cache.h"
#include "../base/file.h"
#include "../base/outside.h"
#include <time.h>

struct native_cache {
    struct slice root;
    uint64_t budget;
};

struct cache_file {
    int64_t modified;
    struct slice path;
    uint64_t size;
};
LIST(cache_file_list, struct cache_file);

static bool absolute_env(struct slice name, struct slice *out) {
    struct slice_option value = environment(name);
    if (!value.some
        || (!slice_starts(value.value, TEXT("/")) && !slice_contains(value.value, TEXT(":\\"))))
        return false;
    *out = value.value;
    return true;
}

static struct slice_option cache_local(struct native_cache *out) {
    struct slice base = {};
    if (!absolute_env(TEXT("EXACT_NATIVE_CACHE"), &base)) {
        if (!absolute_env(TEXT("XDG_CACHE_HOME"), &base)
            && !absolute_env(TEXT("LOCALAPPDATA"), &base)) {
            struct slice home = {};
            if (!absolute_env(TEXT("HOME"), &home))
                return (struct slice_option){};
            base = path_join(home, TEXT(".cache"));
        }
        base = path_join(base, TEXT("exact/native"));
    }
    uint64_t budget = 512ull * 1024 * 1024;
    struct slice_option given = environment(TEXT("EXACT_NATIVE_CACHE_BYTES"));
    if (given.some) {
        uint64_t parsed = 0;
        if (slice_u64(given.value, &parsed))
            budget = parsed;
    }
    *out = (struct native_cache){.root = path_join(base, TEXT("v1")), .budget = budget};
    return (struct slice_option){true, out->root};
}

static bool cache_lock(const struct native_cache *cache, struct slice name, int32_t *out,
                       struct file_error *error) {
    if (!directory_make_all(cache->root, error))
        return false;
    if (!file_open(path_join(cache->root, name),
                   (struct file_options){.read = true, .create = true, .append = true}, out, error))
        return false;
    for (;;) {
        struct file_error refused = {};
        if (file_try_lock(*out, &refused))
            return true;
        if (refused.kind != FILE_WOULD_BLOCK) {
            *error = refused;
            return false;
        }
        struct timespec delay = {.tv_nsec = 1000000};
        nanosleep(&delay, nullptr);
    }
}

static bool hex64(struct slice name) {
    if (name.length != 64)
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        unsigned char c = (unsigned char)name.at[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

static struct u8_x32 name_digest(struct slice name, struct slice data) {
    struct sha256 hash = sha256_start();
    sha256_add(&hash, name);
    sha256_add(&hash, data);
    return sha256_finish(&hash);
}

static bool read_product(struct slice path, struct slice name, uint64_t limit, struct file_error *error) {
    struct file_information info = {};
    if (!file_link_status(path, &info, error))
        return false;
    if (info.kind != FILE_REGULAR || info.size > limit || info.size < 32) {
        error->kind = FILE_INVALID_DATA;
        error->text = TEXT("invalid data");
        return false;
    }
    struct u8_list bytes = {};
    if (!file_read(path, &bytes, error))
        return false;
    struct slice data = text_of_bytes(bytes);
    if (data.length < 32)
        return false;
    struct u8_x32 digest = name_digest(name, (struct slice){data.at + 32, data.length - 32});
    if (memcmp(digest.at, data.at, 32) != 0) {
        error->kind = FILE_INVALID_DATA;
        error->text = TEXT("invalid data");
        return false;
    }
    return true;
}

static bool cache_scan(const struct native_cache *cache, struct slice mode, uint64_t *count_out,
                       uint64_t *bytes_out, uint64_t *invalid_out, struct file_error *error) {
    struct directory_entry_list entries = {};
    if (!directory_entries(cache->root, &entries, error))
        return false;
    struct cache_file_list files = {};
    uint64_t bytes = 0, invalid = 0;
    EACH (entry, entries) {
        if (!hex64(entry->name) || entry->kind != FILE_REGULAR)
            continue;
        struct file_information info = {};
        if (!file_status(entry->path, &info, error))
            return false;
        if (slice_is(mode, "verify") && !read_product(entry->path, entry->name, UINT64_MAX, &((struct file_error){}))) {
            struct file_error ignored = {};
            (void)ignored;
            invalid++;
        }
        bytes += info.size;
        PUSH(&files, ((struct cache_file){info.modified, entry->path, info.size}));
    }
    uint64_t count = files.count;
    if (slice_is(mode, "trim") || slice_is(mode, "prune")) {
        // Oldest first; the path breaks a tie, as the tuple sort in Rust.
        for (uint32_t i = 1; i < files.count; i++) {
            struct cache_file key = files.at[i];
            uint32_t j = i;
            while (j > 0) {
                struct cache_file prev = files.at[j - 1];
                bool after = prev.modified < key.modified
                             || (prev.modified == key.modified && slice_compare(prev.path, key.path) < 0);
                if (after)
                    break;
                files.at[j] = prev;
                j--;
            }
            files.at[j] = key;
        }
        EACH (file, files) {
            if (slice_is(mode, "trim") && bytes <= cache->budget)
                break;
            if (!file_remove(file->path, error))
                return false;
            bytes -= file->size;
            count--;
        }
    }
    *count_out = count;
    *bytes_out = bytes;
    *invalid_out = invalid;
    return true;
}

static struct slice_option last_trace(const struct native_cache *cache) {
    struct slice text = {};
    struct file_error error = {};
    if (!file_read_text(path_join(cache->root, TEXT("last")), &text, &error))
        return (struct slice_option){};
    if (!slice_starts(text, TEXT("hit ")) && !slice_starts(text, TEXT("miss "))
        && !slice_starts(text, TEXT("invalid ")) && !slice_starts(text, TEXT("write failed ")))
        return (struct slice_option){};
    uint32_t at = 0;
    struct slice last = {};
    while (slice_find(text, TEXT(" "), at) != NONE) {
        uint32_t found = slice_find(text, TEXT(" "), at);
        last = (struct slice){text.at + at, found - at};
        at = found + 1;
    }
    if (!hex64((struct slice){text.at + at, text.length - at}))
        return (struct slice_option){};
    (void)last;
    return (struct slice_option){true, text};
}

static struct cli_outcome refused_with(const struct id *id, struct slice message) {
    struct json_list findings = {};
    PUSH(&findings, cli_diagnostic_new(id, message));
    return cli_outcome_refused(findings);
}

struct cli_outcome cli_cache_run(struct slice_option target) {
    struct slice mode = target.some ? target.value : TEXT("stats");
    if (!slice_in(mode, "stats", "verify", "prune", "why"))
        return refused_with(&CLI_UNEXPECTED_ARGUMENT, TEXT("choose stats, why, verify or prune"));
    struct native_cache cache = {};
    bool present = cache_local(&cache).some;
    struct slice_option trace = present ? last_trace(&cache) : (struct slice_option){};
    uint64_t products = 0, bytes = 0, invalid = 0;
    if (present) {
        int32_t lock_file = -1;
        struct file_error error = {};
        if (!cache_lock(&cache, TEXT("index"), &lock_file, &error)
            || !cache_scan(&cache, mode, &products, &bytes, &invalid, &error)) {
            if (lock_file >= 0)
                file_unlock(lock_file);
            return refused_with(&CLI_INTERNAL, format("Cache {} failed. {}", mode, error.text));
        }
        file_unlock(lock_file);
    }
    struct builder detail = {};
    if (slice_is(mode, "verify"))
        put_format(&detail, ", {} invalid", invalid);
    else if (slice_is(mode, "why"))
        put_format(&detail, "\n{}", trace.some ? trace.value
                                               : TEXT("No recorded lookup. Set EXACT_CACHE_TRACE=1 when building."));
    struct slice text = format("{} native build products, {} bytes{}", products, bytes, built(&detail));
    struct json result = json_object();
    json_set(&result, TEXT("last_trace"), trace.some ? json_text(trace.value) : json_null());
    json_set(&result, TEXT("products"), json_u64(products));
    json_set(&result, TEXT("bytes"), json_u64(bytes));
    json_set(&result, TEXT("invalid"),
             slice_is(mode, "verify") ? json_u64(invalid) : json_null());
    return cli_outcome_new(result, text);
}
