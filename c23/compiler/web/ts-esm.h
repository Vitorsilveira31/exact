#ifndef COMPILER_WEB_TS_ESM_H
#define COMPILER_WEB_TS_ESM_H
#include "projection.h"

struct web_ts_import {
    struct slice specifier;
    struct slice_list names;
    bool types_only;
};

struct web_ts_grants {
    bool clock, crypto_random;
};

typedef bool (*web_ts_link)(void *context, struct web_ts_import item, struct slice *replacement,
                            struct slice *error);

bool web_ts_transpile(struct slice source, bool entry, bool type_only, struct web_ts_grants *grants,
                      web_ts_link link, void *context, struct slice *js, struct slice_set *exports,
                      struct slice *error);
#endif
