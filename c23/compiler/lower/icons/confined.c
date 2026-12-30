// contract/lower/src/icons/confined.rs
#include "../lower.h"

// The part of `confined_read` after the file is open: its identity, then the path's resolution.
static bool confined_read_opened(int32_t file, struct slice path, struct slice root, struct u8_list *out,
                                 struct unread *error) {
    struct file_error e = {};
    struct file_information opened, checked;
    if (!file_status_of(file, &opened, &e)) {
        *error = (struct unread){UNREAD_FAILED, .failed = e.text};
        return false;
    }
    struct slice real;
    if (!path_canonical(path, &real, &e)) {
        *error = (struct unread){UNREAD_LEAVES};
        return false;
    }
    struct slice canonical_root;
    if (!path_canonical(root, &canonical_root, &e)) {
        *error = (struct unread){UNREAD_LEAVES};
        return false;
    }
    struct slice assets = path_join(canonical_root, TEXT("assets"));
    if (!path_starts_with(real, assets)) {
        *error = (struct unread){UNREAD_LEAVES};
        return false;
    }
    if (!file_status(real, &checked, &e) || !confined_same(&opened, &checked)) {
        *error = (struct unread){UNREAD_LEAVES};
        return false;
    }
    if (!file_read_from(file, out, &e)) {
        *error = (struct unread){UNREAD_FAILED, .failed = e.text};
        return false;
    }
    return true;
}

// confined.rs:34-62
bool confined_read(struct slice path, struct slice root, struct u8_list *out, struct unread *error) {
    struct file_error e = {};
    struct file_information link;
    if (!file_link_status(path, &link, &e)) {
        if (e.kind == FILE_NOT_FOUND)
            *error = (struct unread){UNREAD_MISSING, .missing = e.text};
        else
            *error = (struct unread){UNREAD_FAILED, .failed = e.text};
        return false;
    }
    // A link whose target isn't there can't be told inside.
    int32_t file;
    if (!file_open(path, (struct file_options){.read = true}, &file, &e)) {
        if (e.kind == FILE_NOT_FOUND)
            *error = (struct unread){UNREAD_LEAVES};
        else
            *error = (struct unread){UNREAD_FAILED, .failed = e.text};
        return false;
    }
    bool ok = confined_read_opened(file, path, root, out, error);
    file_close(file);
    return ok;
}

#if EXACT_UNIX
// confined.rs:65-68
bool confined_same(const struct file_information *a, const struct file_information *b) {
    return a->device == b->device && a->node == b->node;
}
#else
// confined.rs:70-73
bool confined_same(const struct file_information *a, const struct file_information *b) {
    return a->size == b->size && (a->kind == FILE_REGULAR) == (b->kind == FILE_REGULAR);
}
#endif
