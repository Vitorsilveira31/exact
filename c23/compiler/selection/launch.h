#ifndef COMPILER_SELECTION_LAUNCH_H
#define COMPILER_SELECTION_LAUNCH_H
#include "../loader/loader.h"

enum {
    EXLS_VERSION = 1,
    EXLS_HAS_ROUTE_GUARDS = 1,
    EXLS_HAS_ROUTE_DEPENDENT = 2,
    EXLS_HAS_LIMITS = 4,
    EXLS_HEADER_BYTES = 17,
    EXLS_MAX_BYTES = 65536,
    EXLS_MAX_HEADERS = 16,
    EXLS_MAX_BODY = 32768,
};

bool exls_validate_request(const struct api_work_unit *request, bool allow_cleartext, struct slice *error);
#endif
