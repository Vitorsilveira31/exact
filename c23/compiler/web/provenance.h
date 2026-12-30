#ifndef COMPILER_WEB_PROVENANCE_H
#define COMPILER_WEB_PROVENANCE_H
#include "projection.h"

bool web_provenance_page(struct web_projection *page, const struct source_map *map, struct slice url,
                         struct slice *error);
bool web_provenance_node(const struct web_projection *page, uint32_t site, bool emitted, struct slice *error);
bool web_host_sites(const struct web_projection *page, struct builder *script, struct slice *error);
bool web_host_site_css(enum generated_style_id id);
bool web_provenance_publish(const struct web_projection *page, struct web_build *build, struct slice *error);
#endif
