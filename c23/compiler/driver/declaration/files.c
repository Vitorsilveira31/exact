// contract/cli/src/declaration/files.rs
#include "../driver.h"

struct files_resolved_read {
    const struct resolve_resolved *resolved;
    struct slice app;
};

struct files_under_read {
    struct slice root, key;
};

static bool files_read_resolved(void *context, struct slice *out, struct file_error *error) {
    const struct files_resolved_read *source = context;
    return resolve_resolved_read(source->resolved, source->app, out, error);
}

static bool files_read_under(void *context, struct slice *out, struct file_error *error) {
    const struct files_under_read *source = context;
    return resolve_read_under(source->root, source->key, out, error);
}

// files.rs:16-18
bool declaration_files_read(struct declaration_files *self, const struct resolve_resolved *resolved,
                            struct slice app, struct slice *out, struct file_error *error) {
    struct files_resolved_read source = {resolved, app};
    return declaration_files_capture(self, resolved->key, files_read_resolved, &source, out, error);
}

// files.rs:20-28
bool declaration_files_read_at(struct declaration_files *self, struct slice root, struct slice path,
                               struct slice *out, struct file_error *error) {
    struct slice key;
    if (!path_canonical(path, &key, error))
        return false;
    if (!path_starts_with(key, root)) {
        *error = (struct file_error){FILE_OTHER,
                                     backend_refuse(TEXT("keep the declaration inside its authorized root"))};
        return false;
    }
    struct files_under_read source = {root, key};
    return declaration_files_capture(self, key, files_read_under, &source, out, error);
}

// files.rs:30-45
bool declaration_files_capture(struct declaration_files *self, struct slice key,
                               bool (*read)(void *context, struct slice *out, struct file_error *error),
                               void *context, struct slice *out, struct file_error *error) {
    struct slice *cached = slice_slice_map_get(self->texts, key);
    if (cached) {
        *out = *cached;
        return true;
    }
    struct slice text;
    if (!read(context, &text, error))
        return false;
    slice_slice_map_put(&self->texts, key, text);
    *out = text;
    return true;
}
