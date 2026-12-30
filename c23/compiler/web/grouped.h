#ifndef COMPILER_WEB_GROUPED_H
#define COMPILER_WEB_GROUPED_H
#include "../base/common.h"
struct web_projection;
struct plan;
struct nodes_row;
struct plan_value;

struct web_group {
    uint32_t site, depth, hidden;
    bool list, listed, section, card, row, wrap, visible;
    uint32_t offset;
    struct slice header;
};
LIST(web_groups, struct web_group);

struct web_group_part {
    struct slice role, name, label;
    bool override_id, copy;
};

struct web_group_part web_group_begin(struct web_projection *context, uint32_t site, struct slice tag,
                                      bool list, struct slice_option role);
void web_group_attributes(struct web_projection *context, struct web_group_part part);
void web_group_visibility(struct web_projection *context, struct slice css, bool excluded);
void web_grouped_refresh(const struct web_projection *context, struct builder *script);
void grouped_symbol_attr(struct web_projection *context, const struct nodes_row *node, struct slice source);
bool grouped_marker(struct web_projection *context, const struct nodes_row *node, uint32_t site,
                    const struct plan_value *value, struct slice *error);
bool web_grouped_record(const struct plan *input, struct plan *out, struct slice *error);
#endif
