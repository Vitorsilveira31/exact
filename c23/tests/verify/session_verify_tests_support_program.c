#include "session_verify_tests_support_program.h"

#include <stdlib.h>

static struct slice verify_session_verify_tests_support_program_parent(struct slice path) {
    uint32_t end = path.length;
    while (end && path.at[end - 1] != '/')
        end--;
    return end ? (struct slice){path.at, end - 1} : (struct slice){};
}

bool verify_session_verify_tests_support_program_exact(struct slice executable,
                                                       struct slice *out) {
    const char *configured = getenv("EXACT_VERIFY_TEST_BINARY");
    if (configured && configured[0]) {
        *out = slice_of(configured);
        return true;
    }
    // C verification builds inject this path; Cargo's test-artifact layout is not used here.
    if (getenv("EXACT_SESSION_TEST_PREBUILT") == nullptr)
        return false;
    struct slice dir = verify_session_verify_tests_support_program_parent(executable);
    if (slice_ends(dir, TEXT("/deps")))
        dir = verify_session_verify_tests_support_program_parent(dir);
    if (!dir.length)
        return false;
    *out = path_join(dir, TEXT("exact"));
    return true;
}

const Json *verify_session_verify_tests_support_program_envelope(Document *document,
                                                                 struct slice stdout_text,
                                                                 struct slice status_text,
                                                                 struct slice stderr_text,
                                                                 struct slice *error) {
    const Json *root = json_read(document, stdout_text.at, (int)stdout_text.length);
    if (!root && error)
        *error = format("no envelope: invalid JSON\n{}\n{}",
                        status_text, stderr_text);
    return root;
}
