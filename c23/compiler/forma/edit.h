#ifndef COMPILER_FORMA_EDIT_H
#define COMPILER_FORMA_EDIT_H
#include "forma.h"

struct slice_option forma_role_key(const struct vocab *vocab, struct slice name);
bool forma_edit_resolve(struct slice before, struct slice name, struct slice value, const struct vocab *vocab,
                        struct slice *authored, bool *dial, uint32_t *line, struct slice *error);
bool forma_set_token_text(struct slice before, struct slice name, struct slice value, const struct vocab *vocab,
                          const struct forma_params_params *params, struct slice *edited, struct slice *error);
#endif
