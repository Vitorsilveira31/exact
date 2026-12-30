#ifndef COMPILER_WEB_LIST_WINDOW_H
#define COMPILER_WEB_LIST_WINDOW_H
#include "output.h"

struct web_projection;
struct web_window {
    bool active, document, measured, padded, recycle, fragments, sections;
    uint32_t root, region, hold;
    struct slice page;
    double pitch, height, section_top, section_inset, section_bare;
    const struct bindings_row *keep, *estimate, *foot;
};

bool web_list_window(const struct plan *plan, uint32_t site);
bool web_list_windows(const struct plan *plan);
bool web_list_styles_rows(const struct plan *plan, uint32_t site);
enum generated_prop_id web_list_estimate(const struct plan *plan, uint32_t site);
struct web_window web_window_region(const struct plan *plan, const struct regions_row *region);
void web_window_options(struct builder *out, struct web_window window);
bool web_window_fragments(struct web_projection *context, struct web_window window, struct builder *out,
                          bool (*depends)(struct web_projection *, struct plan_code, bool),
                          struct slice *error);
uint32_t web_window_begin(struct builder *html, struct web_window window, uint32_t count);
void web_window_slot(struct builder *html, struct web_window window, uint32_t i, uint32_t count,
                     struct slice marker);
bool web_window_runtime(const struct web_projection *context, bool baked, bool exits, bool retire,
                        struct builder *out, struct slice *error);
bool web_window_listener(const struct plan *plan, uint32_t site, enum event_kind event, uint32_t node,
                         struct builder *out);
#endif
