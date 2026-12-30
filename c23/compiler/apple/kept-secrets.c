// apple/src/kept_secrets.rs and apple/keychain/src/{kept,lease}.rs
#include "kept-secrets.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_SECRETS
#include "../base/file.h"
#include "../grants/grants.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

struct kept_secret_store {
    struct kept_ops ops;
    struct slice service, marks, lease;
};

bool kept_secrets_in_directory(struct kept_ops ops, struct slice app, struct slice directory,
                               struct kept_secrets *out, struct slice *error) {
    if (!app.length || app.at[0] == '.' || slice_contains(app, TEXT("/")) || slice_contains(app, TEXT("\0"))) {
        *error = TEXT("secret EINVAL: name the app by its bundle identifier");
        return false;
    }
    struct slice service = format("{}/exact.secrets", app);
    struct kept_secret_store store = {
        .ops = ops,
        .service = service,
        .marks = format("{}/lease", service),
        .lease = path_join(directory, format(".{}.exact.secrets.lease", app)),
    };
    out->value = BOX(store);
    return true;
}

bool kept_secrets_open(struct kept_secrets *out, struct slice *error) {
    struct slice_option app = kept_secrets_bundle_identifier();
    if (!app.some) {
        *error = TEXT("the app has no bundle identifier to keep secrets for");
        return false;
    }
    struct slice_option home = environment(TEXT("HOME"));
    if (!home.some || !path_is_absolute(home.value)) {
        *error = TEXT("secret EUNAVAILABLE: no home directory to lease kept secrets in");
        return false;
    }
    struct slice root = path_join(home.value, TEXT("Library/Application Support"));
    return kept_secrets_in_directory(kept_security(), app.value, path_join(root, app.value), out, error);
}

static bool valid_name(struct slice name, struct slice *error) {
    if (grants_valid_name(name))
        return true;
    *error = TEXT("secret EINVAL: a secret name is 1 to 64 of a-z, 0-9, `.`, `_` and `-`");
    return false;
}

static bool refusal(int32_t status, const char *op, struct slice *error) {
    const char *code = status == KEPT_LOCKED                ? "EUNAVAILABLE_LOCKED"
                       : status == KEPT_MISSING_ENTITLEMENT ? "EUNAVAILABLE"
                                                            : "EIO";
    *error = format("secret {}: keychain {}: OSStatus {}", code, op, status);
    return false;
}

// A locked Keychain may report an item as absent. A separate mark must be readable or writable
// before accepting an absence or removing an item.
static int32_t unlocked(const struct kept_secret_store *store) {
    struct kept_item mark = {store->marks, TEXT("lease.mark")};
    const struct kept_ops *ops = &store->ops;
    struct slice ignored = {};
    int32_t status = ops->copy(ops->context, mark, &ignored);
    if (status == KEPT_NOT_FOUND) {
        status = ops->add(ops->context, mark, TEXT("1"));
        if (status == KEPT_DUPLICATE)
            status = ops->copy(ops->context, mark, &ignored);
    }
    return status == KEPT_NOT_FOUND ? KEPT_LOCKED : status;
}

static bool read_item(const struct kept_secret_store *store, struct kept_item item, struct slice_option *out,
                      struct slice *error) {
    const struct kept_ops *ops = &store->ops;
    struct slice bytes = {};
    int32_t status = ops->copy(ops->context, item, &bytes);
    if (status == KEPT_NOT_FOUND) {
        status = unlocked(store);
        // The device may have unlocked since the first read.
        if (status == KEPT_SUCCESS)
            status = ops->copy(ops->context, item, &bytes);
    }
    if (status == KEPT_NOT_FOUND) {
        *out = (struct slice_option){};
        return true;
    }
    if (status != KEPT_SUCCESS)
        return refusal(status, "read", error);
    if (!text_is_utf8(bytes)) {
        *error = TEXT("secret EIO: keychain read: not UTF-8");
        return false;
    }
    *out = (struct slice_option){true, bytes};
    return true;
}

bool kept_secrets_read(const struct kept_secrets *self, struct slice name, struct slice_option *out,
                       struct slice *error) {
    const struct kept_secret_store *store = self->value;
    if (!valid_name(name, error))
        return false;
    return read_item(store, (struct kept_item){store->service, name}, out, error);
}

// The lease files hold no secrets. Class D lets the Keychain itself answer before first unlock.
static bool keep_readable(int fd) {
    enum { set_protection_class = 64, class_d = 4 };
    if (fcntl(fd, set_protection_class, class_d) == 0)
        return true;
    return errno == ENOTSUP || errno == EINVAL || errno == ENOTTY;
}

static bool create_private(struct slice directory) {
    char *path = slice_c(directory);
    if (mkdir(path, 0700) == 0 || errno == EEXIST)
        return true;
    if (errno != ENOENT)
        return false;
    struct slice_option parent = path_parent(directory);
    if (!parent.some || !parent.value.length || !create_private(parent.value))
        return false;
    return mkdir(path, 0700) == 0 || errno == EEXIST;
}

static bool refused_file(const struct kept_secret_store *store, const char *what, struct slice *error) {
    struct file_error failure = file_error_last();
    bool locked = failure.kind == FILE_PERMISSION_DENIED && unlocked(store) == KEPT_LOCKED;
    *error = format("secret {}: {}: {}", locked ? "EUNAVAILABLE_LOCKED" : "EIO", what, failure.text);
    return false;
}

static bool wait_for_lease(int fd, int64_t deadline, struct slice *error) {
    struct file_error failure = {};
    while (!file_try_lock(fd, &failure)) {
        if (failure.kind != FILE_WOULD_BLOCK) {
            *error = format("secret EIO: lock the kept-secret lease: {}", failure.text);
            return false;
        }
        int64_t remaining = deadline - clock_monotonic();
        if (remaining <= 0) {
            *error = TEXT("secret EBUSY: another writer holds the kept-secret lease");
            return false;
        }
        pause_for(remaining < 10000000 ? remaining : 10000000);
    }
    return true;
}

struct kept_lease {
    int anchor;
    struct file_information identity;
};

static bool same_directory(const struct kept_secret_store *store, const struct kept_lease *lease) {
    struct file_information current = {};
    return file_link_status(store->lease, &current, nullptr) &&
           current.device == lease->identity.device && current.node == lease->identity.node;
}

static bool hold_lease(const struct kept_secret_store *store, struct kept_lease *lease, struct slice *error) {
    int64_t deadline = clock_monotonic() + 2000000000;
    const char *path = slice_c(store->lease);
    for (unsigned attempt = 0; attempt < 4; attempt++) {
        if (!create_private(store->lease))
            return refused_file(store, "open the kept-secret lease", error);
        int fd = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (fd < 0)
            return refused_file(store, "open the kept-secret lease", error);
        if (!keep_readable(fd)) {
            refused_file(store, "open the kept-secret lease", error);
            close(fd);
            return false;
        }
        if (!wait_for_lease(fd, deadline, error)) {
            close(fd);
            return false;
        }
        // A directory moved between open and lock no longer excludes other writers.
        if (!file_status_of(fd, &lease->identity, nullptr) || !same_directory(store, lease)) {
            close(fd);
            continue;
        }
        int marker = openat(fd, "lease", O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
        if (marker < 0 || !keep_readable(marker)) {
            refused_file(store, "keep the kept-secret lease file", error);
            if (marker >= 0)
                close(marker);
            close(fd);
            return false;
        }
        close(marker);
        lease->anchor = fd;
        return true;
    }
    *error = TEXT("secret EIO: the kept-secret lease directory keeps being replaced; "
                  "leave the app's support directory to the app");
    return false;
}

static bool held(const struct kept_secret_store *store, const struct kept_lease *lease, struct slice *error) {
    if (same_directory(store, lease))
        return true;
    *error = TEXT("secret EIO: the kept-secret lease directory was replaced while held");
    return false;
}

static bool write_item(const struct kept_secret_store *store, const struct kept_lease *lease, struct kept_item item,
                       struct slice_option value, struct slice *error) {
    const struct kept_ops *ops = &store->ops;
    if (!value.some) {
        int32_t status = unlocked(store);
        if (status != KEPT_SUCCESS)
            return refusal(status, "forget", error);
        if (!held(store, lease, error))
            return false;
        status = ops->remove(ops->context, item);
        return status == KEPT_SUCCESS || status == KEPT_NOT_FOUND || refusal(status, "forget", error);
    }
    if (!held(store, lease, error))
        return false;
    int32_t status = ops->update(ops->context, item, value.value);
    if (status == KEPT_NOT_FOUND) {
        if (!held(store, lease, error))
            return false;
        status = ops->add(ops->context, item, value.value);
    }
    if (status == KEPT_DUPLICATE) {
        if (!held(store, lease, error))
            return false;
        status = ops->update(ops->context, item, value.value);
    }
    return status == KEPT_SUCCESS || refusal(status, "write", error);
}

bool kept_secrets_write(const struct kept_secrets *self, struct slice name, struct slice_option_option seen,
                        struct slice_option value, bool *out, struct slice *error) {
    const struct kept_secret_store *store = self->value;
    if (!valid_name(name, error))
        return false;
    struct kept_item item = {store->service, name};
    struct kept_lease lease = {};
    if (!hold_lease(store, &lease, error))
        return false;
    struct slice_option current = {};
    bool ok = !seen.some || read_item(store, item, &current, error);
    if (ok) {
        *out = !seen.some || slice_option_equal(current, seen.value);
        if (*out)
            ok = write_item(store, &lease, item, value, error);
    }
    close(lease.anchor);
    return ok;
}
#endif
