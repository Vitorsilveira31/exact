#ifndef COMPILER_WEB_TX_LAZY_H
#define COMPILER_WEB_TX_LAZY_H
#include "projection.h"

struct web_activation {
    struct slice file, script, body, initial;
};
LIST(web_activations, struct web_activation);
bool web_tx_may_share(const struct web_projection *context);
bool web_shared_guard_views(const struct web_projection *context);
struct slice web_tx_branch(struct web_projection *context, uint32_t id, bool initial);

bool web_inline_activation(struct web_projection *context, struct slice js, struct slice joined,
                           size_t before_drain, struct slice *error);
bool web_tx_document(struct web_projection *context, size_t documents, struct slice file,
                     struct web_activations *entries, struct slice *error);
bool web_tx_publish(struct web_projection *context, struct web_activations entries, struct slice *error);
#endif
