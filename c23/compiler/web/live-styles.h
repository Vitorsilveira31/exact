#ifndef COMPILER_WEB_LIVE_STYLES_H
#define COMPILER_WEB_LIVE_STYLES_H
#include "projection.h"

extern const struct slice WEB_ACCENT_TEXT;
void web_paint_color(struct web_page *page, struct builder *out, struct color_value color);
bool web_style_follows(struct web_projection *context, const struct bindings_row *binding);
bool web_style_merged(const struct plan *plan, const struct nodes_row *row, const struct bindings_row *binding);
bool web_style_writer(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                      uint32_t node, uint32_t value, struct builder *values, struct builder *updates,
                      struct slice *error);
bool web_command_mode(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                      uint32_t locals, struct bytecode_instruction command, struct builder *out,
                      struct slice *error);
bool web_mode_helpers(struct web_projection *context, struct builder *out, struct slice *error);
struct slice web_window_words(const struct web_projection *context, uint32_t tuple);
bool web_style_value(struct web_projection *context, const struct nodes_row *node, struct bindings_row binding,
                     struct plan_value value, uint32_t tuple, struct slice *css, struct slice *error);
bool web_svg_region(const struct nodes_row *node, enum generated_style_id id);
bool web_keep_style(struct slice tag, const struct bindings_row *binding);
struct generated_style_id_option web_look_part(uint16_t id);
bool web_changing_hint(const struct plan *plan, const struct bindings_row *binding);
bool web_changing_press(const struct plan *plan, const struct bindings_row *binding);
bool web_press_choice(struct web_projection *context, const struct nodes_row *node,
                      struct bindings_row binding, struct plan_value value, uint32_t tuple,
                      struct slice *key, struct slice *error);
bool web_looks_prepare(struct web_projection *context, struct slice *error);
void web_control_sheet(const struct web_page *page, struct builder *out);
bool web_looks_node(struct web_projection *context, const struct nodes_row *node,
                    struct bindings_row_list bindings, struct slice *error);
bool web_control_mode(struct web_projection *context, uint32_t site, uint32_t node, uint32_t value,
                      struct builder *values, struct builder *updates, struct slice guard, bool *needed,
                      struct slice *error);

#endif
