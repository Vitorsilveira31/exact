#include "../../compiler/selection/verify/child_session.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool src_child_journal(const char *contents, struct slice *path, char **root) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-child-XXXXXX", slice_of(tmp));
    *root = mkdtemp((char *)pattern.at);
    if (!*root)
        return false;
    *path = path_join(slice_of(*root), TEXT("journal"));
    FILE *file = fopen(slice_c(*path), "wb");
    if (!file)
        return false;
    size_t length = strlen(contents);
    bool wrote = fwrite(contents, 1, length, file) == length;
    bool closed = fclose(file) == 0;
    bool ok = wrote && closed;
    if (!ok) {
        unlink(slice_c(*path));
        rmdir(*root);
    }
    return ok;
}

bool verify_test_src_child(void) {
    static const char printed[] =
        "thread '<unnamed>' panicked at session/verify/src/seed.rs:24:25:\n"
        "router URL is refused: the location table refuses it\n"
        "note: run with `RUST_BACKTRACE=1`\n";
    struct slice path = {}, error = {};
    char *root = nullptr;
    if (!src_child_journal("fork\topen /\ndone\nfork\topen /items/1; press node 26\n",
                           &path, &root))
        return false;
    struct verify_child_journal journal = {.path = path, .append_file = -1};
    bool noted = false;
    bool ok = verify_child_note_exit(&journal, slice_of(printed), &noted, &error) && noted;
    struct slice text = {};
    struct file_error read_error = {};
    ok = ok && file_read_text(path, &text, &read_error)
         && slice_ends(text, TEXT("panicked\topen /items/1; press node 26\t"
                                  "router URL is refused: the location table refuses it\n"));
    unlink(slice_c(path));
    rmdir(root);
    if (!ok)
        return false;

    root = nullptr;
    error = (struct slice){};
    if (!src_child_journal("fork\topen /\ndone\nreached\topen /; back\t7\t1.ab\topen /\x1f"
                           "back\n",
                           &path, &root))
        return false;
    journal = (struct verify_child_journal){.path = path, .append_file = -1};
    noted = false;
    ok = verify_child_note_exit(&journal, TEXT(""), &noted, &error) && noted;
    text = (struct slice){};
    ok = ok && file_read_text(path, &text, &read_error)
         && slice_ends(text, TEXT("ended\topen /; back\t7\t1.ab\topen /\x1f"
                                  "back\n"));
    unlink(slice_c(path));
    rmdir(root);
    if (!ok)
        return false;

    root = nullptr;
    if (!src_child_journal("fork\topen /\ndone\n", &path, &root))
        return false;
    journal = (struct verify_child_journal){.path = path, .append_file = -1};
    noted = true;
    ok = verify_child_note_exit(&journal, slice_of(printed), &noted, &error) && !noted;
    unlink(slice_c(path));
    rmdir(root);
    return ok;
}
