#ifndef EXACT_C23_TESTS_VERIFY_SRC_CANONICAL_H
#define EXACT_C23_TESTS_VERIFY_SRC_CANONICAL_H

#include "../../compiler/base/base.h"

struct session_verify_src_canonical_static {
    struct slice path;
    uint32_t line;
    struct slice name;
};
LIST(session_verify_src_canonical_static_list, struct session_verify_src_canonical_static);

struct session_verify_src_canonical_static_list
session_verify_src_canonical_scan_statics(struct slice path, struct slice source);
enum session_verify_src_canonical_class {
    SESSION_VERIFY_SRC_CANONICAL_FIXED,
    SESSION_VERIFY_SRC_CANONICAL_CROSS_SESSION_COUNTER,
    SESSION_VERIFY_SRC_CANONICAL_INTERN_TABLE,
    SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC,
};
struct session_verify_src_canonical_inventory_entry {
    struct slice path;
    struct slice name;
    enum session_verify_src_canonical_class class;
};
bool session_verify_src_canonical_inventory_contains(struct slice path, struct slice name);
bool session_verify_src_canonical_classify(
    struct slice path, struct slice name, enum session_verify_src_canonical_class *class);
bool session_verify_src_canonical_verify_inventory(struct slice root, uint32_t *count);
bool verify_test_session_verify_src_canonical(void);

#endif
