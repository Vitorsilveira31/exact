#ifndef COMPILER_WEB_REGIONS_H
#define COMPILER_WEB_REGIONS_H
#include "projection.h"

void web_regions_prepare(struct web_projection *context, struct slice_slice_pair_list pages,
                         bool wrote_notfound);
void web_regions_launch(struct web_projection *context, struct slice path);
bool web_regions_data(const struct web_projection *context);
bool web_region_language(const struct web_projection *context);
bool web_region_deferred_navigation(const struct web_projection *context);
struct slice web_region_press(const struct web_projection *context);
void web_region_navigation(struct web_projection *context, struct builder *out);
struct slice web_region_version(const struct web_projection *context);
bool web_regions_document(const struct web_projection *context, struct slice file);
void web_region_query_shell(struct web_projection *context, struct slice page, struct slice shell);
bool web_regions_publish(struct web_projection *context, struct slice *error);
bool web_regions_static(const struct web_projection *context);
struct slice web_region_name(const struct web_projection *context);
bool web_top_entry(const struct plan *plan, struct plan_code code);
struct slice web_region_guard(const struct web_projection *context, const struct regions_row *region,
                              const struct web_scope *scope);
struct slice web_region_enter(struct web_projection *context, struct slice name);
void web_region_template(struct web_projection *context, struct slice name, struct slice path);
void web_region_visible(struct web_projection *context, struct slice name, size_t start);
bool web_region_activation(struct web_projection *context, struct slice script, bool *linked, struct slice *error);
bool web_regions_finish(struct web_projection *context, struct web_build *build, struct slice *error);
#endif
