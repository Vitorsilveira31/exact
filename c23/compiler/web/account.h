#ifndef COMPILER_WEB_ACCOUNT_H
#define COMPILER_WEB_ACCOUNT_H
#include "projection.h"

bool web_account_declared(const struct plan *plan);
bool web_account_prepare(struct web_projection *page, struct slice *error);
bool web_account_runtime(struct web_projection *page, struct builder *out, struct slice *error);
bool web_account_publish(struct web_projection *page, struct slice *error);
#endif
