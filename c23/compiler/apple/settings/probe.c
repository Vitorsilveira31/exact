// apple/src/settings/probe.rs
#include "../apple.h"
#include "../../base/host.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

#define FLAG TEXT("--exact-settings-dir")

#if EXACT_APPLE && EXACT_HOST_APPKIT && EXACT_ROOT_SETTINGS
int *_NSGetArgc(void);
char ***_NSGetArgv(void);

// Reads up to `limit` bytes, as `Read::take(limit).read_to_end` does. A read that a signal interrupts is retried.
static bool probe_read_limited(int fd, size_t limit, struct u8_list *out, struct file_error *error) {
    uint8_t *bytes = allocate(limit);
    size_t count = 0;
    while (count < limit) {
        ssize_t n = read(fd, bytes + count, limit - count);
        if (n == 0)
            break;
        if (n < 0 && errno != EINTR) {
            *error = file_error_last();
            return false;
        }
        if (n > 0)
            count += (size_t)n;
    }
    *out = (struct u8_list){bytes, (uint32_t)count, (uint32_t)limit};
    return true;
}

// The bytes of a regular file that does not follow a link or wait on a FIFO, up to `PERSIST_LIMIT + 1`.
static bool probe_read_file(struct slice path, struct u8_list *out, struct file_error *error) {
    int fd = open(slice_c(path), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        *error = file_error_last();
        return false;
    }
    struct file_information info = {};
    bool ok = file_status_of(fd, &info, error);
    if (ok && info.kind != FILE_REGULAR) {
        *error = file_error_other(TEXT("expected a regular file"));
        ok = false;
    }
    if (ok)
        ok = probe_read_limited(fd, PERSIST_LIMIT + 1, out, error);
    file_close(fd);
    return ok;
}

// The log that `restore_state` takes: the message goes to the host's log.
static void probe_log_thunk(void *context, struct slice message) {
    (void)context;
    settings_log(message);
}

// probe.rs:20-22
struct slice_option probe_directory(void) {
    return probe_argument(FLAG);
}

// probe.rs:24-31
struct slice_option probe_argument(struct slice flag) {
    // The process arguments, as `args_os` gives them: the value is the one after the first `flag`.
    int count = *_NSGetArgc();
    char **args = *_NSGetArgv();
    int i = 0;
    while (i < count && !slice_equal(slice_of(args[i]), flag))
        i++;
    i++;
    if (i >= count)
        return (struct slice_option){};
    struct slice path = slice_of(args[i]);
    if (!path.length || slice_starts(path, TEXT("--")))
        return (struct slice_option){};
    for (int j = i + 1; j < count; j++)
        if (slice_equal(slice_of(args[j]), flag))
            return (struct slice_option){};
    return (struct slice_option){true, path};
}

void exact_mac_prepare_probe_settings(void) {
    HOST_CALL;
    struct slice_option directory = probe_directory();
    if (!probe_argument(TEXT("--exact-probe")).some || !directory.some) {
        probe_refuse(format("provide --exact-probe <report.json> and {} <dir>", FLAG));
        return;
    }
    struct file_error error = {};
    if (!directory_make_all(directory.value, &error))
        probe_refuse(format("choose a directory for {} ({})", FLAG, error.text));
}

// probe.rs:49-55
struct slice probe_path(const struct probe *self, const void *key) {
    // Keep bundle and slot names distinct on case-insensitive volumes.
    const struct slice *name = key;
    struct builder text = {};
    put(&text, self->first.bundle);
    put_byte(&text, '\0');
    put(&text, *name);
    struct u8_x32 digest = core_sha256_sha256(bytes_of_text(built(&text)));
    struct builder file = {};
    for (size_t i = 0; i < sizeof digest.at; i++)
        put_format(&file, "{:02x}", digest.at[i]);
    return path_join(self->second, built(&file));
}

// probe.rs:57-80
struct u8_list_option probe_read(const struct probe *self, const void *key) {
    struct u8_list bytes = {};
    struct file_error error = {};
    if (probe_read_file(probe_path(self, key), &bytes, &error))
        return bytes.count <= PERSIST_LIMIT ? (struct u8_list_option){true, bytes}
                                            : (struct u8_list_option){};
    if (error.kind != FILE_NOT_FOUND)
        probe_refuse(format("could not read {}, check the settings files ({})", FLAG, error.text));
    return (struct u8_list_option){};
}

// probe.rs:84-87
struct plan_value_option probe_load(const struct probe *self, const struct plan *plan, uint32_t id) {
    const void *key = settings_preferences_key(&self->first, plan, id);
    if (!key)
        return (struct plan_value_option){};
    struct u8_list_option bytes = probe_read(self, key);
    if (!bytes.some)
        return (struct plan_value_option){};
    return observe_restore_state(plan, id, bytes.value, probe_log_thunk, nullptr);
}

// probe.rs:89-103
void probe_save(const struct probe *self, const struct plan *plan, uint32_t id,
                const struct plan_value *value) {
    const void *key = settings_preferences_key(&self->first, plan, id);
    if (!key)
        return;
    struct slice_option text = observe_save(plan, plan_slot(plan, id)->ty, value);
    if (!text.some) {
        probe_refuse(format("could not save {}, keep the value within {} bytes", FLAG, PERSIST_LIMIT));
        return;
    }
    struct file_error error = {};
    if (!probe_replace(probe_path(self, key), bytes_of_text(text.value), &error))
        probe_refuse(format("could not save {}, choose a writable directory ({})", FLAG, error.text));
}

// probe.rs:107-119
// The menu bar opens before the session can restore its locale slot.
struct slice_option probe_chosen_language(struct slice app) {
    struct settings_preferences_option preferences = settings_preferences();
    if (!preferences.some)
        return (struct slice_option){};
    const void *key = settings_preferences_named_key(&preferences.value, app, TEXT("#locale"));
    if (!key)
        return (struct slice_option){};
    struct u8_list bytes = {};
    struct slice_option directory = probe_directory();
    if (directory.some) {
        struct probe probe_value = {preferences.value, directory.value};
        struct u8_list_option probed = probe_read(&probe_value, key);
        if (!probed.some)
            return (struct slice_option){};
        bytes = probed.value;
    } else {
        struct slice_option text = settings_preferences_read(key);
        if (!text.some)
            return (struct slice_option){};
        bytes = bytes_of_text(text.value);
    }
    if (bytes.count > PERSIST_LIMIT)
        return (struct slice_option){};
    struct slice_option tag = observe_decode_string(bytes);
    if (!tag.some || !tag.value.length || !strings_valid_preference(tag.value))
        return (struct slice_option){};
    return tag;
}

// probe.rs:133-146
bool probe_replace(struct slice path, struct u8_list bytes, struct file_error *error) {
    // arc4random has no preconditions. O_EXCL refuses any collision.
    struct slice tmp = path_with_extension(path, format("{}", arc4random()));
    int fd = open(slice_c(tmp), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) {
        *error = file_error_last();
        return false;
    }
    bool result = file_write_to(fd, text_of_bytes(bytes), error) && file_rename(tmp, path, error);
    if (!result)
        file_remove(tmp, nullptr);
    file_close(fd);
    return result;
}
#endif
