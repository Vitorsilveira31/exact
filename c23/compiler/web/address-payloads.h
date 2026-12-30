#ifndef COMPILER_WEB_ADDRESS_PAYLOADS_H
#define COMPILER_WEB_ADDRESS_PAYLOADS_H
#include "address-check.h"

struct web_credential {
    uint32_t site, action, param;
};
LIST(web_credentials, struct web_credential);

bool web_first_sensitive(const struct plan *plan);
struct web_credentials web_credential_seeds(const struct plan *plan);
bool web_address_attach(struct address_graph *graph, const struct plan *plan, struct slice *error);
#endif
