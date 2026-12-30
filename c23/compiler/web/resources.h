#ifndef COMPILER_WEB_RESOURCES_H
#define COMPILER_WEB_RESOURCES_H
#include "projection.h"

struct web_resources {
    struct builder script, start, prepare, release;
    bool transactional;
};

bool web_alternative(struct slice *text, struct slice key, bool selected, struct slice *error);
bool web_resource_initial(const struct plan *plan, uint32_t id, struct plan_value *out);
bool web_resource_placeholder(const struct plan *plan, const struct resources_row *row, uint32_t ty,
                              struct plan_value *out);
struct slice web_resource_current(const struct plan *plan, uint32_t id);
bool web_drops_answers(const struct web_projection *context);
bool web_request(const struct plan *plan, const struct fetches_row *fetch, struct builder *out,
                 struct slice *error);
void web_request_formatters(const struct plan *plan, struct builder *out);
bool web_request_response(const struct plan *plan, struct slice *response, struct slice *error);
bool web_module_request(struct web_projection *page, const struct modules_row *module,
                        struct builder *out, struct slice *error);
bool web_app_source(const struct web_projection *page, struct slice name);
bool web_named_value(const struct plan *plan, uint32_t ty, struct slice value,
                     struct builder *out, struct slice *error);
bool web_app_request(struct web_projection *page, struct slice name, struct builder *out,
                     struct slice *error);
bool web_decoder(const struct plan *plan, const struct fetches_row *fetch, uint32_t ty,
                 struct builder *out, struct slice *error);
bool web_resources_prepare(struct web_projection *page, struct web_resources *out,
                           bool (*depends)(struct web_projection *, struct plan_code, bool),
                           struct slice *error);
#endif
