// Local image requests from the initial markup of a static publication.
#ifndef COMPILER_WEB_IMAGE_PATHS_H
#define COMPILER_WEB_IMAGE_PATHS_H
#include "../diag/diag.h"

struct external_paths;
struct web_image_requests {
    struct json content_types;
    struct slice_size_pair_list pending;
};

struct web_image_refusal {
    struct slice site;
    struct diag_diagnostic diagnostic;
};
LIST(web_image_refusal_list, struct web_image_refusal);

void web_image_request(struct web_image_requests *requests, const struct slice_slice_map *urls,
                       struct slice source, size_t site);
// Pass the complete publication, including its routes.json if any. Consumes the pending requests.
struct web_image_refusal_list web_image_check(struct web_image_requests *requests,
                                              const struct slice_slice_map *urls,
                                              const struct external_paths *external, bool routed,
                                              const struct slice_slice_map *files);
#endif
