#ifndef EXACT_C23_TESTS_VERIFY_SRC_WALK_TESTS_H
#define EXACT_C23_TESTS_VERIFY_SRC_WALK_TESTS_H

#include <stdbool.h>

bool verify_test_src_walk_timer(void);
bool verify_test_src_walk_seeded_timer(void);
bool verify_test_src_walk_stateful_provider(void);
bool verify_test_src_walk_seeded_stateful_provider(void);
bool verify_test_src_walk_cancelled(void);
bool verify_test_src_walk_after_components(void);
bool verify_test_src_walk_always_components(void);

#endif
