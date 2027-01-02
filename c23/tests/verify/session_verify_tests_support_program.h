#ifndef EXACT_C23_TESTS_VERIFY_SESSION_VERIFY_TESTS_SUPPORT_PROGRAM_H
#define EXACT_C23_TESTS_VERIFY_SESSION_VERIFY_TESTS_SUPPORT_PROGRAM_H

#include "../../compiler/base/file.h"
#include "../../json.h"

bool verify_session_verify_tests_support_program_exact(struct slice executable,
                                                       struct slice *out);
const Json *verify_session_verify_tests_support_program_envelope(Document *document,
                                                                 struct slice stdout_text,
                                                                 struct slice status_text,
                                                                 struct slice stderr_text,
                                                                 struct slice *error);

#endif
