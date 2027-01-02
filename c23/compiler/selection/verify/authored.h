// session/verify/src/authored.rs; authored test parsing and execution contracts.
#ifndef EXACT_VERIFY_AUTHORED_H
#define EXACT_VERIFY_AUTHORED_H

#include "../contract-test.h"

struct compiled_collection;

bool verify_authored_read(struct slice app, const struct plan *plan, const struct source_map *map,
                          struct ast_file *file, struct slice *streams, bool *present,
                          struct slice *error);
struct json verify_authored_check(const struct test_decl *test, bool supplied_answers,
                                  struct plan *plan, struct source_map *map,
                                  const struct compiled_collection *collection,
                                  struct slice streams, const struct ast_file *file);

#endif
