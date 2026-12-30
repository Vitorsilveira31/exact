#ifndef COMPILER_WEB_PAINT_PARTS_H
#define COMPILER_WEB_PAINT_PARTS_H
#include "projection.h"

struct web_ink {
    bool carries, reads, slots, pin, layer;
};

bool web_part_rule(struct web_projection *context, const struct slice_slice_slice_triple *part,
                   struct slice value, struct slice *error);
bool web_part_color(struct web_projection *context, uint32_t site, struct slice property,
                    struct slice value, struct slice *error);
bool web_data_reserved(struct slice word);
bool web_fills_slider(const struct web_page *page);
void web_slider_runtime(struct web_page *page);
void web_ink_prepare(struct web_projection *context);
void web_ink_pin(struct web_projection *context, uint32_t site, uint32_t node, uint32_t value,
                 struct builder *values, struct builder *updates, struct slice guard, bool *needed);
bool web_ink_slots(struct web_projection *context, const struct nodes_row *node, struct bindings_row binding,
                   struct plan_value value, struct builder *css, struct slice *error);
void web_destructive_button(struct web_projection *context, uint32_t site, struct builder *out);
bool web_shape_css(struct builder *out, const struct basic_shape *shape, bool position);
bool web_clip_css(struct builder *out, const struct clip *clip);
bool web_material_attribute(struct web_projection *context, uint32_t site, struct slice tag,
                            enum generated_prop_id id, const struct plan_value *value,
                            struct builder *out, struct slice *error);
bool web_material_live(struct web_projection *context, uint32_t site, struct slice tag,
                       const struct bindings_row *binding, struct builder *out, struct slice *error);
#endif
