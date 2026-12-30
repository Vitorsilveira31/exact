#ifndef COMPILER_WEB_KEYFRAMES_H
#define COMPILER_WEB_KEYFRAMES_H
#include "projection.h"

bool web_keyframes(struct web_projection *context, struct slice *error);
bool web_animation_css(struct builder *out, enum generated_style_id id, struct row_value row);
bool web_closing_node(struct web_projection *context, const struct nodes_row *node,
                      const struct bindings_row *binding, struct slice *error);
bool web_closing_writer(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                        uint32_t node, uint32_t value, struct builder *values, struct builder *updates,
                        struct slice *error);
bool web_closes_dialogs(const struct web_projection *context);
bool web_transition_timing(const struct transition *row, double *seconds, struct slice *css);
bool web_leaves_copies(const struct web_projection *context);
bool web_exit_runtime(const struct web_projection *context, struct builder *out, struct slice *error);
bool web_layout_script(const struct web_projection *context, struct builder *out, struct slice *error);
bool web_keyframe_effect(const struct plan *plan, const struct animations *list, struct slice *effect,
                         struct slice *error);
bool web_exit_copyable(const struct web_projection *context, uint32_t site, bool *fields, struct slice *error);
bool web_exit_script(const struct web_projection *context, struct slice_list effects, bool fields,
                     struct builder *out, struct slice *error);

#endif
