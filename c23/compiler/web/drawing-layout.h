#ifndef COMPILER_WEB_DRAWING_LAYOUT_H
#define COMPILER_WEB_DRAWING_LAYOUT_H
#include "../driver/driver.h"

#define DRAWING_LAYOUT_SECTION TEXT("exact.drawer.layout")
struct drawing_layout;
struct drawing_layout_entry {
    struct slice name;
    struct drawing_layout *layout;
};
LIST(drawing_layouts, struct drawing_layout_entry);

// The module table and the drawLayouts array use the same name order.
bool drawing_layout_select(const struct plan *plan, const struct sites *sites, const struct json *rows,
                           struct drawing_layouts *layouts, uint32_t *writers, struct slice *error);
bool drawing_layout_from_contract(struct slice entry, struct slice name, struct drawing_layout **out,
                                  struct slice *error);
uint32_t drawing_layout_fixed_bytes(const struct drawing_layout *layout);
bool drawing_layout_verify(const struct drawing_layout *layout, struct slice signature, uint32_t id,
                           struct slice *error);
struct slice drawing_layout_rust(const struct drawing_layout *layout);
struct slice drawing_writer_args(uint32_t writers);
struct slice drawing_layout_js(const struct drawing_layout *layout, struct slice arguments);
void drawing_writers_emit(struct builder *js, uint32_t writers, struct slice arguments);
#endif
