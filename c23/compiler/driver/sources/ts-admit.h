#ifndef EXACT_TS_ADMIT_H
#define EXACT_TS_ADMIT_H
#include "ts-source.h"

#if CONTRACT_TS_IMPORTS
// A module reference is an index, so forwarding two namespaces to one another
// never requires copying their exports.
enum ts_secret_value {
    SECRET_UNRELATED,
    SECRET_OPERATION,
    SECRET_NAMESPACE,
    SECRET_LOCAL_BASE
};

struct secret_scope {
    uint32_t first, end;
};

struct secret_symbol {
    struct slice name;
    struct secret_scope scope;
    uint32_t token, previous, value;
    bool reassigned, exported;
};
LIST(secret_symbols, struct secret_symbol);

struct secret_alias {
    uint32_t pattern, expression, end;
};
LIST(secret_aliases, struct secret_alias);

struct secret_file {
    const struct ts_module *source;
    struct slice_u32_map links, forwarded, by_name;
    struct secret_symbols names;
    struct secret_aliases aliases;
};

struct secret_bindings {
    struct secret_file *file;
    struct secret_file *all;
    struct ts_tokens tokens;
};

struct secret_reservations {
    struct slice_option auth;
    struct slice_set headers, held, kept;
    struct slice policy_name, policy;
};
#endif
#endif
