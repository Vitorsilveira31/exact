// The tables of rows beside the nodes: what scene/tables/scene.json says of each, and the plain accessors of its rows.
#include "scene.h"

// ---- Text ----------------------------------------------------------------------------------

uint64_t scene_text_key(struct scene_text self) {
    return self.node;
}
struct u32_u32_pair scene_text_text(struct scene_text self) {
    return (struct u32_u32_pair){self.text_offset, self.text_count};
}
void scene_text_set_text(struct scene_text *self, struct u32_u32_pair at) {
    self->text_offset = at.first;
    self->text_count = at.second;
}
struct scene_text_list scene_text_rows(const struct scene_revision *r) {
    return r->texts;
}
struct scene_text_list *scene_text_rows_mut(struct scene_revision *r) {
    return &r->texts;
}
struct u64_scene_text_slice_pair_map scene_text_of(const struct scene_sides *s) {
    return s->texts;
}
struct u64_scene_text_slice_pair_map *scene_text_of_mut(struct scene_sides *s) {
    return &s->texts;
}
bool scene_text_validate(struct scene_text self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool scene_text_validate_text(struct scene_text self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_text_same(const void *a, const void *b) { return scene_text_equal(*(const struct scene_text *)a, *(const struct scene_text *)b); }

// ---- Label ---------------------------------------------------------------------------------

uint64_t scene_label_key(struct scene_label self) {
    return self.node;
}
struct u32_u32_pair scene_label_text(struct scene_label self) {
    return (struct u32_u32_pair){self.label_offset, self.label_count};
}
void scene_label_set_text(struct scene_label *self, struct u32_u32_pair at) {
    self->label_offset = at.first;
    self->label_count = at.second;
}
struct scene_label_list scene_label_rows(const struct scene_revision *r) {
    return r->labels;
}
struct scene_label_list *scene_label_rows_mut(struct scene_revision *r) {
    return &r->labels;
}
struct u64_scene_label_slice_pair_map scene_label_of(const struct scene_sides *s) {
    return s->labels;
}
struct u64_scene_label_slice_pair_map *scene_label_of_mut(struct scene_sides *s) {
    return &s->labels;
}
bool scene_label_validate(struct scene_label self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool scene_label_validate_text(struct scene_label self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_label_same(const void *a, const void *b) { return scene_label_equal(*(const struct scene_label *)a, *(const struct scene_label *)b); }

// ---- Authored ------------------------------------------------------------------------------

uint64_t scene_authored_key(struct scene_authored self) {
    return self.node;
}
void scene_authored_set_text(struct scene_authored *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_authored_list scene_authored_rows(const struct scene_revision *r) {
    return r->roles;
}
struct scene_authored_list *scene_authored_rows_mut(struct scene_revision *r) {
    return &r->roles;
}
struct u64_scene_authored_slice_pair_map scene_authored_of(const struct scene_sides *s) {
    return s->roles;
}
struct u64_scene_authored_slice_pair_map *scene_authored_of_mut(struct scene_sides *s) {
    return &s->roles;
}
bool scene_authored_validate(struct scene_authored self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scene_authored_same(const void *a, const void *b) { return scene_authored_equal(*(const struct scene_authored *)a, *(const struct scene_authored *)b); }

// ---- Font ----------------------------------------------------------------------------------

uint64_t scene_font_key(struct scene_font self) {
    return self.node;
}
void scene_font_set_text(struct scene_font *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_font_list scene_font_rows(const struct scene_revision *r) {
    return r->fonts;
}
struct scene_font_list *scene_font_rows_mut(struct scene_revision *r) {
    return &r->fonts;
}
struct u64_scene_font_slice_pair_map scene_font_of(const struct scene_sides *s) {
    return s->fonts;
}
struct u64_scene_font_slice_pair_map *scene_font_of_mut(struct scene_sides *s) {
    return &s->fonts;
}
bool scene_font_validate(struct scene_font self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scene_font_same(const void *a, const void *b) { return scene_font_equal(*(const struct scene_font *)a, *(const struct scene_font *)b); }

// ---- Slop ----------------------------------------------------------------------------------

uint64_t slop_key(struct slop self) {
    return self.node;
}
void slop_set_text(struct slop *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct slop_list slop_rows(const struct scene_revision *r) {
    return r->slops;
}
struct slop_list *slop_rows_mut(struct scene_revision *r) {
    return &r->slops;
}
struct u64_slop_slice_pair_map slop_of(const struct scene_sides *s) {
    return s->slops;
}
struct u64_slop_slice_pair_map *slop_of_mut(struct scene_sides *s) {
    return &s->slops;
}
bool slop_validate(struct slop self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool slop_same(const void *a, const void *b) { return slop_equal(*(const struct slop *)a, *(const struct slop *)b); }

// ---- Entry ---------------------------------------------------------------------------------

uint64_t scene_entry_key(const struct scene_entry *self) {
    return self->visit;
}
struct u32_u32_pair scene_entry_text(const struct scene_entry *self) {
    return (struct u32_u32_pair){self->url_offset, self->url_count};
}
void scene_entry_set_text(struct scene_entry *self, struct u32_u32_pair at) {
    self->url_offset = at.first;
    self->url_count = at.second;
}
struct scene_entry_list scene_entry_rows(const struct scene_revision *r) {
    return r->entries;
}
struct scene_entry_list *scene_entry_rows_mut(struct scene_revision *r) {
    return &r->entries;
}
struct u64_scene_entry_slice_pair_map scene_entry_of(const struct scene_sides *s) {
    return s->entries;
}
struct u64_scene_entry_slice_pair_map *scene_entry_of_mut(struct scene_sides *s) {
    return &s->entries;
}
bool scene_entry_validate_text(const struct scene_entry *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_entry_check(const void *row, struct slice *error) { return scene_entry_validate(row, error); }
static bool scene_entry_same(const void *a, const void *b) { return scene_entry_equal(a, b); }

// ---- Site ----------------------------------------------------------------------------------

uint64_t scene_site_key(struct scene_site self) {
    return self.node;
}
void scene_site_set_text(struct scene_site *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_site_list scene_site_rows(const struct scene_revision *r) {
    return r->sites;
}
struct scene_site_list *scene_site_rows_mut(struct scene_revision *r) {
    return &r->sites;
}
struct u64_scene_site_slice_pair_map scene_site_of(const struct scene_sides *s) {
    return s->sites;
}
struct u64_scene_site_slice_pair_map *scene_site_of_mut(struct scene_sides *s) {
    return &s->sites;
}
bool scene_site_validate(struct scene_site self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scene_site_same(const void *a, const void *b) { return scene_site_equal(*(const struct scene_site *)a, *(const struct scene_site *)b); }

// ---- Paint ---------------------------------------------------------------------------------

uint64_t scene_paint_key(const struct scene_paint *self) {
    return self->node;
}
void scene_paint_set_text(struct scene_paint *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_paint_list scene_paint_rows(const struct scene_revision *r) {
    return r->paints;
}
struct scene_paint_list *scene_paint_rows_mut(struct scene_revision *r) {
    return &r->paints;
}
struct u64_scene_paint_slice_pair_map scene_paint_of(const struct scene_sides *s) {
    return s->paints;
}
struct u64_scene_paint_slice_pair_map *scene_paint_of_mut(struct scene_sides *s) {
    return &s->paints;
}
bool scene_paint_validate(const struct scene_paint *self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scene_paint_same(const void *a, const void *b) { return scene_paint_equal(a, b); }

// ---- PaintOrder ----------------------------------------------------------------------------

uint64_t scene_paint_order_key(struct scene_paint_order self) {
    return self.node;
}
void scene_paint_order_set_text(struct scene_paint_order *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_paint_order_list scene_paint_order_rows(const struct scene_revision *r) {
    return r->stacking;
}
struct scene_paint_order_list *scene_paint_order_rows_mut(struct scene_revision *r) {
    return &r->stacking;
}
struct u64_scene_paint_order_slice_pair_map scene_paint_order_of(const struct scene_sides *s) {
    return s->stacking;
}
struct u64_scene_paint_order_slice_pair_map *scene_paint_order_of_mut(struct scene_sides *s) {
    return &s->stacking;
}
bool scene_paint_order_validate(struct scene_paint_order self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scene_paint_order_same(const void *a, const void *b) { return scene_paint_order_equal(*(const struct scene_paint_order *)a, *(const struct scene_paint_order *)b); }

// ---- TextColour ----------------------------------------------------------------------------

uint64_t text_colour_key(struct text_colour self) {
    return self.node;
}
void text_colour_set_text(struct text_colour *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct text_colour_list text_colour_rows(const struct scene_revision *r) {
    return r->colours;
}
struct text_colour_list *text_colour_rows_mut(struct scene_revision *r) {
    return &r->colours;
}
struct u64_text_colour_slice_pair_map text_colour_of(const struct scene_sides *s) {
    return s->colours;
}
struct u64_text_colour_slice_pair_map *text_colour_of_mut(struct scene_sides *s) {
    return &s->colours;
}
bool text_colour_validate(struct text_colour self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool text_colour_same(const void *a, const void *b) { return text_colour_equal(*(const struct text_colour *)a, *(const struct text_colour *)b); }

// ---- ClipRect ------------------------------------------------------------------------------

uint64_t clip_rect_key(struct clip_rect self) {
    return self.node;
}
void clip_rect_set_text(struct clip_rect *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct clip_rect_list clip_rect_rows(const struct scene_revision *r) {
    return r->clips;
}
struct clip_rect_list *clip_rect_rows_mut(struct scene_revision *r) {
    return &r->clips;
}
struct u64_clip_rect_slice_pair_map clip_rect_of(const struct scene_sides *s) {
    return s->clips;
}
struct u64_clip_rect_slice_pair_map *clip_rect_of_mut(struct scene_sides *s) {
    return &s->clips;
}
bool clip_rect_validate(struct clip_rect self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool clip_rect_same(const void *a, const void *b) { return clip_rect_equal(*(const struct clip_rect *)a, *(const struct clip_rect *)b); }

// ---- Heading -------------------------------------------------------------------------------

uint64_t heading_key(struct heading self) {
    return self.node;
}
void heading_set_text(struct heading *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct heading_list heading_rows(const struct scene_revision *r) {
    return r->headings;
}
struct heading_list *heading_rows_mut(struct scene_revision *r) {
    return &r->headings;
}
struct u64_heading_slice_pair_map heading_of(const struct scene_sides *s) {
    return s->headings;
}
struct u64_heading_slice_pair_map *heading_of_mut(struct scene_sides *s) {
    return &s->headings;
}
static bool heading_check(const void *row, struct slice *error) { return heading_validate(*(const struct heading *)row, error); }
static bool heading_same(const void *a, const void *b) { return heading_equal(*(const struct heading *)a, *(const struct heading *)b); }

// ---- TextStyle -----------------------------------------------------------------------------

uint64_t scene_text_style_key(const struct scene_text_style *self) {
    return self->node;
}
void scene_text_style_set_text(struct scene_text_style *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_text_style_list scene_text_style_rows(const struct scene_revision *r) {
    return r->typography;
}
struct scene_text_style_list *scene_text_style_rows_mut(struct scene_revision *r) {
    return &r->typography;
}
struct u64_scene_text_style_slice_pair_map scene_text_style_of(const struct scene_sides *s) {
    return s->typography;
}
struct u64_scene_text_style_slice_pair_map *scene_text_style_of_mut(struct scene_sides *s) {
    return &s->typography;
}
static bool scene_text_style_check(const void *row, struct slice *error) { return scene_text_style_validate(row, error); }
static bool scene_text_style_same(const void *a, const void *b) { return scene_text_style_equal(a, b); }

// ---- ImageSource ---------------------------------------------------------------------------

#if EXACT_CANVAS_IMAGES
uint64_t image_source_key(struct image_source self) {
    return self.node;
}
struct u32_u32_pair image_source_text(struct image_source self) {
    return (struct u32_u32_pair){self.source_offset, self.source_count};
}
void image_source_set_text(struct image_source *self, struct u32_u32_pair at) {
    self->source_offset = at.first;
    self->source_count = at.second;
}
struct image_source_list image_source_rows(const struct scene_revision *r) {
    return r->images;
}
struct image_source_list *image_source_rows_mut(struct scene_revision *r) {
    return &r->images;
}
struct u64_image_source_slice_pair_map image_source_of(const struct scene_sides *s) {
    return s->images;
}
struct u64_image_source_slice_pair_map *image_source_of_mut(struct scene_sides *s) {
    return &s->images;
}
bool image_source_validate_text(struct image_source self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool image_source_check(const void *row, struct slice *error) { return image_source_validate(*(const struct image_source *)row, error); }
static bool image_source_same(const void *a, const void *b) { return image_source_equal(*(const struct image_source *)a, *(const struct image_source *)b); }
#endif

// ---- ImageStyle ----------------------------------------------------------------------------

#if EXACT_CANVAS_IMAGES
uint64_t image_style_key(const struct image_style *self) {
    return self->node;
}
void image_style_set_text(struct image_style *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct image_style_list image_style_rows(const struct scene_revision *r) {
    return r->imagery;
}
struct image_style_list *image_style_rows_mut(struct scene_revision *r) {
    return &r->imagery;
}
struct u64_image_style_slice_pair_map image_style_of(const struct scene_sides *s) {
    return s->imagery;
}
struct u64_image_style_slice_pair_map *image_style_of_mut(struct scene_sides *s) {
    return &s->imagery;
}
static bool image_style_check(const void *row, struct slice *error) { return image_style_validate(row, error); }
static bool image_style_same(const void *a, const void *b) { return image_style_equal(a, b); }
#endif

// ---- FieldHints ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t field_hints_key(const struct field_hints *self) {
    return self->node;
}
struct u32_u32_pair field_hints_text(const struct field_hints *self) {
    return (struct u32_u32_pair){self->placeholder_offset, self->placeholder_count};
}
void field_hints_set_text(struct field_hints *self, struct u32_u32_pair at) {
    self->placeholder_offset = at.first;
    self->placeholder_count = at.second;
}
struct field_hints_list field_hints_rows(const struct scene_revision *r) {
    return r->fields;
}
struct field_hints_list *field_hints_rows_mut(struct scene_revision *r) {
    return &r->fields;
}
struct u64_field_hints_slice_pair_map field_hints_of(const struct scene_sides *s) {
    return s->fields;
}
struct u64_field_hints_slice_pair_map *field_hints_of_mut(struct scene_sides *s) {
    return &s->fields;
}
bool field_hints_validate_text(const struct field_hints *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool field_hints_check(const void *row, struct slice *error) { return field_hints_validate(row, error); }
static bool field_hints_same(const void *a, const void *b) { return field_hints_equal(a, b); }
#endif

// ---- Dialog --------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_dialog_key(const struct scene_dialog *self) {
    return self->node;
}
struct u32_u32_pair scene_dialog_text(const struct scene_dialog *self) {
    return (struct u32_u32_pair){self->title_or_detents_offset, self->title_or_detents_count};
}
void scene_dialog_set_text(struct scene_dialog *self, struct u32_u32_pair at) {
    self->title_or_detents_offset = at.first;
    self->title_or_detents_count = at.second;
}
struct scene_dialog_list scene_dialog_rows(const struct scene_revision *r) {
    return r->dialogs;
}
struct scene_dialog_list *scene_dialog_rows_mut(struct scene_revision *r) {
    return &r->dialogs;
}
struct u64_scene_dialog_slice_pair_map scene_dialog_of(const struct scene_sides *s) {
    return s->dialogs;
}
struct u64_scene_dialog_slice_pair_map *scene_dialog_of_mut(struct scene_sides *s) {
    return &s->dialogs;
}
bool scene_dialog_validate_text(const struct scene_dialog *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_dialog_check(const void *row, struct slice *error) { return scene_dialog_validate(row, error); }
static bool scene_dialog_same(const void *a, const void *b) { return scene_dialog_equal(a, b); }
#endif

// ---- DialogPart ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t dialog_part_key(struct dialog_part self) {
    return self.node;
}
void dialog_part_set_text(struct dialog_part *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct dialog_part_list dialog_part_rows(const struct scene_revision *r) {
    return r->dialogparts;
}
struct dialog_part_list *dialog_part_rows_mut(struct scene_revision *r) {
    return &r->dialogparts;
}
struct u64_dialog_part_slice_pair_map dialog_part_of(const struct scene_sides *s) {
    return s->dialogparts;
}
struct u64_dialog_part_slice_pair_map *dialog_part_of_mut(struct scene_sides *s) {
    return &s->dialogparts;
}
static bool dialog_part_check(const void *row, struct slice *error) { return dialog_part_validate(*(const struct dialog_part *)row, error); }
static bool dialog_part_same(const void *a, const void *b) { return dialog_part_equal(*(const struct dialog_part *)a, *(const struct dialog_part *)b); }
#endif

// ---- Invocation ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_invocation_key(struct scene_invocation self) {
    return self.node;
}
void scene_invocation_set_text(struct scene_invocation *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_invocation_list scene_invocation_rows(const struct scene_revision *r) {
    return r->invocations;
}
struct scene_invocation_list *scene_invocation_rows_mut(struct scene_revision *r) {
    return &r->invocations;
}
struct u64_scene_invocation_slice_pair_map scene_invocation_of(const struct scene_sides *s) {
    return s->invocations;
}
struct u64_scene_invocation_slice_pair_map *scene_invocation_of_mut(struct scene_sides *s) {
    return &s->invocations;
}
static bool scene_invocation_check(const void *row, struct slice *error) { return scene_invocation_validate(*(const struct scene_invocation *)row, error); }
static bool scene_invocation_same(const void *a, const void *b) { return scene_invocation_equal(*(const struct scene_invocation *)a, *(const struct scene_invocation *)b); }
#endif

// ---- Effect --------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_effect_key(struct scene_effect self) {
    return self.node;
}
void scene_effect_set_text(struct scene_effect *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_effect_list scene_effect_rows(const struct scene_revision *r) {
    return r->effects;
}
struct scene_effect_list *scene_effect_rows_mut(struct scene_revision *r) {
    return &r->effects;
}
struct u64_scene_effect_slice_pair_map scene_effect_of(const struct scene_sides *s) {
    return s->effects;
}
struct u64_scene_effect_slice_pair_map *scene_effect_of_mut(struct scene_sides *s) {
    return &s->effects;
}
static bool scene_effect_check(const void *row, struct slice *error) { return scene_effect_validate(*(const struct scene_effect *)row, error); }
static bool scene_effect_same(const void *a, const void *b) { return scene_effect_equal(*(const struct scene_effect *)a, *(const struct scene_effect *)b); }
#endif

// ---- SnapPort ------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t snap_port_key(struct snap_port self) {
    return self.node;
}
void snap_port_set_text(struct snap_port *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct snap_port_list snap_port_rows(const struct scene_revision *r) {
    return r->snapports;
}
struct snap_port_list *snap_port_rows_mut(struct scene_revision *r) {
    return &r->snapports;
}
struct u64_snap_port_slice_pair_map snap_port_of(const struct scene_sides *s) {
    return s->snapports;
}
struct u64_snap_port_slice_pair_map *snap_port_of_mut(struct scene_sides *s) {
    return &s->snapports;
}
static bool snap_port_check(const void *row, struct slice *error) { return snap_port_validate(*(const struct snap_port *)row, error); }
static bool snap_port_same(const void *a, const void *b) { return snap_port_equal(*(const struct snap_port *)a, *(const struct snap_port *)b); }
#endif

// ---- SnapArea ------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t snap_area_key(const struct snap_area *self) {
    return self->node;
}
void snap_area_set_text(struct snap_area *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct snap_area_list snap_area_rows(const struct scene_revision *r) {
    return r->snapareas;
}
struct snap_area_list *snap_area_rows_mut(struct scene_revision *r) {
    return &r->snapareas;
}
struct u64_snap_area_slice_pair_map snap_area_of(const struct scene_sides *s) {
    return s->snapareas;
}
struct u64_snap_area_slice_pair_map *snap_area_of_mut(struct scene_sides *s) {
    return &s->snapareas;
}
static bool snap_area_check(const void *row, struct slice *error) { return snap_area_validate(row, error); }
static bool snap_area_same(const void *a, const void *b) { return snap_area_equal(a, b); }
#endif

// ---- Href ----------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_href_key(struct scene_href self) {
    return self.node;
}
struct u32_u32_pair scene_href_text(struct scene_href self) {
    return (struct u32_u32_pair){self.destination_offset, self.destination_count};
}
void scene_href_set_text(struct scene_href *self, struct u32_u32_pair at) {
    self->destination_offset = at.first;
    self->destination_count = at.second;
}
struct scene_href_list scene_href_rows(const struct scene_revision *r) {
    return r->hrefs;
}
struct scene_href_list *scene_href_rows_mut(struct scene_revision *r) {
    return &r->hrefs;
}
struct u64_scene_href_slice_pair_map scene_href_of(const struct scene_sides *s) {
    return s->hrefs;
}
struct u64_scene_href_slice_pair_map *scene_href_of_mut(struct scene_sides *s) {
    return &s->hrefs;
}
bool scene_href_validate_text(struct scene_href self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_href_check(const void *row, struct slice *error) { return scene_href_validate(*(const struct scene_href *)row, error); }
static bool scene_href_same(const void *a, const void *b) { return scene_href_equal(*(const struct scene_href *)a, *(const struct scene_href *)b); }
#endif

// ---- Gesture -------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t gesture_key(const struct gesture *self) {
    return self->node;
}
struct u32_u32_pair gesture_text(const struct gesture *self) {
    return (struct u32_u32_pair){self->spec_offset, self->spec_count};
}
void gesture_set_text(struct gesture *self, struct u32_u32_pair at) {
    self->spec_offset = at.first;
    self->spec_count = at.second;
}
struct gesture_list gesture_rows(const struct scene_revision *r) {
    return r->gestures;
}
struct gesture_list *gesture_rows_mut(struct scene_revision *r) {
    return &r->gestures;
}
struct u64_gesture_slice_pair_map gesture_of(const struct scene_sides *s) {
    return s->gestures;
}
struct u64_gesture_slice_pair_map *gesture_of_mut(struct scene_sides *s) {
    return &s->gestures;
}
bool gesture_validate(const struct gesture *self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool gesture_validate_text(const struct gesture *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool gesture_same(const void *a, const void *b) { return gesture_equal(a, b); }
#endif

// ---- Reorder -------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t reorder_key(const struct reorder *self) {
    return self->node;
}
struct u32_u32_pair reorder_text(const struct reorder *self) {
    return (struct u32_u32_pair){self->text_offset, self->text_count};
}
void reorder_set_text(struct reorder *self, struct u32_u32_pair at) {
    self->text_offset = at.first;
    self->text_count = at.second;
}
struct reorder_list reorder_rows(const struct scene_revision *r) {
    return r->reorders;
}
struct reorder_list *reorder_rows_mut(struct scene_revision *r) {
    return &r->reorders;
}
struct u64_reorder_slice_pair_map reorder_of(const struct scene_sides *s) {
    return s->reorders;
}
struct u64_reorder_slice_pair_map *reorder_of_mut(struct scene_sides *s) {
    return &s->reorders;
}
bool reorder_validate_text(const struct reorder *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool reorder_check(const void *row, struct slice *error) { return reorder_validate(row, error); }
static bool reorder_same(const void *a, const void *b) { return reorder_equal(a, b); }
#endif

// ---- Chrome --------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t chrome_key(const struct chrome *self) {
    return self->node;
}
struct u32_u32_pair chrome_text(const struct chrome *self) {
    return (struct u32_u32_pair){self->title_offset, self->title_count};
}
void chrome_set_text(struct chrome *self, struct u32_u32_pair at) {
    self->title_offset = at.first;
    self->title_count = at.second;
}
struct chrome_list chrome_rows(const struct scene_revision *r) {
    return r->chrome;
}
struct chrome_list *chrome_rows_mut(struct scene_revision *r) {
    return &r->chrome;
}
struct u64_chrome_slice_pair_map chrome_of(const struct scene_sides *s) {
    return s->chrome;
}
struct u64_chrome_slice_pair_map *chrome_of_mut(struct scene_sides *s) {
    return &s->chrome;
}
bool chrome_validate_text(const struct chrome *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool chrome_check(const void *row, struct slice *error) { return chrome_validate(row, error); }
static bool chrome_same(const void *a, const void *b) { return chrome_equal(a, b); }
#endif

// ---- ChromeItem ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t chrome_item_key(struct chrome_item self) {
    return self.node;
}
struct u32_u32_pair chrome_item_text(struct chrome_item self) {
    return (struct u32_u32_pair){self.spec_offset, self.spec_count};
}
void chrome_item_set_text(struct chrome_item *self, struct u32_u32_pair at) {
    self->spec_offset = at.first;
    self->spec_count = at.second;
}
struct chrome_item_list chrome_item_rows(const struct scene_revision *r) {
    return r->chrome_items;
}
struct chrome_item_list *chrome_item_rows_mut(struct scene_revision *r) {
    return &r->chrome_items;
}
struct u64_chrome_item_slice_pair_map chrome_item_of(const struct scene_sides *s) {
    return s->chrome_items;
}
struct u64_chrome_item_slice_pair_map *chrome_item_of_mut(struct scene_sides *s) {
    return &s->chrome_items;
}
bool chrome_item_validate(struct chrome_item self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool chrome_item_validate_text(struct chrome_item self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool chrome_item_same(const void *a, const void *b) { return chrome_item_equal(*(const struct chrome_item *)a, *(const struct chrome_item *)b); }
#endif

// ---- ViewportFit ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t viewport_fit_key(struct viewport_fit self) {
    return self.node;
}
void viewport_fit_set_text(struct viewport_fit *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct viewport_fit_list viewport_fit_rows(const struct scene_revision *r) {
    return r->viewports;
}
struct viewport_fit_list *viewport_fit_rows_mut(struct scene_revision *r) {
    return &r->viewports;
}
struct u64_viewport_fit_slice_pair_map viewport_fit_of(const struct scene_sides *s) {
    return s->viewports;
}
struct u64_viewport_fit_slice_pair_map *viewport_fit_of_mut(struct scene_sides *s) {
    return &s->viewports;
}
static bool viewport_fit_check(const void *row, struct slice *error) { return viewport_fit_validate(*(const struct viewport_fit *)row, error); }
static bool viewport_fit_same(const void *a, const void *b) { return viewport_fit_equal(*(const struct viewport_fit *)a, *(const struct viewport_fit *)b); }
#endif

// ---- Covered -------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_covered_key(struct scene_covered self) {
    return self.node;
}
void scene_covered_set_text(struct scene_covered *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_covered_list scene_covered_rows(const struct scene_revision *r) {
    return r->covered;
}
struct scene_covered_list *scene_covered_rows_mut(struct scene_revision *r) {
    return &r->covered;
}
struct u64_scene_covered_slice_pair_map scene_covered_of(const struct scene_sides *s) {
    return s->covered;
}
struct u64_scene_covered_slice_pair_map *scene_covered_of_mut(struct scene_sides *s) {
    return &s->covered;
}
static bool scene_covered_check(const void *row, struct slice *error) { return scene_covered_validate(*(const struct scene_covered *)row, error); }
static bool scene_covered_same(const void *a, const void *b) { return scene_covered_equal(*(const struct scene_covered *)a, *(const struct scene_covered *)b); }
#endif

// ---- VideoMedia ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t video_media_key(struct video_media self) {
    return self.node;
}
struct u32_u32_pair video_media_text(struct video_media self) {
    return (struct u32_u32_pair){self.src_offset, self.src_count};
}
void video_media_set_text(struct video_media *self, struct u32_u32_pair at) {
    self->src_offset = at.first;
    self->src_count = at.second;
}
struct video_media_list video_media_rows(const struct scene_revision *r) {
    return r->videos;
}
struct video_media_list *video_media_rows_mut(struct scene_revision *r) {
    return &r->videos;
}
struct u64_video_media_slice_pair_map video_media_of(const struct scene_sides *s) {
    return s->videos;
}
struct u64_video_media_slice_pair_map *video_media_of_mut(struct scene_sides *s) {
    return &s->videos;
}
bool video_media_validate_text(struct video_media self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool video_media_check(const void *row, struct slice *error) { return video_media_validate(*(const struct video_media *)row, error); }
static bool video_media_same(const void *a, const void *b) { return video_media_equal(*(const struct video_media *)a, *(const struct video_media *)b); }
#endif

// ---- NativeViewData ------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t native_view_data_key(struct native_view_data self) {
    return self.node;
}
struct u32_u32_pair native_view_data_text(struct native_view_data self) {
    return (struct u32_u32_pair){self.payload_offset, self.payload_count};
}
void native_view_data_set_text(struct native_view_data *self, struct u32_u32_pair at) {
    self->payload_offset = at.first;
    self->payload_count = at.second;
}
struct native_view_data_list native_view_data_rows(const struct scene_revision *r) {
    return r->native_views;
}
struct native_view_data_list *native_view_data_rows_mut(struct scene_revision *r) {
    return &r->native_views;
}
struct u64_native_view_data_slice_pair_map native_view_data_of(const struct scene_sides *s) {
    return s->native_views;
}
struct u64_native_view_data_slice_pair_map *native_view_data_of_mut(struct scene_sides *s) {
    return &s->native_views;
}
bool native_view_data_validate(struct native_view_data self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool native_view_data_validate_text(struct native_view_data self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool native_view_data_same(const void *a, const void *b) { return native_view_data_equal(*(const struct native_view_data *)a, *(const struct native_view_data *)b); }
#endif

// ---- Material ------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_material_key(const struct scene_material *self) {
    return self->node;
}
void scene_material_set_text(struct scene_material *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_material_list scene_material_rows(const struct scene_revision *r) {
    return r->materials;
}
struct scene_material_list *scene_material_rows_mut(struct scene_revision *r) {
    return &r->materials;
}
struct u64_scene_material_slice_pair_map scene_material_of(const struct scene_sides *s) {
    return s->materials;
}
struct u64_scene_material_slice_pair_map *scene_material_of_mut(struct scene_sides *s) {
    return &s->materials;
}
static bool scene_material_check(const void *row, struct slice *error) { return scene_material_validate(row, error); }
static bool scene_material_same(const void *a, const void *b) { return scene_material_equal(a, b); }
#endif

// ---- TabBar --------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t tab_bar_key(struct tab_bar self) {
    return self.node;
}
void tab_bar_set_text(struct tab_bar *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct tab_bar_list tab_bar_rows(const struct scene_revision *r) {
    return r->tab_bars;
}
struct tab_bar_list *tab_bar_rows_mut(struct scene_revision *r) {
    return &r->tab_bars;
}
struct u64_tab_bar_slice_pair_map tab_bar_of(const struct scene_sides *s) {
    return s->tab_bars;
}
struct u64_tab_bar_slice_pair_map *tab_bar_of_mut(struct scene_sides *s) {
    return &s->tab_bars;
}
static bool tab_bar_check(const void *row, struct slice *error) { return tab_bar_validate(*(const struct tab_bar *)row, error); }
static bool tab_bar_same(const void *a, const void *b) { return tab_bar_equal(*(const struct tab_bar *)a, *(const struct tab_bar *)b); }
#endif

// ---- TabBarAccessory -----------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t tab_bar_accessory_key(struct tab_bar_accessory self) {
    return self.node;
}
void tab_bar_accessory_set_text(struct tab_bar_accessory *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct tab_bar_accessory_list tab_bar_accessory_rows(const struct scene_revision *r) {
    return r->tab_bar_accessories;
}
struct tab_bar_accessory_list *tab_bar_accessory_rows_mut(struct scene_revision *r) {
    return &r->tab_bar_accessories;
}
struct u64_tab_bar_accessory_slice_pair_map tab_bar_accessory_of(const struct scene_sides *s) {
    return s->tab_bar_accessories;
}
struct u64_tab_bar_accessory_slice_pair_map *tab_bar_accessory_of_mut(struct scene_sides *s) {
    return &s->tab_bar_accessories;
}
bool tab_bar_accessory_validate(struct tab_bar_accessory self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool tab_bar_accessory_same(const void *a, const void *b) { return tab_bar_accessory_equal(*(const struct tab_bar_accessory *)a, *(const struct tab_bar_accessory *)b); }
#endif

// ---- TabBarItem ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t tab_bar_item_key(struct tab_bar_item self) {
    return self.node;
}
struct u32_u32_pair tab_bar_item_text(struct tab_bar_item self) {
    return (struct u32_u32_pair){self.spec_offset, self.spec_count};
}
void tab_bar_item_set_text(struct tab_bar_item *self, struct u32_u32_pair at) {
    self->spec_offset = at.first;
    self->spec_count = at.second;
}
struct tab_bar_item_list tab_bar_item_rows(const struct scene_revision *r) {
    return r->tab_bar_items;
}
struct tab_bar_item_list *tab_bar_item_rows_mut(struct scene_revision *r) {
    return &r->tab_bar_items;
}
struct u64_tab_bar_item_slice_pair_map tab_bar_item_of(const struct scene_sides *s) {
    return s->tab_bar_items;
}
struct u64_tab_bar_item_slice_pair_map *tab_bar_item_of_mut(struct scene_sides *s) {
    return &s->tab_bar_items;
}
bool tab_bar_item_validate(struct tab_bar_item self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool tab_bar_item_validate_text(struct tab_bar_item self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool tab_bar_item_same(const void *a, const void *b) { return tab_bar_item_equal(*(const struct tab_bar_item *)a, *(const struct tab_bar_item *)b); }
#endif

// ---- BoxShadow -----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_box_shadow_key(struct scene_box_shadow self) {
    return self.node;
}
struct u32_u32_pair scene_box_shadow_text(struct scene_box_shadow self) {
    return (struct u32_u32_pair){self.wire_offset, self.wire_count};
}
void scene_box_shadow_set_text(struct scene_box_shadow *self, struct u32_u32_pair at) {
    self->wire_offset = at.first;
    self->wire_count = at.second;
}
struct scene_box_shadow_list scene_box_shadow_rows(const struct scene_revision *r) {
    return r->shadows;
}
struct scene_box_shadow_list *scene_box_shadow_rows_mut(struct scene_revision *r) {
    return &r->shadows;
}
struct u64_scene_box_shadow_slice_pair_map scene_box_shadow_of(const struct scene_sides *s) {
    return s->shadows;
}
struct u64_scene_box_shadow_slice_pair_map *scene_box_shadow_of_mut(struct scene_sides *s) {
    return &s->shadows;
}
bool scene_box_shadow_validate(struct scene_box_shadow self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool scene_box_shadow_validate_text(struct scene_box_shadow self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_box_shadow_same(const void *a, const void *b) { return scene_box_shadow_equal(*(const struct scene_box_shadow *)a, *(const struct scene_box_shadow *)b); }
#endif

// ---- Transform -----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t transform_key(const struct transform *self) {
    return self->node;
}
void transform_set_text(struct transform *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct transform_list_items transform_rows(const struct scene_revision *r) {
    return r->transforms;
}
struct transform_list_items *transform_rows_mut(struct scene_revision *r) {
    return &r->transforms;
}
struct u64_transform_slice_pair_map transform_of(const struct scene_sides *s) {
    return s->transforms;
}
struct u64_transform_slice_pair_map *transform_of_mut(struct scene_sides *s) {
    return &s->transforms;
}
bool transform_validate(const struct transform *self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool transform_same(const void *a, const void *b) { return transform_equal(a, b); }
#endif

// ---- MenuCommand ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t menu_command_key(struct menu_command self) {
    return self.node;
}
struct u32_u32_pair menu_command_text(struct menu_command self) {
    return (struct u32_u32_pair){self.spec_offset, self.spec_count};
}
void menu_command_set_text(struct menu_command *self, struct u32_u32_pair at) {
    self->spec_offset = at.first;
    self->spec_count = at.second;
}
struct menu_command_list menu_command_rows(const struct scene_revision *r) {
    return r->menu_commands;
}
struct menu_command_list *menu_command_rows_mut(struct scene_revision *r) {
    return &r->menu_commands;
}
struct u64_menu_command_slice_pair_map menu_command_of(const struct scene_sides *s) {
    return s->menu_commands;
}
struct u64_menu_command_slice_pair_map *menu_command_of_mut(struct scene_sides *s) {
    return &s->menu_commands;
}
bool menu_command_validate(struct menu_command self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool menu_command_validate_text(struct menu_command self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool menu_command_same(const void *a, const void *b) { return menu_command_equal(*(const struct menu_command *)a, *(const struct menu_command *)b); }
#endif

// ---- FormControl ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t form_control_key(struct form_control self) {
    return self.node;
}
void form_control_set_text(struct form_control *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct form_control_list form_control_rows(const struct scene_revision *r) {
    return r->form_controls;
}
struct form_control_list *form_control_rows_mut(struct scene_revision *r) {
    return &r->form_controls;
}
struct u64_form_control_slice_pair_map form_control_of(const struct scene_sides *s) {
    return s->form_controls;
}
struct u64_form_control_slice_pair_map *form_control_of_mut(struct scene_sides *s) {
    return &s->form_controls;
}
bool form_control_validate(struct form_control self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool form_control_same(const void *a, const void *b) { return form_control_equal(*(const struct form_control *)a, *(const struct form_control *)b); }
#endif

// ---- Shortcut ------------------------------------------------------------------------------

#if EXACT_NATIVE || EXACT_SHORTCUTS
uint64_t shortcut_key(struct shortcut self) {
    return self.node;
}
struct u32_u32_pair shortcut_text(struct shortcut self) {
    return (struct u32_u32_pair){self.chords_offset, self.chords_count};
}
void shortcut_set_text(struct shortcut *self, struct u32_u32_pair at) {
    self->chords_offset = at.first;
    self->chords_count = at.second;
}
struct shortcut_list shortcut_rows(const struct scene_revision *r) {
    return r->shortcuts;
}
struct shortcut_list *shortcut_rows_mut(struct scene_revision *r) {
    return &r->shortcuts;
}
struct u64_shortcut_slice_pair_map shortcut_of(const struct scene_sides *s) {
    return s->shortcuts;
}
struct u64_shortcut_slice_pair_map *shortcut_of_mut(struct scene_sides *s) {
    return &s->shortcuts;
}
bool shortcut_validate(struct shortcut self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool shortcut_validate_text(struct shortcut self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool shortcut_same(const void *a, const void *b) { return shortcut_equal(*(const struct shortcut *)a, *(const struct shortcut *)b); }
#endif

// ---- ContextMenu ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t context_menu_key(struct context_menu self) {
    return self.node;
}
void context_menu_set_text(struct context_menu *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct context_menu_list context_menu_rows(const struct scene_revision *r) {
    return r->context_menus;
}
struct context_menu_list *context_menu_rows_mut(struct scene_revision *r) {
    return &r->context_menus;
}
struct u64_context_menu_slice_pair_map context_menu_of(const struct scene_sides *s) {
    return s->context_menus;
}
struct u64_context_menu_slice_pair_map *context_menu_of_mut(struct scene_sides *s) {
    return &s->context_menus;
}
static bool context_menu_check(const void *row, struct slice *error) { return context_menu_validate(*(const struct context_menu *)row, error); }
static bool context_menu_same(const void *a, const void *b) { return context_menu_equal(*(const struct context_menu *)a, *(const struct context_menu *)b); }
#endif

// ---- DocumentTitle -------------------------------------------------------------------------

#if EXACT_SCENE_ADMISSION
uint64_t document_title_key(struct document_title self) {
    return self.node;
}
struct u32_u32_pair document_title_text(struct document_title self) {
    return (struct u32_u32_pair){self.title_offset, self.title_count};
}
void document_title_set_text(struct document_title *self, struct u32_u32_pair at) {
    self->title_offset = at.first;
    self->title_count = at.second;
}
struct document_title_list document_title_rows(const struct scene_revision *r) {
    return r->titles;
}
struct document_title_list *document_title_rows_mut(struct scene_revision *r) {
    return &r->titles;
}
struct u64_document_title_slice_pair_map document_title_of(const struct scene_sides *s) {
    return s->titles;
}
struct u64_document_title_slice_pair_map *document_title_of_mut(struct scene_sides *s) {
    return &s->titles;
}
bool document_title_validate(struct document_title self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool document_title_validate_text(struct document_title self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool document_title_same(const void *a, const void *b) { return document_title_equal(*(const struct document_title *)a, *(const struct document_title *)b); }
#endif

// ---- ColourScope ---------------------------------------------------------------------------

#if EXACT_SCENE_ADMISSION
uint64_t scene_colour_scope_key(struct scene_colour_scope self) {
    return self.node;
}
void scene_colour_scope_set_text(struct scene_colour_scope *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_colour_scope_list scene_colour_scope_rows(const struct scene_revision *r) {
    return r->scopes;
}
struct scene_colour_scope_list *scene_colour_scope_rows_mut(struct scene_revision *r) {
    return &r->scopes;
}
struct u64_scene_colour_scope_slice_pair_map scene_colour_scope_of(const struct scene_sides *s) {
    return s->scopes;
}
struct u64_scene_colour_scope_slice_pair_map *scene_colour_scope_of_mut(struct scene_sides *s) {
    return &s->scopes;
}
static bool scene_colour_scope_check(const void *row, struct slice *error) { return scene_colour_scope_validate(*(const struct scene_colour_scope *)row, error); }
static bool scene_colour_scope_same(const void *a, const void *b) { return scene_colour_scope_equal(*(const struct scene_colour_scope *)a, *(const struct scene_colour_scope *)b); }
#endif

// ---- VectorPaint ---------------------------------------------------------------------------

#if EXACT_VECTORS
uint64_t vector_paint_key(const struct vector_paint *self) {
    return self->node;
}
struct u32_u32_pair vector_paint_text(const struct vector_paint *self) {
    return (struct u32_u32_pair){self->path_offset, self->path_count};
}
void vector_paint_set_text(struct vector_paint *self, struct u32_u32_pair at) {
    self->path_offset = at.first;
    self->path_count = at.second;
}
struct vector_paint_list vector_paint_rows(const struct scene_revision *r) {
    return r->vectors;
}
struct vector_paint_list *vector_paint_rows_mut(struct scene_revision *r) {
    return &r->vectors;
}
struct u64_vector_paint_slice_pair_map vector_paint_of(const struct scene_sides *s) {
    return s->vectors;
}
struct u64_vector_paint_slice_pair_map *vector_paint_of_mut(struct scene_sides *s) {
    return &s->vectors;
}
bool vector_paint_validate(const struct vector_paint *self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool vector_paint_validate_text(const struct vector_paint *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool vector_paint_same(const void *a, const void *b) { return vector_paint_equal(a, b); }
#endif

// ---- ScrollExtent --------------------------------------------------------------------------

uint64_t scroll_extent_key(struct scroll_extent self) {
    return self.node;
}
void scroll_extent_set_text(struct scroll_extent *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scroll_extent_list scroll_extent_rows(const struct scene_revision *r) {
    return r->scroll_extents;
}
struct scroll_extent_list *scroll_extent_rows_mut(struct scene_revision *r) {
    return &r->scroll_extents;
}
struct u64_scroll_extent_slice_pair_map scroll_extent_of(const struct scene_sides *s) {
    return s->scroll_extents;
}
struct u64_scroll_extent_slice_pair_map *scroll_extent_of_mut(struct scene_sides *s) {
    return &s->scroll_extents;
}
static bool scroll_extent_check(const void *row, struct slice *error) { return scroll_extent_validate(*(const struct scroll_extent *)row, error); }
static bool scroll_extent_same(const void *a, const void *b) { return scroll_extent_equal(*(const struct scroll_extent *)a, *(const struct scroll_extent *)b); }

// ---- GlyphLines ----------------------------------------------------------------------------

#if EXACT_TIER2_TEXT
uint64_t glyph_lines_key(struct glyph_lines self) {
    return self.node;
}
struct u32_u32_pair glyph_lines_text(struct glyph_lines self) {
    return (struct u32_u32_pair){self.wire_offset, self.wire_count};
}
void glyph_lines_set_text(struct glyph_lines *self, struct u32_u32_pair at) {
    self->wire_offset = at.first;
    self->wire_count = at.second;
}
struct glyph_lines_list glyph_lines_rows(const struct scene_revision *r) {
    return r->glyph_lines;
}
struct glyph_lines_list *glyph_lines_rows_mut(struct scene_revision *r) {
    return &r->glyph_lines;
}
struct u64_glyph_lines_slice_pair_map glyph_lines_of(const struct scene_sides *s) {
    return s->glyph_lines;
}
struct u64_glyph_lines_slice_pair_map *glyph_lines_of_mut(struct scene_sides *s) {
    return &s->glyph_lines;
}
bool glyph_lines_validate(struct glyph_lines self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool glyph_lines_validate_text(struct glyph_lines self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool glyph_lines_same(const void *a, const void *b) { return glyph_lines_equal(*(const struct glyph_lines *)a, *(const struct glyph_lines *)b); }
#endif

// ---- FieldInsets ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t field_insets_key(struct field_insets self) {
    return self.node;
}
void field_insets_set_text(struct field_insets *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct field_insets_list field_insets_rows(const struct scene_revision *r) {
    return r->field_insets;
}
struct field_insets_list *field_insets_rows_mut(struct scene_revision *r) {
    return &r->field_insets;
}
struct u64_field_insets_slice_pair_map field_insets_of(const struct scene_sides *s) {
    return s->field_insets;
}
struct u64_field_insets_slice_pair_map *field_insets_of_mut(struct scene_sides *s) {
    return &s->field_insets;
}
bool field_insets_validate(struct field_insets self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool field_insets_same(const void *a, const void *b) { return field_insets_equal(*(const struct field_insets *)a, *(const struct field_insets *)b); }
#endif

// ---- WebViewSource -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t web_view_source_key(struct web_view_source self) {
    return self.node;
}
struct u32_u32_pair web_view_source_text(struct web_view_source self) {
    return (struct u32_u32_pair){self.src_offset, self.src_count};
}
void web_view_source_set_text(struct web_view_source *self, struct u32_u32_pair at) {
    self->src_offset = at.first;
    self->src_count = at.second;
}
struct web_view_source_list web_view_source_rows(const struct scene_revision *r) {
    return r->webview_sources;
}
struct web_view_source_list *web_view_source_rows_mut(struct scene_revision *r) {
    return &r->webview_sources;
}
struct u64_web_view_source_slice_pair_map web_view_source_of(const struct scene_sides *s) {
    return s->webview_sources;
}
struct u64_web_view_source_slice_pair_map *web_view_source_of_mut(struct scene_sides *s) {
    return &s->webview_sources;
}
bool web_view_source_validate(struct web_view_source self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool web_view_source_validate_text(struct web_view_source self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool web_view_source_same(const void *a, const void *b) { return web_view_source_equal(*(const struct web_view_source *)a, *(const struct web_view_source *)b); }
#endif

// ---- AdvisoryTitle -------------------------------------------------------------------------

#if EXACT_NATIVE || EXACT_ADVISORY
uint64_t advisory_title_key(struct advisory_title self) {
    return self.node;
}
struct u32_u32_pair advisory_title_text(struct advisory_title self) {
    return (struct u32_u32_pair){self.text_offset, self.text_count};
}
void advisory_title_set_text(struct advisory_title *self, struct u32_u32_pair at) {
    self->text_offset = at.first;
    self->text_count = at.second;
}
struct advisory_title_list advisory_title_rows(const struct scene_revision *r) {
    return r->advisory_titles;
}
struct advisory_title_list *advisory_title_rows_mut(struct scene_revision *r) {
    return &r->advisory_titles;
}
struct u64_advisory_title_slice_pair_map advisory_title_of(const struct scene_sides *s) {
    return s->advisory_titles;
}
struct u64_advisory_title_slice_pair_map *advisory_title_of_mut(struct scene_sides *s) {
    return &s->advisory_titles;
}
bool advisory_title_validate(struct advisory_title self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool advisory_title_validate_text(struct advisory_title self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool advisory_title_same(const void *a, const void *b) { return advisory_title_equal(*(const struct advisory_title *)a, *(const struct advisory_title *)b); }
#endif

// ---- PointerTarget -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t pointer_target_key(const struct pointer_target *self) {
    return self->node;
}
struct u32_u32_pair pointer_target_text(const struct pointer_target *self) {
    return (struct u32_u32_pair){self->text_offset, self->text_count};
}
void pointer_target_set_text(struct pointer_target *self, struct u32_u32_pair at) {
    self->text_offset = at.first;
    self->text_count = at.second;
}
struct pointer_target_list pointer_target_rows(const struct scene_revision *r) {
    return r->pointer_targets;
}
struct pointer_target_list *pointer_target_rows_mut(struct scene_revision *r) {
    return &r->pointer_targets;
}
struct u64_pointer_target_slice_pair_map pointer_target_of(const struct scene_sides *s) {
    return s->pointer_targets;
}
struct u64_pointer_target_slice_pair_map *pointer_target_of_mut(struct scene_sides *s) {
    return &s->pointer_targets;
}
bool pointer_target_validate_text(const struct pointer_target *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool pointer_target_check(const void *row, struct slice *error) { return pointer_target_validate(row, error); }
static bool pointer_target_same(const void *a, const void *b) { return pointer_target_equal(a, b); }
#endif

// ---- DragOffer -----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_drag_offer_key(const struct scene_drag_offer *self) {
    return self->node;
}
struct u32_u32_pair scene_drag_offer_text(const struct scene_drag_offer *self) {
    return (struct u32_u32_pair){self->payload_offset, self->payload_count};
}
void scene_drag_offer_set_text(struct scene_drag_offer *self, struct u32_u32_pair at) {
    self->payload_offset = at.first;
    self->payload_count = at.second;
}
struct scene_drag_offer_list scene_drag_offer_rows(const struct scene_revision *r) {
    return r->drag_offers;
}
struct scene_drag_offer_list *scene_drag_offer_rows_mut(struct scene_revision *r) {
    return &r->drag_offers;
}
struct u64_scene_drag_offer_slice_pair_map scene_drag_offer_of(const struct scene_sides *s) {
    return s->drag_offers;
}
struct u64_scene_drag_offer_slice_pair_map *scene_drag_offer_of_mut(struct scene_sides *s) {
    return &s->drag_offers;
}
bool scene_drag_offer_validate_text(const struct scene_drag_offer *self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_drag_offer_check(const void *row, struct slice *error) { return scene_drag_offer_validate(row, error); }
static bool scene_drag_offer_same(const void *a, const void *b) { return scene_drag_offer_equal(a, b); }
#endif

// ---- DropTarget ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t drop_target_key(struct drop_target self) {
    return self.node;
}
struct u32_u32_pair drop_target_text(struct drop_target self) {
    return (struct u32_u32_pair){self.payload_offset, self.payload_count};
}
void drop_target_set_text(struct drop_target *self, struct u32_u32_pair at) {
    self->payload_offset = at.first;
    self->payload_count = at.second;
}
struct drop_target_list drop_target_rows(const struct scene_revision *r) {
    return r->drop_targets;
}
struct drop_target_list *drop_target_rows_mut(struct scene_revision *r) {
    return &r->drop_targets;
}
struct u64_drop_target_slice_pair_map drop_target_of(const struct scene_sides *s) {
    return s->drop_targets;
}
struct u64_drop_target_slice_pair_map *drop_target_of_mut(struct scene_sides *s) {
    return &s->drop_targets;
}
bool drop_target_validate_text(struct drop_target self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool drop_target_check(const void *row, struct slice *error) { return drop_target_validate(*(const struct drop_target *)row, error); }
static bool drop_target_same(const void *a, const void *b) { return drop_target_equal(*(const struct drop_target *)a, *(const struct drop_target *)b); }
#endif

// ---- PressCue ------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t press_cue_key(struct press_cue self) {
    return self.node;
}
void press_cue_set_text(struct press_cue *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct press_cue_list press_cue_rows(const struct scene_revision *r) {
    return r->press_cues;
}
struct press_cue_list *press_cue_rows_mut(struct scene_revision *r) {
    return &r->press_cues;
}
struct u64_press_cue_slice_pair_map press_cue_of(const struct scene_sides *s) {
    return s->press_cues;
}
struct u64_press_cue_slice_pair_map *press_cue_of_mut(struct scene_sides *s) {
    return &s->press_cues;
}
static bool press_cue_check(const void *row, struct slice *error) { return press_cue_validate(*(const struct press_cue *)row, error); }
static bool press_cue_same(const void *a, const void *b) { return press_cue_equal(*(const struct press_cue *)a, *(const struct press_cue *)b); }
#endif

// ---- ForegroundBlur ------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t foreground_blur_key(struct foreground_blur self) {
    return self.node;
}
void foreground_blur_set_text(struct foreground_blur *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct foreground_blur_list foreground_blur_rows(const struct scene_revision *r) {
    return r->foreground_blurs;
}
struct foreground_blur_list *foreground_blur_rows_mut(struct scene_revision *r) {
    return &r->foreground_blurs;
}
struct u64_foreground_blur_slice_pair_map foreground_blur_of(const struct scene_sides *s) {
    return s->foreground_blurs;
}
struct u64_foreground_blur_slice_pair_map *foreground_blur_of_mut(struct scene_sides *s) {
    return &s->foreground_blurs;
}
bool foreground_blur_validate(struct foreground_blur self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool foreground_blur_same(const void *a, const void *b) { return foreground_blur_equal(*(const struct foreground_blur *)a, *(const struct foreground_blur *)b); }
#endif

// ---- ScrollEdge ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scroll_edge_key(struct scroll_edge self) {
    return self.node;
}
void scroll_edge_set_text(struct scroll_edge *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scroll_edge_list scroll_edge_rows(const struct scene_revision *r) {
    return r->scroll_edges;
}
struct scroll_edge_list *scroll_edge_rows_mut(struct scene_revision *r) {
    return &r->scroll_edges;
}
struct u64_scroll_edge_slice_pair_map scroll_edge_of(const struct scene_sides *s) {
    return s->scroll_edges;
}
struct u64_scroll_edge_slice_pair_map *scroll_edge_of_mut(struct scene_sides *s) {
    return &s->scroll_edges;
}
static bool scroll_edge_check(const void *row, struct slice *error) { return scroll_edge_validate(*(const struct scroll_edge *)row, error); }
static bool scroll_edge_same(const void *a, const void *b) { return scroll_edge_equal(*(const struct scroll_edge *)a, *(const struct scroll_edge *)b); }
#endif

// ---- Refresh -------------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_refresh_key(struct scene_refresh self) {
    return self.node;
}
void scene_refresh_set_text(struct scene_refresh *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_refresh_list scene_refresh_rows(const struct scene_revision *r) {
    return r->refreshes;
}
struct scene_refresh_list *scene_refresh_rows_mut(struct scene_revision *r) {
    return &r->refreshes;
}
struct u64_scene_refresh_slice_pair_map scene_refresh_of(const struct scene_sides *s) {
    return s->refreshes;
}
struct u64_scene_refresh_slice_pair_map *scene_refresh_of_mut(struct scene_sides *s) {
    return &s->refreshes;
}
static bool scene_refresh_check(const void *row, struct slice *error) { return scene_refresh_validate(*(const struct scene_refresh *)row, error); }
static bool scene_refresh_same(const void *a, const void *b) { return scene_refresh_equal(*(const struct scene_refresh *)a, *(const struct scene_refresh *)b); }
#endif

// ---- PressFeedback -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t press_feedback_key(struct press_feedback self) {
    return self.node;
}
void press_feedback_set_text(struct press_feedback *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct press_feedback_list press_feedback_rows(const struct scene_revision *r) {
    return r->press_feedback;
}
struct press_feedback_list *press_feedback_rows_mut(struct scene_revision *r) {
    return &r->press_feedback;
}
struct u64_press_feedback_slice_pair_map press_feedback_of(const struct scene_sides *s) {
    return s->press_feedback;
}
struct u64_press_feedback_slice_pair_map *press_feedback_of_mut(struct scene_sides *s) {
    return &s->press_feedback;
}
static bool press_feedback_check(const void *row, struct slice *error) { return press_feedback_validate(*(const struct press_feedback *)row, error); }
static bool press_feedback_same(const void *a, const void *b) { return press_feedback_equal(*(const struct press_feedback *)a, *(const struct press_feedback *)b); }
#endif

// ---- KeyframeAnim --------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t keyframe_anim_key(struct keyframe_anim self) {
    return self.node;
}
struct u32_u32_pair keyframe_anim_text(struct keyframe_anim self) {
    return (struct u32_u32_pair){self.wire_offset, self.wire_count};
}
void keyframe_anim_set_text(struct keyframe_anim *self, struct u32_u32_pair at) {
    self->wire_offset = at.first;
    self->wire_count = at.second;
}
struct keyframe_anim_list keyframe_anim_rows(const struct scene_revision *r) {
    return r->keyframe_anims;
}
struct keyframe_anim_list *keyframe_anim_rows_mut(struct scene_revision *r) {
    return &r->keyframe_anims;
}
struct u64_keyframe_anim_slice_pair_map keyframe_anim_of(const struct scene_sides *s) {
    return s->keyframe_anims;
}
struct u64_keyframe_anim_slice_pair_map *keyframe_anim_of_mut(struct scene_sides *s) {
    return &s->keyframe_anims;
}
static bool keyframe_anim_check(const void *row, struct slice *error) { return keyframe_anim_validate(*(const struct keyframe_anim *)row, error); }
static bool keyframe_anim_check_text(const void *row, struct slice text, struct slice *error) { return keyframe_anim_validate_text(*(const struct keyframe_anim *)row, text, error); }
static bool keyframe_anim_same(const void *a, const void *b) { return keyframe_anim_equal(*(const struct keyframe_anim *)a, *(const struct keyframe_anim *)b); }
#endif

// ---- LinearGradient ------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t linear_gradient_key(const struct linear_gradient *self) {
    return self->node;
}
void linear_gradient_set_text(struct linear_gradient *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct linear_gradient_list linear_gradient_rows(const struct scene_revision *r) {
    return r->gradients;
}
struct linear_gradient_list *linear_gradient_rows_mut(struct scene_revision *r) {
    return &r->gradients;
}
struct u64_linear_gradient_slice_pair_map linear_gradient_of(const struct scene_sides *s) {
    return s->gradients;
}
struct u64_linear_gradient_slice_pair_map *linear_gradient_of_mut(struct scene_sides *s) {
    return &s->gradients;
}
static bool linear_gradient_check(const void *row, struct slice *error) { return linear_gradient_validate(row, error); }
static bool linear_gradient_same(const void *a, const void *b) { return linear_gradient_equal(a, b); }
#endif

// ---- TextSelection -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t text_selection_key(struct text_selection self) {
    return self.node;
}
void text_selection_set_text(struct text_selection *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct text_selection_list text_selection_rows(const struct scene_revision *r) {
    return r->text_selections;
}
struct text_selection_list *text_selection_rows_mut(struct scene_revision *r) {
    return &r->text_selections;
}
struct u64_text_selection_slice_pair_map text_selection_of(const struct scene_sides *s) {
    return s->text_selections;
}
struct u64_text_selection_slice_pair_map *text_selection_of_mut(struct scene_sides *s) {
    return &s->text_selections;
}
static bool text_selection_check(const void *row, struct slice *error) { return text_selection_validate(*(const struct text_selection *)row, error); }
static bool text_selection_same(const void *a, const void *b) { return text_selection_equal(*(const struct text_selection *)a, *(const struct text_selection *)b); }
#endif

// ---- KeyboardHints -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t keyboard_hints_key(struct keyboard_hints self) {
    return self.node;
}
struct u32_u32_pair keyboard_hints_text(struct keyboard_hints self) {
    return (struct u32_u32_pair){};
}
void keyboard_hints_set_text(struct keyboard_hints *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct keyboard_hints_list keyboard_hints_rows(const struct scene_revision *r) {
    return r->keyboard_hints;
}
struct keyboard_hints_list *keyboard_hints_rows_mut(struct scene_revision *r) {
    return &r->keyboard_hints;
}
struct u64_keyboard_hints_slice_pair_map keyboard_hints_of(const struct scene_sides *s) {
    return s->keyboard_hints;
}
struct u64_keyboard_hints_slice_pair_map *keyboard_hints_of_mut(struct scene_sides *s) {
    return &s->keyboard_hints;
}
bool keyboard_hints_validate_text(struct keyboard_hints self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool keyboard_hints_check(const void *row, struct slice *error) { return keyboard_hints_validate(*(const struct keyboard_hints *)row, error); }
static bool keyboard_hints_same(const void *a, const void *b) { return keyboard_hints_equal(*(const struct keyboard_hints *)a, *(const struct keyboard_hints *)b); }
#endif

// ---- ScrollPlacement -----------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scroll_placement_key(struct scroll_placement self) {
    return self.node;
}
void scroll_placement_set_text(struct scroll_placement *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scroll_placement_list scroll_placement_rows(const struct scene_revision *r) {
    return r->scroll_placements;
}
struct scroll_placement_list *scroll_placement_rows_mut(struct scene_revision *r) {
    return &r->scroll_placements;
}
struct u64_scroll_placement_slice_pair_map scroll_placement_of(const struct scene_sides *s) {
    return s->scroll_placements;
}
struct u64_scroll_placement_slice_pair_map *scroll_placement_of_mut(struct scene_sides *s) {
    return &s->scroll_placements;
}
static bool scroll_placement_check(const void *row, struct slice *error) { return scroll_placement_validate(*(const struct scroll_placement *)row, error); }
static bool scroll_placement_same(const void *a, const void *b) { return scroll_placement_equal(*(const struct scroll_placement *)a, *(const struct scroll_placement *)b); }
#endif

// ---- BorderPattern -------------------------------------------------------------------------

uint64_t border_pattern_key(struct border_pattern self) {
    return self.node;
}
void border_pattern_set_text(struct border_pattern *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct border_pattern_list border_pattern_rows(const struct scene_revision *r) {
    return r->border_patterns;
}
struct border_pattern_list *border_pattern_rows_mut(struct scene_revision *r) {
    return &r->border_patterns;
}
struct u64_border_pattern_slice_pair_map border_pattern_of(const struct scene_sides *s) {
    return s->border_patterns;
}
struct u64_border_pattern_slice_pair_map *border_pattern_of_mut(struct scene_sides *s) {
    return &s->border_patterns;
}
static bool border_pattern_check(const void *row, struct slice *error) { return border_pattern_validate(*(const struct border_pattern *)row, error); }
static bool border_pattern_same(const void *a, const void *b) { return border_pattern_equal(*(const struct border_pattern *)a, *(const struct border_pattern *)b); }

// ---- SystemBars ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t system_bars_key(struct system_bars self) {
    return self.node;
}
void system_bars_set_text(struct system_bars *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct system_bars_list system_bars_rows(const struct scene_revision *r) {
    return r->system_bars;
}
struct system_bars_list *system_bars_rows_mut(struct scene_revision *r) {
    return &r->system_bars;
}
struct u64_system_bars_slice_pair_map system_bars_of(const struct scene_sides *s) {
    return s->system_bars;
}
struct u64_system_bars_slice_pair_map *system_bars_of_mut(struct scene_sides *s) {
    return &s->system_bars;
}
static bool system_bars_check(const void *row, struct slice *error) { return system_bars_validate(*(const struct system_bars *)row, error); }
static bool system_bars_same(const void *a, const void *b) { return system_bars_equal(*(const struct system_bars *)a, *(const struct system_bars *)b); }
#endif

// ---- ScrollPolicy --------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_scroll_policy_key(const struct scene_scroll_policy *self) {
    return self->node;
}
void scene_scroll_policy_set_text(struct scene_scroll_policy *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_scroll_policy_list scene_scroll_policy_rows(const struct scene_revision *r) {
    return r->scroll_policies;
}
struct scene_scroll_policy_list *scene_scroll_policy_rows_mut(struct scene_revision *r) {
    return &r->scroll_policies;
}
struct u64_scene_scroll_policy_slice_pair_map scene_scroll_policy_of(const struct scene_sides *s) {
    return s->scroll_policies;
}
struct u64_scene_scroll_policy_slice_pair_map *scene_scroll_policy_of_mut(struct scene_sides *s) {
    return &s->scroll_policies;
}
static bool scene_scroll_policy_check(const void *row, struct slice *error) { return scene_scroll_policy_validate(row, error); }
static bool scene_scroll_policy_same(const void *a, const void *b) { return scene_scroll_policy_equal(a, b); }
#endif

// ---- ViewMargins ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t view_margins_key(struct view_margins self) {
    return self.node;
}
void view_margins_set_text(struct view_margins *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct view_margins_list view_margins_rows(const struct scene_revision *r) {
    return r->view_margins;
}
struct view_margins_list *view_margins_rows_mut(struct scene_revision *r) {
    return &r->view_margins;
}
struct u64_view_margins_slice_pair_map view_margins_of(const struct scene_sides *s) {
    return s->view_margins;
}
struct u64_view_margins_slice_pair_map *view_margins_of_mut(struct scene_sides *s) {
    return &s->view_margins;
}
static bool view_margins_check(const void *row, struct slice *error) { return view_margins_validate(*(const struct view_margins *)row, error); }
static bool view_margins_same(const void *a, const void *b) { return view_margins_equal(*(const struct view_margins *)a, *(const struct view_margins *)b); }
#endif

// ---- ControllerMargins ---------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_controller_margins_key(struct scene_controller_margins self) {
    return self.node;
}
void scene_controller_margins_set_text(struct scene_controller_margins *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_controller_margins_list scene_controller_margins_rows(const struct scene_revision *r) {
    return r->controller_margins;
}
struct scene_controller_margins_list *scene_controller_margins_rows_mut(struct scene_revision *r) {
    return &r->controller_margins;
}
struct u64_scene_controller_margins_slice_pair_map scene_controller_margins_of(const struct scene_sides *s) {
    return s->controller_margins;
}
struct u64_scene_controller_margins_slice_pair_map *scene_controller_margins_of_mut(struct scene_sides *s) {
    return &s->controller_margins;
}
static bool scene_controller_margins_check(const void *row, struct slice *error) { return scene_controller_margins_validate(*(const struct scene_controller_margins *)row, error); }
static bool scene_controller_margins_same(const void *a, const void *b) { return scene_controller_margins_equal(*(const struct scene_controller_margins *)a, *(const struct scene_controller_margins *)b); }
#endif

// ---- ScrollPosition ------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t scene_scroll_position_key(struct scene_scroll_position self) {
    return self.node;
}
void scene_scroll_position_set_text(struct scene_scroll_position *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scene_scroll_position_list scene_scroll_position_rows(const struct scene_revision *r) {
    return r->scroll_positions;
}
struct scene_scroll_position_list *scene_scroll_position_rows_mut(struct scene_revision *r) {
    return &r->scroll_positions;
}
struct u64_scene_scroll_position_slice_pair_map scene_scroll_position_of(const struct scene_sides *s) {
    return s->scroll_positions;
}
struct u64_scene_scroll_position_slice_pair_map *scene_scroll_position_of_mut(struct scene_sides *s) {
    return &s->scroll_positions;
}
static bool scene_scroll_position_check(const void *row, struct slice *error) { return scene_scroll_position_validate(*(const struct scene_scroll_position *)row, error); }
static bool scene_scroll_position_same(const void *a, const void *b) { return scene_scroll_position_equal(*(const struct scene_scroll_position *)a, *(const struct scene_scroll_position *)b); }
#endif

// ---- MarkdownRuns --------------------------------------------------------------------------

#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
uint64_t scene_markdown_runs_key(struct scene_markdown_runs self) {
    return self.node;
}
struct u32_u32_pair scene_markdown_runs_text(struct scene_markdown_runs self) {
    return (struct u32_u32_pair){self.wire_offset, self.wire_count};
}
void scene_markdown_runs_set_text(struct scene_markdown_runs *self, struct u32_u32_pair at) {
    self->wire_offset = at.first;
    self->wire_count = at.second;
}
struct scene_markdown_runs_list scene_markdown_runs_rows(const struct scene_revision *r) {
    return r->markdown_runs;
}
struct scene_markdown_runs_list *scene_markdown_runs_rows_mut(struct scene_revision *r) {
    return &r->markdown_runs;
}
struct u64_scene_markdown_runs_slice_pair_map scene_markdown_runs_of(const struct scene_sides *s) {
    return s->markdown_runs;
}
struct u64_scene_markdown_runs_slice_pair_map *scene_markdown_runs_of_mut(struct scene_sides *s) {
    return &s->markdown_runs;
}
bool scene_markdown_runs_validate(struct scene_markdown_runs self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool scene_markdown_runs_validate_text(struct scene_markdown_runs self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_markdown_runs_same(const void *a, const void *b) { return scene_markdown_runs_equal(*(const struct scene_markdown_runs *)a, *(const struct scene_markdown_runs *)b); }
#endif

// ---- AudioPlayback -------------------------------------------------------------------------

#if EXACT_AUDIO
uint64_t audio_playback_key(struct audio_playback self) {
    return self.node;
}
void audio_playback_set_text(struct audio_playback *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct audio_playback_list audio_playback_rows(const struct scene_revision *r) {
    return r->audio_playback;
}
struct audio_playback_list *audio_playback_rows_mut(struct scene_revision *r) {
    return &r->audio_playback;
}
struct u64_audio_playback_slice_pair_map audio_playback_of(const struct scene_sides *s) {
    return s->audio_playback;
}
struct u64_audio_playback_slice_pair_map *audio_playback_of_mut(struct scene_sides *s) {
    return &s->audio_playback;
}
static bool audio_playback_check(const void *row, struct slice *error) { return audio_playback_validate(*(const struct audio_playback *)row, error); }
static bool audio_playback_same(const void *a, const void *b) { return audio_playback_equal(*(const struct audio_playback *)a, *(const struct audio_playback *)b); }
#endif

// ---- Hatch ---------------------------------------------------------------------------------

#if EXACT_HATCHES
uint64_t hatch_key(struct hatch self) {
    return self.node;
}
struct u32_u32_pair hatch_text(struct hatch self) {
    return (struct u32_u32_pair){self.payload_offset, self.payload_count};
}
void hatch_set_text(struct hatch *self, struct u32_u32_pair at) {
    self->payload_offset = at.first;
    self->payload_count = at.second;
}
struct hatch_list hatch_rows(const struct scene_revision *r) {
    return r->hatches;
}
struct hatch_list *hatch_rows_mut(struct scene_revision *r) {
    return &r->hatches;
}
struct u64_hatch_slice_pair_map hatch_of(const struct scene_sides *s) {
    return s->hatches;
}
struct u64_hatch_slice_pair_map *hatch_of_mut(struct scene_sides *s) {
    return &s->hatches;
}
bool hatch_validate(struct hatch self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool hatch_validate_text(struct hatch self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool hatch_same(const void *a, const void *b) { return hatch_equal(*(const struct hatch *)a, *(const struct hatch *)b); }
#endif

// ---- ParagraphLinks ------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t paragraph_links_key(struct paragraph_links self) {
    return self.node;
}
struct u32_u32_pair paragraph_links_text(struct paragraph_links self) {
    return (struct u32_u32_pair){self.links_offset, self.links_count};
}
void paragraph_links_set_text(struct paragraph_links *self, struct u32_u32_pair at) {
    self->links_offset = at.first;
    self->links_count = at.second;
}
struct paragraph_links_list paragraph_links_rows(const struct scene_revision *r) {
    return r->paragraph_links;
}
struct paragraph_links_list *paragraph_links_rows_mut(struct scene_revision *r) {
    return &r->paragraph_links;
}
struct u64_paragraph_links_slice_pair_map paragraph_links_of(const struct scene_sides *s) {
    return s->paragraph_links;
}
struct u64_paragraph_links_slice_pair_map *paragraph_links_of_mut(struct scene_sides *s) {
    return &s->paragraph_links;
}
bool paragraph_links_validate(struct paragraph_links self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool paragraph_links_validate_text(struct paragraph_links self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool paragraph_links_same(const void *a, const void *b) { return paragraph_links_equal(*(const struct paragraph_links *)a, *(const struct paragraph_links *)b); }
#endif

// ---- ButtonFace ----------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t button_face_key(const struct button_face *self) {
    return self->node;
}
void button_face_set_text(struct button_face *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct button_face_list button_face_rows(const struct scene_revision *r) {
    return r->button_faces;
}
struct button_face_list *button_face_rows_mut(struct scene_revision *r) {
    return &r->button_faces;
}
struct u64_button_face_slice_pair_map button_face_of(const struct scene_sides *s) {
    return s->button_faces;
}
struct u64_button_face_slice_pair_map *button_face_of_mut(struct scene_sides *s) {
    return &s->button_faces;
}
static bool button_face_check(const void *row, struct slice *error) { return button_face_validate(row, error); }
static bool button_face_same(const void *a, const void *b) { return button_face_equal(a, b); }
#endif

// ---- FieldDecorations ----------------------------------------------------------------------

#if EXACT_FIELD_DECORATIONS
uint64_t field_decorations_key(struct field_decorations self) {
    return self.node;
}
struct u32_u32_pair field_decorations_text(struct field_decorations self) {
    return (struct u32_u32_pair){self.wire_offset, self.wire_count};
}
void field_decorations_set_text(struct field_decorations *self, struct u32_u32_pair at) {
    self->wire_offset = at.first;
    self->wire_count = at.second;
}
struct field_decorations_list field_decorations_rows(const struct scene_revision *r) {
    return r->field_decorations;
}
struct field_decorations_list *field_decorations_rows_mut(struct scene_revision *r) {
    return &r->field_decorations;
}
struct u64_field_decorations_slice_pair_map field_decorations_of(const struct scene_sides *s) {
    return s->field_decorations;
}
struct u64_field_decorations_slice_pair_map *field_decorations_of_mut(struct scene_sides *s) {
    return &s->field_decorations;
}
bool field_decorations_validate(struct field_decorations self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool field_decorations_validate_text(struct field_decorations self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool field_decorations_same(const void *a, const void *b) { return field_decorations_equal(*(const struct field_decorations *)a, *(const struct field_decorations *)b); }
#endif

// ---- RouteSource ---------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t route_source_key(struct route_source self) {
    return self.node;
}
void route_source_set_text(struct route_source *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct route_source_list route_source_rows(const struct scene_revision *r) {
    return r->route_sources;
}
struct route_source_list *route_source_rows_mut(struct scene_revision *r) {
    return &r->route_sources;
}
struct u64_route_source_slice_pair_map route_source_of(const struct scene_sides *s) {
    return s->route_sources;
}
struct u64_route_source_slice_pair_map *route_source_of_mut(struct scene_sides *s) {
    return &s->route_sources;
}
bool route_source_validate(struct route_source self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool route_source_same(const void *a, const void *b) { return route_source_equal(*(const struct route_source *)a, *(const struct route_source *)b); }
#endif

// ---- AccessActions -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t access_actions_key(struct access_actions self) {
    return self.node;
}
struct u32_u32_pair access_actions_text(struct access_actions self) {
    return (struct u32_u32_pair){self.targets_offset, self.targets_count};
}
void access_actions_set_text(struct access_actions *self, struct u32_u32_pair at) {
    self->targets_offset = at.first;
    self->targets_count = at.second;
}
struct access_actions_list access_actions_rows(const struct scene_revision *r) {
    return r->access_actions;
}
struct access_actions_list *access_actions_rows_mut(struct scene_revision *r) {
    return &r->access_actions;
}
struct u64_access_actions_slice_pair_map access_actions_of(const struct scene_sides *s) {
    return s->access_actions;
}
struct u64_access_actions_slice_pair_map *access_actions_of_mut(struct scene_sides *s) {
    return &s->access_actions;
}
bool access_actions_validate(struct access_actions self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool access_actions_validate_text(struct access_actions self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool access_actions_same(const void *a, const void *b) { return access_actions_equal(*(const struct access_actions *)a, *(const struct access_actions *)b); }
#endif

// ---- AccessDetails -------------------------------------------------------------------------

#if EXACT_NATIVE
uint64_t access_details_key(struct access_details self) {
    return self.node;
}
struct u32_u32_pair access_details_text(struct access_details self) {
    return (struct u32_u32_pair){self.items_offset, self.items_count};
}
void access_details_set_text(struct access_details *self, struct u32_u32_pair at) {
    self->items_offset = at.first;
    self->items_count = at.second;
}
struct access_details_list access_details_rows(const struct scene_revision *r) {
    return r->access_details;
}
struct access_details_list *access_details_rows_mut(struct scene_revision *r) {
    return &r->access_details;
}
struct u64_access_details_slice_pair_map access_details_of(const struct scene_sides *s) {
    return s->access_details;
}
struct u64_access_details_slice_pair_map *access_details_of_mut(struct scene_sides *s) {
    return &s->access_details;
}
bool access_details_validate(struct access_details self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool access_details_validate_text(struct access_details self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool access_details_same(const void *a, const void *b) { return access_details_equal(*(const struct access_details *)a, *(const struct access_details *)b); }
#endif

// ---- ColourRoles ---------------------------------------------------------------------------

#if EXACT_SCENE_COLOURS
uint64_t colour_roles_key(const struct colour_roles *self) {
    return self->node;
}
void colour_roles_set_text(struct colour_roles *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct colour_roles_list colour_roles_rows(const struct scene_revision *r) {
    return r->colour_roles;
}
struct colour_roles_list *colour_roles_rows_mut(struct scene_revision *r) {
    return &r->colour_roles;
}
struct u64_colour_roles_slice_pair_map colour_roles_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->colour_roles;
}
struct u64_colour_roles_slice_pair_map *colour_roles_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->colour_roles;
}
static bool colour_roles_check(const void *row, struct slice *error) { return colour_roles_validate(row, error); }
static bool colour_roles_same(const void *a, const void *b) { return colour_roles_equal(a, b); }
#endif

// ---- RowTemplate ---------------------------------------------------------------------------

#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
uint64_t row_template_key(struct row_template self) {
    return self.node;
}
void row_template_set_text(struct row_template *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct row_template_list row_template_rows(const struct scene_revision *r) {
    return r->row_templates;
}
struct row_template_list *row_template_rows_mut(struct scene_revision *r) {
    return &r->row_templates;
}
struct u64_row_template_slice_pair_map row_template_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->row_templates;
}
struct u64_row_template_slice_pair_map *row_template_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->row_templates;
}
bool row_template_validate(struct row_template self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool row_template_same(const void *a, const void *b) { return row_template_equal(*(const struct row_template *)a, *(const struct row_template *)b); }
#endif

// ---- RuntimeVector -------------------------------------------------------------------------

#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
uint64_t runtime_vector_key(struct runtime_vector self) {
    return self.node;
}
struct u32_u32_pair runtime_vector_text(struct runtime_vector self) {
    return (struct u32_u32_pair){self.wire_offset, self.wire_count};
}
void runtime_vector_set_text(struct runtime_vector *self, struct u32_u32_pair at) {
    self->wire_offset = at.first;
    self->wire_count = at.second;
}
struct runtime_vector_list runtime_vector_rows(const struct scene_revision *r) {
    return r->runtime_vectors;
}
struct runtime_vector_list *runtime_vector_rows_mut(struct scene_revision *r) {
    return &r->runtime_vectors;
}
struct u64_runtime_vector_slice_pair_map runtime_vector_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->runtime_vectors;
}
struct u64_runtime_vector_slice_pair_map *runtime_vector_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->runtime_vectors;
}
bool runtime_vector_validate(struct runtime_vector self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool runtime_vector_validate_text(struct runtime_vector self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool runtime_vector_same(const void *a, const void *b) { return runtime_vector_equal(*(const struct runtime_vector *)a, *(const struct runtime_vector *)b); }
#endif

// ---- VectorHitTarget -----------------------------------------------------------------------

#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
uint64_t vector_hit_target_key(struct vector_hit_target self) {
    return self.node;
}
struct u32_u32_pair vector_hit_target_text(struct vector_hit_target self) {
    return (struct u32_u32_pair){self.targets_offset, self.targets_count};
}
void vector_hit_target_set_text(struct vector_hit_target *self, struct u32_u32_pair at) {
    self->targets_offset = at.first;
    self->targets_count = at.second;
}
struct vector_hit_target_list vector_hit_target_rows(const struct scene_revision *r) {
    return r->vector_hit_targets;
}
struct vector_hit_target_list *vector_hit_target_rows_mut(struct scene_revision *r) {
    return &r->vector_hit_targets;
}
struct u64_vector_hit_target_slice_pair_map vector_hit_target_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->vector_hit_targets;
}
struct u64_vector_hit_target_slice_pair_map *vector_hit_target_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->vector_hit_targets;
}
bool vector_hit_target_validate(struct vector_hit_target self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool vector_hit_target_validate_text(struct vector_hit_target self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool vector_hit_target_same(const void *a, const void *b) { return vector_hit_target_equal(*(const struct vector_hit_target *)a, *(const struct vector_hit_target *)b); }
#endif

// ---- TextLanguage --------------------------------------------------------------------------

#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
uint64_t scene_text_language_key(struct scene_text_language self) {
    return self.node;
}
struct u32_u32_pair scene_text_language_text(struct scene_text_language self) {
    return (struct u32_u32_pair){self.tag_offset, self.tag_count};
}
void scene_text_language_set_text(struct scene_text_language *self, struct u32_u32_pair at) {
    self->tag_offset = at.first;
    self->tag_count = at.second;
}
struct scene_text_language_list scene_text_language_rows(const struct scene_revision *r) {
    return r->text_languages;
}
struct scene_text_language_list *scene_text_language_rows_mut(struct scene_revision *r) {
    return &r->text_languages;
}
struct u64_scene_text_language_slice_pair_map scene_text_language_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->text_languages;
}
struct u64_scene_text_language_slice_pair_map *scene_text_language_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->text_languages;
}
bool scene_text_language_validate(struct scene_text_language self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
bool scene_text_language_validate_text(struct scene_text_language self, struct slice _text, struct slice *error) {
    (void)self;
    (void)_text;
    (void)error;
    return true;
}
static bool scene_text_language_same(const void *a, const void *b) { return scene_text_language_equal(*(const struct scene_text_language *)a, *(const struct scene_text_language *)b); }
#endif

// ---- ScrollClip ----------------------------------------------------------------------------

#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
uint64_t scroll_clip_key(struct scroll_clip self) {
    return self.node;
}
void scroll_clip_set_text(struct scroll_clip *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scroll_clip_list scroll_clip_rows(const struct scene_revision *r) {
    return r->scroll_clips;
}
struct scroll_clip_list *scroll_clip_rows_mut(struct scene_revision *r) {
    return &r->scroll_clips;
}
struct u64_scroll_clip_slice_pair_map scroll_clip_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->scroll_clips;
}
struct u64_scroll_clip_slice_pair_map *scroll_clip_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->scroll_clips;
}
bool scroll_clip_validate(struct scroll_clip self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scroll_clip_same(const void *a, const void *b) { return scroll_clip_equal(*(const struct scroll_clip *)a, *(const struct scroll_clip *)b); }
#endif

// ---- HoverFeedback -------------------------------------------------------------------------

#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
uint64_t hover_feedback_key(const struct hover_feedback *self) {
    return self->node;
}
void hover_feedback_set_text(struct hover_feedback *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct hover_feedback_list hover_feedback_rows(const struct scene_revision *r) {
    return r->hover_feedback;
}
struct hover_feedback_list *hover_feedback_rows_mut(struct scene_revision *r) {
    return &r->hover_feedback;
}
struct u64_hover_feedback_slice_pair_map hover_feedback_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->hover_feedback;
}
struct u64_hover_feedback_slice_pair_map *hover_feedback_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->hover_feedback;
}
static bool hover_feedback_check(const void *row, struct slice *error) { return hover_feedback_validate(row, error); }
static bool hover_feedback_same(const void *a, const void *b) { return hover_feedback_equal(a, b); }
#endif

// ---- ScrollZoom ----------------------------------------------------------------------------

#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
uint64_t scroll_zoom_key(struct scroll_zoom self) {
    return self.node;
}
void scroll_zoom_set_text(struct scroll_zoom *self, struct u32_u32_pair at) {
    (void)self;
    (void)at;
}
struct scroll_zoom_list scroll_zoom_rows(const struct scene_revision *r) {
    return r->scroll_zooms;
}
struct scroll_zoom_list *scroll_zoom_rows_mut(struct scene_revision *r) {
    return &r->scroll_zooms;
}
struct u64_scroll_zoom_slice_pair_map scroll_zoom_of(const struct scene_sides *s) {
    return scene_sparse_deref(&s->sparse)->scroll_zooms;
}
struct u64_scroll_zoom_slice_pair_map *scroll_zoom_of_mut(struct scene_sides *s) {
    return &scene_sparse_deref_mut(&s->sparse)->scroll_zooms;
}
bool scroll_zoom_validate(struct scroll_zoom self, struct slice *error) {
    (void)self;
    (void)error;
    return true;
}
static bool scroll_zoom_same(const void *a, const void *b) { return scroll_zoom_equal(*(const struct scroll_zoom *)a, *(const struct scroll_zoom *)b); }
#endif

// In the order in which every operation visits them.
const struct side SIDES[] = {
    {.table = SCENE_TABLE_TEXT, .name = "Text", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_text){}.node) == 8, .size = sizeof(struct scene_text), .key_at = offsetof(struct scene_text, node), .offset_at = offsetof(struct scene_text, text_offset), .count_at = offsetof(struct scene_text, text_count), .entry = sizeof(struct u64_scene_text_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_text_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_text_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, texts), .of = offsetof(struct scene_sides, texts), .validate = nullptr, .validate_text = nullptr, .equal = scene_text_same},
    {.table = SCENE_TABLE_LABEL, .name = "Label", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_label){}.node) == 8, .size = sizeof(struct scene_label), .key_at = offsetof(struct scene_label, node), .offset_at = offsetof(struct scene_label, label_offset), .count_at = offsetof(struct scene_label, label_count), .entry = sizeof(struct u64_scene_label_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_label_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_label_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, labels), .of = offsetof(struct scene_sides, labels), .validate = nullptr, .validate_text = nullptr, .equal = scene_label_same},
    {.table = SCENE_TABLE_AUTHORED, .name = "Authored", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_authored){}.node) == 8, .size = sizeof(struct scene_authored), .key_at = offsetof(struct scene_authored, node), .entry = sizeof(struct u64_scene_authored_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_authored_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_authored_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, roles), .of = offsetof(struct scene_sides, roles), .validate = nullptr, .validate_text = nullptr, .equal = scene_authored_same},
    {.table = SCENE_TABLE_FONT, .name = "Font", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_font){}.node) == 8, .size = sizeof(struct scene_font), .key_at = offsetof(struct scene_font, node), .entry = sizeof(struct u64_scene_font_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_font_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_font_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, fonts), .of = offsetof(struct scene_sides, fonts), .validate = nullptr, .validate_text = nullptr, .equal = scene_font_same},
    {.table = SCENE_TABLE_SLOP, .name = "Slop", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct slop){}.node) == 8, .size = sizeof(struct slop), .key_at = offsetof(struct slop, node), .entry = sizeof(struct u64_slop_slice_pair_map_entry), .row_at = offsetof(struct u64_slop_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_slop_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, slops), .of = offsetof(struct scene_sides, slops), .validate = nullptr, .validate_text = nullptr, .equal = slop_same},
    {.table = SCENE_TABLE_ENTRY, .name = "Entry", .by_node = false, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_entry){}.visit) == 8, .size = sizeof(struct scene_entry), .key_at = offsetof(struct scene_entry, visit), .offset_at = offsetof(struct scene_entry, url_offset), .count_at = offsetof(struct scene_entry, url_count), .entry = sizeof(struct u64_scene_entry_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_entry_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_entry_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, entries), .of = offsetof(struct scene_sides, entries), .validate = scene_entry_check, .validate_text = nullptr, .equal = scene_entry_same},
    {.table = SCENE_TABLE_SITE, .name = "Site", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_site){}.node) == 8, .size = sizeof(struct scene_site), .key_at = offsetof(struct scene_site, node), .entry = sizeof(struct u64_scene_site_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_site_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_site_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, sites), .of = offsetof(struct scene_sides, sites), .validate = nullptr, .validate_text = nullptr, .equal = scene_site_same},
    {.table = SCENE_TABLE_PAINT, .name = "Paint", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_paint){}.node) == 8, .size = sizeof(struct scene_paint), .key_at = offsetof(struct scene_paint, node), .entry = sizeof(struct u64_scene_paint_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_paint_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_paint_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, paints), .of = offsetof(struct scene_sides, paints), .validate = nullptr, .validate_text = nullptr, .equal = scene_paint_same},
    {.table = SCENE_TABLE_PAINT_ORDER, .name = "PaintOrder", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_paint_order){}.node) == 8, .size = sizeof(struct scene_paint_order), .key_at = offsetof(struct scene_paint_order, node), .entry = sizeof(struct u64_scene_paint_order_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_paint_order_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_paint_order_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, stacking), .of = offsetof(struct scene_sides, stacking), .validate = nullptr, .validate_text = nullptr, .equal = scene_paint_order_same},
    {.table = SCENE_TABLE_TEXT_COLOUR, .name = "TextColour", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct text_colour){}.node) == 8, .size = sizeof(struct text_colour), .key_at = offsetof(struct text_colour, node), .entry = sizeof(struct u64_text_colour_slice_pair_map_entry), .row_at = offsetof(struct u64_text_colour_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_text_colour_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, colours), .of = offsetof(struct scene_sides, colours), .validate = nullptr, .validate_text = nullptr, .equal = text_colour_same},
    {.table = SCENE_TABLE_CLIP_RECT, .name = "ClipRect", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct clip_rect){}.node) == 8, .size = sizeof(struct clip_rect), .key_at = offsetof(struct clip_rect, node), .entry = sizeof(struct u64_clip_rect_slice_pair_map_entry), .row_at = offsetof(struct u64_clip_rect_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_clip_rect_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, clips), .of = offsetof(struct scene_sides, clips), .validate = nullptr, .validate_text = nullptr, .equal = clip_rect_same},
    {.table = SCENE_TABLE_HEADING, .name = "Heading", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct heading){}.node) == 8, .size = sizeof(struct heading), .key_at = offsetof(struct heading, node), .entry = sizeof(struct u64_heading_slice_pair_map_entry), .row_at = offsetof(struct u64_heading_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_heading_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, headings), .of = offsetof(struct scene_sides, headings), .validate = heading_check, .validate_text = nullptr, .equal = heading_same},
    {.table = SCENE_TABLE_TEXT_STYLE, .name = "TextStyle", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_text_style){}.node) == 8, .size = sizeof(struct scene_text_style), .key_at = offsetof(struct scene_text_style, node), .entry = sizeof(struct u64_scene_text_style_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_text_style_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_text_style_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, typography), .of = offsetof(struct scene_sides, typography), .validate = scene_text_style_check, .validate_text = nullptr, .equal = scene_text_style_same},
#if EXACT_CANVAS_IMAGES
    {.table = SCENE_TABLE_IMAGE_SOURCE, .name = "ImageSource", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct image_source){}.node) == 8, .size = sizeof(struct image_source), .key_at = offsetof(struct image_source, node), .offset_at = offsetof(struct image_source, source_offset), .count_at = offsetof(struct image_source, source_count), .entry = sizeof(struct u64_image_source_slice_pair_map_entry), .row_at = offsetof(struct u64_image_source_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_image_source_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, images), .of = offsetof(struct scene_sides, images), .validate = image_source_check, .validate_text = nullptr, .equal = image_source_same},
#endif
#if EXACT_CANVAS_IMAGES
    {.table = SCENE_TABLE_IMAGE_STYLE, .name = "ImageStyle", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct image_style){}.node) == 8, .size = sizeof(struct image_style), .key_at = offsetof(struct image_style, node), .entry = sizeof(struct u64_image_style_slice_pair_map_entry), .row_at = offsetof(struct u64_image_style_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_image_style_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, imagery), .of = offsetof(struct scene_sides, imagery), .validate = image_style_check, .validate_text = nullptr, .equal = image_style_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_FIELD_HINTS, .name = "FieldHints", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct field_hints){}.node) == 8, .size = sizeof(struct field_hints), .key_at = offsetof(struct field_hints, node), .offset_at = offsetof(struct field_hints, placeholder_offset), .count_at = offsetof(struct field_hints, placeholder_count), .entry = sizeof(struct u64_field_hints_slice_pair_map_entry), .row_at = offsetof(struct u64_field_hints_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_field_hints_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, fields), .of = offsetof(struct scene_sides, fields), .validate = field_hints_check, .validate_text = nullptr, .equal = field_hints_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_DIALOG, .name = "Dialog", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_dialog){}.node) == 8, .size = sizeof(struct scene_dialog), .key_at = offsetof(struct scene_dialog, node), .offset_at = offsetof(struct scene_dialog, title_or_detents_offset), .count_at = offsetof(struct scene_dialog, title_or_detents_count), .entry = sizeof(struct u64_scene_dialog_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_dialog_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_dialog_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, dialogs), .of = offsetof(struct scene_sides, dialogs), .validate = scene_dialog_check, .validate_text = nullptr, .equal = scene_dialog_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_DIALOG_PART, .name = "DialogPart", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct dialog_part){}.node) == 8, .size = sizeof(struct dialog_part), .key_at = offsetof(struct dialog_part, node), .entry = sizeof(struct u64_dialog_part_slice_pair_map_entry), .row_at = offsetof(struct u64_dialog_part_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_dialog_part_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, dialogparts), .of = offsetof(struct scene_sides, dialogparts), .validate = dialog_part_check, .validate_text = nullptr, .equal = dialog_part_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_INVOCATION, .name = "Invocation", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_invocation){}.node) == 8, .size = sizeof(struct scene_invocation), .key_at = offsetof(struct scene_invocation, node), .entry = sizeof(struct u64_scene_invocation_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_invocation_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_invocation_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, invocations), .of = offsetof(struct scene_sides, invocations), .validate = scene_invocation_check, .validate_text = nullptr, .equal = scene_invocation_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_EFFECT, .name = "Effect", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_effect){}.node) == 8, .size = sizeof(struct scene_effect), .key_at = offsetof(struct scene_effect, node), .entry = sizeof(struct u64_scene_effect_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_effect_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_effect_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, effects), .of = offsetof(struct scene_sides, effects), .validate = scene_effect_check, .validate_text = nullptr, .equal = scene_effect_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SNAP_PORT, .name = "SnapPort", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct snap_port){}.node) == 8, .size = sizeof(struct snap_port), .key_at = offsetof(struct snap_port, node), .entry = sizeof(struct u64_snap_port_slice_pair_map_entry), .row_at = offsetof(struct u64_snap_port_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_snap_port_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, snapports), .of = offsetof(struct scene_sides, snapports), .validate = snap_port_check, .validate_text = nullptr, .equal = snap_port_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SNAP_AREA, .name = "SnapArea", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct snap_area){}.node) == 8, .size = sizeof(struct snap_area), .key_at = offsetof(struct snap_area, node), .entry = sizeof(struct u64_snap_area_slice_pair_map_entry), .row_at = offsetof(struct u64_snap_area_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_snap_area_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, snapareas), .of = offsetof(struct scene_sides, snapareas), .validate = snap_area_check, .validate_text = nullptr, .equal = snap_area_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_HREF, .name = "Href", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_href){}.node) == 8, .size = sizeof(struct scene_href), .key_at = offsetof(struct scene_href, node), .offset_at = offsetof(struct scene_href, destination_offset), .count_at = offsetof(struct scene_href, destination_count), .entry = sizeof(struct u64_scene_href_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_href_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_href_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, hrefs), .of = offsetof(struct scene_sides, hrefs), .validate = scene_href_check, .validate_text = nullptr, .equal = scene_href_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_GESTURE, .name = "Gesture", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct gesture){}.node) == 8, .size = sizeof(struct gesture), .key_at = offsetof(struct gesture, node), .offset_at = offsetof(struct gesture, spec_offset), .count_at = offsetof(struct gesture, spec_count), .entry = sizeof(struct u64_gesture_slice_pair_map_entry), .row_at = offsetof(struct u64_gesture_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_gesture_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, gestures), .of = offsetof(struct scene_sides, gestures), .validate = nullptr, .validate_text = nullptr, .equal = gesture_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_REORDER, .name = "Reorder", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct reorder){}.node) == 8, .size = sizeof(struct reorder), .key_at = offsetof(struct reorder, node), .offset_at = offsetof(struct reorder, text_offset), .count_at = offsetof(struct reorder, text_count), .entry = sizeof(struct u64_reorder_slice_pair_map_entry), .row_at = offsetof(struct u64_reorder_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_reorder_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, reorders), .of = offsetof(struct scene_sides, reorders), .validate = reorder_check, .validate_text = nullptr, .equal = reorder_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_CHROME, .name = "Chrome", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct chrome){}.node) == 8, .size = sizeof(struct chrome), .key_at = offsetof(struct chrome, node), .offset_at = offsetof(struct chrome, title_offset), .count_at = offsetof(struct chrome, title_count), .entry = sizeof(struct u64_chrome_slice_pair_map_entry), .row_at = offsetof(struct u64_chrome_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_chrome_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, chrome), .of = offsetof(struct scene_sides, chrome), .validate = chrome_check, .validate_text = nullptr, .equal = chrome_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_CHROME_ITEM, .name = "ChromeItem", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct chrome_item){}.node) == 8, .size = sizeof(struct chrome_item), .key_at = offsetof(struct chrome_item, node), .offset_at = offsetof(struct chrome_item, spec_offset), .count_at = offsetof(struct chrome_item, spec_count), .entry = sizeof(struct u64_chrome_item_slice_pair_map_entry), .row_at = offsetof(struct u64_chrome_item_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_chrome_item_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, chrome_items), .of = offsetof(struct scene_sides, chrome_items), .validate = nullptr, .validate_text = nullptr, .equal = chrome_item_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_VIEWPORT_FIT, .name = "ViewportFit", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct viewport_fit){}.node) == 8, .size = sizeof(struct viewport_fit), .key_at = offsetof(struct viewport_fit, node), .entry = sizeof(struct u64_viewport_fit_slice_pair_map_entry), .row_at = offsetof(struct u64_viewport_fit_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_viewport_fit_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, viewports), .of = offsetof(struct scene_sides, viewports), .validate = viewport_fit_check, .validate_text = nullptr, .equal = viewport_fit_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_COVERED, .name = "Covered", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_covered){}.node) == 8, .size = sizeof(struct scene_covered), .key_at = offsetof(struct scene_covered, node), .entry = sizeof(struct u64_scene_covered_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_covered_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_covered_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, covered), .of = offsetof(struct scene_sides, covered), .validate = scene_covered_check, .validate_text = nullptr, .equal = scene_covered_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_VIDEO_MEDIA, .name = "VideoMedia", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct video_media){}.node) == 8, .size = sizeof(struct video_media), .key_at = offsetof(struct video_media, node), .offset_at = offsetof(struct video_media, src_offset), .count_at = offsetof(struct video_media, src_count), .entry = sizeof(struct u64_video_media_slice_pair_map_entry), .row_at = offsetof(struct u64_video_media_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_video_media_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, videos), .of = offsetof(struct scene_sides, videos), .validate = video_media_check, .validate_text = nullptr, .equal = video_media_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_NATIVE_VIEW_DATA, .name = "NativeViewData", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct native_view_data){}.node) == 8, .size = sizeof(struct native_view_data), .key_at = offsetof(struct native_view_data, node), .offset_at = offsetof(struct native_view_data, payload_offset), .count_at = offsetof(struct native_view_data, payload_count), .entry = sizeof(struct u64_native_view_data_slice_pair_map_entry), .row_at = offsetof(struct u64_native_view_data_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_native_view_data_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, native_views), .of = offsetof(struct scene_sides, native_views), .validate = nullptr, .validate_text = nullptr, .equal = native_view_data_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_MATERIAL, .name = "Material", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_material){}.node) == 8, .size = sizeof(struct scene_material), .key_at = offsetof(struct scene_material, node), .entry = sizeof(struct u64_scene_material_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_material_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_material_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, materials), .of = offsetof(struct scene_sides, materials), .validate = scene_material_check, .validate_text = nullptr, .equal = scene_material_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_TAB_BAR, .name = "TabBar", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct tab_bar){}.node) == 8, .size = sizeof(struct tab_bar), .key_at = offsetof(struct tab_bar, node), .entry = sizeof(struct u64_tab_bar_slice_pair_map_entry), .row_at = offsetof(struct u64_tab_bar_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_tab_bar_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, tab_bars), .of = offsetof(struct scene_sides, tab_bars), .validate = tab_bar_check, .validate_text = nullptr, .equal = tab_bar_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_TAB_BAR_ACCESSORY, .name = "TabBarAccessory", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct tab_bar_accessory){}.node) == 8, .size = sizeof(struct tab_bar_accessory), .key_at = offsetof(struct tab_bar_accessory, node), .entry = sizeof(struct u64_tab_bar_accessory_slice_pair_map_entry), .row_at = offsetof(struct u64_tab_bar_accessory_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_tab_bar_accessory_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, tab_bar_accessories), .of = offsetof(struct scene_sides, tab_bar_accessories), .validate = nullptr, .validate_text = nullptr, .equal = tab_bar_accessory_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_TAB_BAR_ITEM, .name = "TabBarItem", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct tab_bar_item){}.node) == 8, .size = sizeof(struct tab_bar_item), .key_at = offsetof(struct tab_bar_item, node), .offset_at = offsetof(struct tab_bar_item, spec_offset), .count_at = offsetof(struct tab_bar_item, spec_count), .entry = sizeof(struct u64_tab_bar_item_slice_pair_map_entry), .row_at = offsetof(struct u64_tab_bar_item_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_tab_bar_item_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, tab_bar_items), .of = offsetof(struct scene_sides, tab_bar_items), .validate = nullptr, .validate_text = nullptr, .equal = tab_bar_item_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_BOX_SHADOW, .name = "BoxShadow", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_box_shadow){}.node) == 8, .size = sizeof(struct scene_box_shadow), .key_at = offsetof(struct scene_box_shadow, node), .offset_at = offsetof(struct scene_box_shadow, wire_offset), .count_at = offsetof(struct scene_box_shadow, wire_count), .entry = sizeof(struct u64_scene_box_shadow_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_box_shadow_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_box_shadow_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, shadows), .of = offsetof(struct scene_sides, shadows), .validate = nullptr, .validate_text = nullptr, .equal = scene_box_shadow_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_TRANSFORM, .name = "Transform", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct transform){}.node) == 8, .size = sizeof(struct transform), .key_at = offsetof(struct transform, node), .entry = sizeof(struct u64_transform_slice_pair_map_entry), .row_at = offsetof(struct u64_transform_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_transform_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, transforms), .of = offsetof(struct scene_sides, transforms), .validate = nullptr, .validate_text = nullptr, .equal = transform_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_MENU_COMMAND, .name = "MenuCommand", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct menu_command){}.node) == 8, .size = sizeof(struct menu_command), .key_at = offsetof(struct menu_command, node), .offset_at = offsetof(struct menu_command, spec_offset), .count_at = offsetof(struct menu_command, spec_count), .entry = sizeof(struct u64_menu_command_slice_pair_map_entry), .row_at = offsetof(struct u64_menu_command_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_menu_command_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, menu_commands), .of = offsetof(struct scene_sides, menu_commands), .validate = nullptr, .validate_text = nullptr, .equal = menu_command_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_FORM_CONTROL, .name = "FormControl", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct form_control){}.node) == 8, .size = sizeof(struct form_control), .key_at = offsetof(struct form_control, node), .entry = sizeof(struct u64_form_control_slice_pair_map_entry), .row_at = offsetof(struct u64_form_control_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_form_control_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, form_controls), .of = offsetof(struct scene_sides, form_controls), .validate = nullptr, .validate_text = nullptr, .equal = form_control_same},
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    {.table = SCENE_TABLE_SHORTCUT, .name = "Shortcut", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct shortcut){}.node) == 8, .size = sizeof(struct shortcut), .key_at = offsetof(struct shortcut, node), .offset_at = offsetof(struct shortcut, chords_offset), .count_at = offsetof(struct shortcut, chords_count), .entry = sizeof(struct u64_shortcut_slice_pair_map_entry), .row_at = offsetof(struct u64_shortcut_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_shortcut_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, shortcuts), .of = offsetof(struct scene_sides, shortcuts), .validate = nullptr, .validate_text = nullptr, .equal = shortcut_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_CONTEXT_MENU, .name = "ContextMenu", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct context_menu){}.node) == 8, .size = sizeof(struct context_menu), .key_at = offsetof(struct context_menu, node), .entry = sizeof(struct u64_context_menu_slice_pair_map_entry), .row_at = offsetof(struct u64_context_menu_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_context_menu_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, context_menus), .of = offsetof(struct scene_sides, context_menus), .validate = context_menu_check, .validate_text = nullptr, .equal = context_menu_same},
#endif
#if EXACT_SCENE_ADMISSION
    {.table = SCENE_TABLE_DOCUMENT_TITLE, .name = "DocumentTitle", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct document_title){}.node) == 8, .size = sizeof(struct document_title), .key_at = offsetof(struct document_title, node), .offset_at = offsetof(struct document_title, title_offset), .count_at = offsetof(struct document_title, title_count), .entry = sizeof(struct u64_document_title_slice_pair_map_entry), .row_at = offsetof(struct u64_document_title_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_document_title_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, titles), .of = offsetof(struct scene_sides, titles), .validate = nullptr, .validate_text = nullptr, .equal = document_title_same},
#endif
#if EXACT_SCENE_ADMISSION
    {.table = SCENE_TABLE_COLOUR_SCOPE, .name = "ColourScope", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_colour_scope){}.node) == 8, .size = sizeof(struct scene_colour_scope), .key_at = offsetof(struct scene_colour_scope, node), .entry = sizeof(struct u64_scene_colour_scope_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_colour_scope_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_colour_scope_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scopes), .of = offsetof(struct scene_sides, scopes), .validate = scene_colour_scope_check, .validate_text = nullptr, .equal = scene_colour_scope_same},
#endif
#if EXACT_VECTORS
    {.table = SCENE_TABLE_VECTOR_PAINT, .name = "VectorPaint", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct vector_paint){}.node) == 8, .size = sizeof(struct vector_paint), .key_at = offsetof(struct vector_paint, node), .offset_at = offsetof(struct vector_paint, path_offset), .count_at = offsetof(struct vector_paint, path_count), .entry = sizeof(struct u64_vector_paint_slice_pair_map_entry), .row_at = offsetof(struct u64_vector_paint_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_vector_paint_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, vectors), .of = offsetof(struct scene_sides, vectors), .validate = nullptr, .validate_text = nullptr, .equal = vector_paint_same},
#endif
    {.table = SCENE_TABLE_SCROLL_EXTENT, .name = "ScrollExtent", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scroll_extent){}.node) == 8, .size = sizeof(struct scroll_extent), .key_at = offsetof(struct scroll_extent, node), .entry = sizeof(struct u64_scroll_extent_slice_pair_map_entry), .row_at = offsetof(struct u64_scroll_extent_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scroll_extent_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_extents), .of = offsetof(struct scene_sides, scroll_extents), .validate = scroll_extent_check, .validate_text = nullptr, .equal = scroll_extent_same},
#if EXACT_TIER2_TEXT
    {.table = SCENE_TABLE_GLYPH_LINES, .name = "GlyphLines", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct glyph_lines){}.node) == 8, .size = sizeof(struct glyph_lines), .key_at = offsetof(struct glyph_lines, node), .offset_at = offsetof(struct glyph_lines, wire_offset), .count_at = offsetof(struct glyph_lines, wire_count), .entry = sizeof(struct u64_glyph_lines_slice_pair_map_entry), .row_at = offsetof(struct u64_glyph_lines_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_glyph_lines_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, glyph_lines), .of = offsetof(struct scene_sides, glyph_lines), .validate = nullptr, .validate_text = nullptr, .equal = glyph_lines_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_FIELD_INSETS, .name = "FieldInsets", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct field_insets){}.node) == 8, .size = sizeof(struct field_insets), .key_at = offsetof(struct field_insets, node), .entry = sizeof(struct u64_field_insets_slice_pair_map_entry), .row_at = offsetof(struct u64_field_insets_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_field_insets_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, field_insets), .of = offsetof(struct scene_sides, field_insets), .validate = nullptr, .validate_text = nullptr, .equal = field_insets_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_WEB_VIEW_SOURCE, .name = "WebViewSource", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct web_view_source){}.node) == 8, .size = sizeof(struct web_view_source), .key_at = offsetof(struct web_view_source, node), .offset_at = offsetof(struct web_view_source, src_offset), .count_at = offsetof(struct web_view_source, src_count), .entry = sizeof(struct u64_web_view_source_slice_pair_map_entry), .row_at = offsetof(struct u64_web_view_source_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_web_view_source_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, webview_sources), .of = offsetof(struct scene_sides, webview_sources), .validate = nullptr, .validate_text = nullptr, .equal = web_view_source_same},
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    {.table = SCENE_TABLE_ADVISORY_TITLE, .name = "AdvisoryTitle", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct advisory_title){}.node) == 8, .size = sizeof(struct advisory_title), .key_at = offsetof(struct advisory_title, node), .offset_at = offsetof(struct advisory_title, text_offset), .count_at = offsetof(struct advisory_title, text_count), .entry = sizeof(struct u64_advisory_title_slice_pair_map_entry), .row_at = offsetof(struct u64_advisory_title_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_advisory_title_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, advisory_titles), .of = offsetof(struct scene_sides, advisory_titles), .validate = nullptr, .validate_text = nullptr, .equal = advisory_title_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_POINTER_TARGET, .name = "PointerTarget", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct pointer_target){}.node) == 8, .size = sizeof(struct pointer_target), .key_at = offsetof(struct pointer_target, node), .offset_at = offsetof(struct pointer_target, text_offset), .count_at = offsetof(struct pointer_target, text_count), .entry = sizeof(struct u64_pointer_target_slice_pair_map_entry), .row_at = offsetof(struct u64_pointer_target_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_pointer_target_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, pointer_targets), .of = offsetof(struct scene_sides, pointer_targets), .validate = pointer_target_check, .validate_text = nullptr, .equal = pointer_target_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_DRAG_OFFER, .name = "DragOffer", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_drag_offer){}.node) == 8, .size = sizeof(struct scene_drag_offer), .key_at = offsetof(struct scene_drag_offer, node), .offset_at = offsetof(struct scene_drag_offer, payload_offset), .count_at = offsetof(struct scene_drag_offer, payload_count), .entry = sizeof(struct u64_scene_drag_offer_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_drag_offer_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_drag_offer_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, drag_offers), .of = offsetof(struct scene_sides, drag_offers), .validate = scene_drag_offer_check, .validate_text = nullptr, .equal = scene_drag_offer_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_DROP_TARGET, .name = "DropTarget", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct drop_target){}.node) == 8, .size = sizeof(struct drop_target), .key_at = offsetof(struct drop_target, node), .offset_at = offsetof(struct drop_target, payload_offset), .count_at = offsetof(struct drop_target, payload_count), .entry = sizeof(struct u64_drop_target_slice_pair_map_entry), .row_at = offsetof(struct u64_drop_target_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_drop_target_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, drop_targets), .of = offsetof(struct scene_sides, drop_targets), .validate = drop_target_check, .validate_text = nullptr, .equal = drop_target_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_PRESS_CUE, .name = "PressCue", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct press_cue){}.node) == 8, .size = sizeof(struct press_cue), .key_at = offsetof(struct press_cue, node), .entry = sizeof(struct u64_press_cue_slice_pair_map_entry), .row_at = offsetof(struct u64_press_cue_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_press_cue_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, press_cues), .of = offsetof(struct scene_sides, press_cues), .validate = press_cue_check, .validate_text = nullptr, .equal = press_cue_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_FOREGROUND_BLUR, .name = "ForegroundBlur", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct foreground_blur){}.node) == 8, .size = sizeof(struct foreground_blur), .key_at = offsetof(struct foreground_blur, node), .entry = sizeof(struct u64_foreground_blur_slice_pair_map_entry), .row_at = offsetof(struct u64_foreground_blur_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_foreground_blur_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, foreground_blurs), .of = offsetof(struct scene_sides, foreground_blurs), .validate = nullptr, .validate_text = nullptr, .equal = foreground_blur_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SCROLL_EDGE, .name = "ScrollEdge", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scroll_edge){}.node) == 8, .size = sizeof(struct scroll_edge), .key_at = offsetof(struct scroll_edge, node), .entry = sizeof(struct u64_scroll_edge_slice_pair_map_entry), .row_at = offsetof(struct u64_scroll_edge_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scroll_edge_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_edges), .of = offsetof(struct scene_sides, scroll_edges), .validate = scroll_edge_check, .validate_text = nullptr, .equal = scroll_edge_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_REFRESH, .name = "Refresh", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_refresh){}.node) == 8, .size = sizeof(struct scene_refresh), .key_at = offsetof(struct scene_refresh, node), .entry = sizeof(struct u64_scene_refresh_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_refresh_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_refresh_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, refreshes), .of = offsetof(struct scene_sides, refreshes), .validate = scene_refresh_check, .validate_text = nullptr, .equal = scene_refresh_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_PRESS_FEEDBACK, .name = "PressFeedback", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct press_feedback){}.node) == 8, .size = sizeof(struct press_feedback), .key_at = offsetof(struct press_feedback, node), .entry = sizeof(struct u64_press_feedback_slice_pair_map_entry), .row_at = offsetof(struct u64_press_feedback_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_press_feedback_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, press_feedback), .of = offsetof(struct scene_sides, press_feedback), .validate = press_feedback_check, .validate_text = nullptr, .equal = press_feedback_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_KEYFRAME_ANIM, .name = "KeyframeAnim", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct keyframe_anim){}.node) == 8, .size = sizeof(struct keyframe_anim), .key_at = offsetof(struct keyframe_anim, node), .offset_at = offsetof(struct keyframe_anim, wire_offset), .count_at = offsetof(struct keyframe_anim, wire_count), .entry = sizeof(struct u64_keyframe_anim_slice_pair_map_entry), .row_at = offsetof(struct u64_keyframe_anim_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_keyframe_anim_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, keyframe_anims), .of = offsetof(struct scene_sides, keyframe_anims), .validate = keyframe_anim_check, .validate_text = keyframe_anim_check_text, .equal = keyframe_anim_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_LINEAR_GRADIENT, .name = "LinearGradient", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct linear_gradient){}.node) == 8, .size = sizeof(struct linear_gradient), .key_at = offsetof(struct linear_gradient, node), .entry = sizeof(struct u64_linear_gradient_slice_pair_map_entry), .row_at = offsetof(struct u64_linear_gradient_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_linear_gradient_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, gradients), .of = offsetof(struct scene_sides, gradients), .validate = linear_gradient_check, .validate_text = nullptr, .equal = linear_gradient_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_TEXT_SELECTION, .name = "TextSelection", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct text_selection){}.node) == 8, .size = sizeof(struct text_selection), .key_at = offsetof(struct text_selection, node), .entry = sizeof(struct u64_text_selection_slice_pair_map_entry), .row_at = offsetof(struct u64_text_selection_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_text_selection_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, text_selections), .of = offsetof(struct scene_sides, text_selections), .validate = text_selection_check, .validate_text = nullptr, .equal = text_selection_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_KEYBOARD_HINTS, .name = "KeyboardHints", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct keyboard_hints){}.node) == 8, .size = sizeof(struct keyboard_hints), .key_at = offsetof(struct keyboard_hints, node), .entry = sizeof(struct u64_keyboard_hints_slice_pair_map_entry), .row_at = offsetof(struct u64_keyboard_hints_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_keyboard_hints_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, keyboard_hints), .of = offsetof(struct scene_sides, keyboard_hints), .validate = keyboard_hints_check, .validate_text = nullptr, .equal = keyboard_hints_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SCROLL_PLACEMENT, .name = "ScrollPlacement", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scroll_placement){}.node) == 8, .size = sizeof(struct scroll_placement), .key_at = offsetof(struct scroll_placement, node), .entry = sizeof(struct u64_scroll_placement_slice_pair_map_entry), .row_at = offsetof(struct u64_scroll_placement_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scroll_placement_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_placements), .of = offsetof(struct scene_sides, scroll_placements), .validate = scroll_placement_check, .validate_text = nullptr, .equal = scroll_placement_same},
#endif
    {.table = SCENE_TABLE_BORDER_PATTERN, .name = "BorderPattern", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct border_pattern){}.node) == 8, .size = sizeof(struct border_pattern), .key_at = offsetof(struct border_pattern, node), .entry = sizeof(struct u64_border_pattern_slice_pair_map_entry), .row_at = offsetof(struct u64_border_pattern_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_border_pattern_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, border_patterns), .of = offsetof(struct scene_sides, border_patterns), .validate = border_pattern_check, .validate_text = nullptr, .equal = border_pattern_same},
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SYSTEM_BARS, .name = "SystemBars", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct system_bars){}.node) == 8, .size = sizeof(struct system_bars), .key_at = offsetof(struct system_bars, node), .entry = sizeof(struct u64_system_bars_slice_pair_map_entry), .row_at = offsetof(struct u64_system_bars_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_system_bars_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, system_bars), .of = offsetof(struct scene_sides, system_bars), .validate = system_bars_check, .validate_text = nullptr, .equal = system_bars_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SCROLL_POLICY, .name = "ScrollPolicy", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_scroll_policy){}.node) == 8, .size = sizeof(struct scene_scroll_policy), .key_at = offsetof(struct scene_scroll_policy, node), .entry = sizeof(struct u64_scene_scroll_policy_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_scroll_policy_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_scroll_policy_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_policies), .of = offsetof(struct scene_sides, scroll_policies), .validate = scene_scroll_policy_check, .validate_text = nullptr, .equal = scene_scroll_policy_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_VIEW_MARGINS, .name = "ViewMargins", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct view_margins){}.node) == 8, .size = sizeof(struct view_margins), .key_at = offsetof(struct view_margins, node), .entry = sizeof(struct u64_view_margins_slice_pair_map_entry), .row_at = offsetof(struct u64_view_margins_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_view_margins_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, view_margins), .of = offsetof(struct scene_sides, view_margins), .validate = view_margins_check, .validate_text = nullptr, .equal = view_margins_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_CONTROLLER_MARGINS, .name = "ControllerMargins", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_controller_margins){}.node) == 8, .size = sizeof(struct scene_controller_margins), .key_at = offsetof(struct scene_controller_margins, node), .entry = sizeof(struct u64_scene_controller_margins_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_controller_margins_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_controller_margins_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, controller_margins), .of = offsetof(struct scene_sides, controller_margins), .validate = scene_controller_margins_check, .validate_text = nullptr, .equal = scene_controller_margins_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_SCROLL_POSITION, .name = "ScrollPosition", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct scene_scroll_position){}.node) == 8, .size = sizeof(struct scene_scroll_position), .key_at = offsetof(struct scene_scroll_position, node), .entry = sizeof(struct u64_scene_scroll_position_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_scroll_position_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_scroll_position_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_positions), .of = offsetof(struct scene_sides, scroll_positions), .validate = scene_scroll_position_check, .validate_text = nullptr, .equal = scene_scroll_position_same},
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    {.table = SCENE_TABLE_MARKDOWN_RUNS, .name = "MarkdownRuns", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct scene_markdown_runs){}.node) == 8, .size = sizeof(struct scene_markdown_runs), .key_at = offsetof(struct scene_markdown_runs, node), .offset_at = offsetof(struct scene_markdown_runs, wire_offset), .count_at = offsetof(struct scene_markdown_runs, wire_count), .entry = sizeof(struct u64_scene_markdown_runs_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_markdown_runs_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_markdown_runs_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, markdown_runs), .of = offsetof(struct scene_sides, markdown_runs), .validate = nullptr, .validate_text = nullptr, .equal = scene_markdown_runs_same},
#endif
#if EXACT_AUDIO
    {.table = SCENE_TABLE_AUDIO_PLAYBACK, .name = "AudioPlayback", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct audio_playback){}.node) == 8, .size = sizeof(struct audio_playback), .key_at = offsetof(struct audio_playback, node), .entry = sizeof(struct u64_audio_playback_slice_pair_map_entry), .row_at = offsetof(struct u64_audio_playback_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_audio_playback_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, audio_playback), .of = offsetof(struct scene_sides, audio_playback), .validate = audio_playback_check, .validate_text = nullptr, .equal = audio_playback_same},
#endif
#if EXACT_HATCHES
    {.table = SCENE_TABLE_HATCH, .name = "Hatch", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct hatch){}.node) == 8, .size = sizeof(struct hatch), .key_at = offsetof(struct hatch, node), .offset_at = offsetof(struct hatch, payload_offset), .count_at = offsetof(struct hatch, payload_count), .entry = sizeof(struct u64_hatch_slice_pair_map_entry), .row_at = offsetof(struct u64_hatch_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_hatch_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, hatches), .of = offsetof(struct scene_sides, hatches), .validate = nullptr, .validate_text = nullptr, .equal = hatch_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_PARAGRAPH_LINKS, .name = "ParagraphLinks", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct paragraph_links){}.node) == 8, .size = sizeof(struct paragraph_links), .key_at = offsetof(struct paragraph_links, node), .offset_at = offsetof(struct paragraph_links, links_offset), .count_at = offsetof(struct paragraph_links, links_count), .entry = sizeof(struct u64_paragraph_links_slice_pair_map_entry), .row_at = offsetof(struct u64_paragraph_links_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_paragraph_links_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, paragraph_links), .of = offsetof(struct scene_sides, paragraph_links), .validate = nullptr, .validate_text = nullptr, .equal = paragraph_links_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_BUTTON_FACE, .name = "ButtonFace", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct button_face){}.node) == 8, .size = sizeof(struct button_face), .key_at = offsetof(struct button_face, node), .entry = sizeof(struct u64_button_face_slice_pair_map_entry), .row_at = offsetof(struct u64_button_face_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_button_face_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, button_faces), .of = offsetof(struct scene_sides, button_faces), .validate = button_face_check, .validate_text = nullptr, .equal = button_face_same},
#endif
#if EXACT_FIELD_DECORATIONS
    {.table = SCENE_TABLE_FIELD_DECORATIONS, .name = "FieldDecorations", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct field_decorations){}.node) == 8, .size = sizeof(struct field_decorations), .key_at = offsetof(struct field_decorations, node), .offset_at = offsetof(struct field_decorations, wire_offset), .count_at = offsetof(struct field_decorations, wire_count), .entry = sizeof(struct u64_field_decorations_slice_pair_map_entry), .row_at = offsetof(struct u64_field_decorations_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_field_decorations_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, field_decorations), .of = offsetof(struct scene_sides, field_decorations), .validate = nullptr, .validate_text = nullptr, .equal = field_decorations_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_ROUTE_SOURCE, .name = "RouteSource", .by_node = true, .has_text = false, .sparse = false, .wide_key = sizeof((struct route_source){}.node) == 8, .size = sizeof(struct route_source), .key_at = offsetof(struct route_source, node), .entry = sizeof(struct u64_route_source_slice_pair_map_entry), .row_at = offsetof(struct u64_route_source_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_route_source_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, route_sources), .of = offsetof(struct scene_sides, route_sources), .validate = nullptr, .validate_text = nullptr, .equal = route_source_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_ACCESS_ACTIONS, .name = "AccessActions", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct access_actions){}.node) == 8, .size = sizeof(struct access_actions), .key_at = offsetof(struct access_actions, node), .offset_at = offsetof(struct access_actions, targets_offset), .count_at = offsetof(struct access_actions, targets_count), .entry = sizeof(struct u64_access_actions_slice_pair_map_entry), .row_at = offsetof(struct u64_access_actions_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_access_actions_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, access_actions), .of = offsetof(struct scene_sides, access_actions), .validate = nullptr, .validate_text = nullptr, .equal = access_actions_same},
#endif
#if EXACT_NATIVE
    {.table = SCENE_TABLE_ACCESS_DETAILS, .name = "AccessDetails", .by_node = true, .has_text = true, .sparse = false, .wide_key = sizeof((struct access_details){}.node) == 8, .size = sizeof(struct access_details), .key_at = offsetof(struct access_details, node), .offset_at = offsetof(struct access_details, items_offset), .count_at = offsetof(struct access_details, items_count), .entry = sizeof(struct u64_access_details_slice_pair_map_entry), .row_at = offsetof(struct u64_access_details_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_access_details_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, access_details), .of = offsetof(struct scene_sides, access_details), .validate = nullptr, .validate_text = nullptr, .equal = access_details_same},
#endif
#if EXACT_SCENE_COLOURS
    {.table = SCENE_TABLE_COLOUR_ROLES, .name = "ColourRoles", .by_node = true, .has_text = false, .sparse = true, .wide_key = sizeof((struct colour_roles){}.node) == 8, .size = sizeof(struct colour_roles), .key_at = offsetof(struct colour_roles, node), .entry = sizeof(struct u64_colour_roles_slice_pair_map_entry), .row_at = offsetof(struct u64_colour_roles_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_colour_roles_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, colour_roles), .of = offsetof(struct sparse_sides, colour_roles), .validate = colour_roles_check, .validate_text = nullptr, .equal = colour_roles_same},
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    {.table = SCENE_TABLE_ROW_TEMPLATE, .name = "RowTemplate", .by_node = true, .has_text = false, .sparse = true, .wide_key = sizeof((struct row_template){}.node) == 8, .size = sizeof(struct row_template), .key_at = offsetof(struct row_template, node), .entry = sizeof(struct u64_row_template_slice_pair_map_entry), .row_at = offsetof(struct u64_row_template_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_row_template_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, row_templates), .of = offsetof(struct sparse_sides, row_templates), .validate = nullptr, .validate_text = nullptr, .equal = row_template_same},
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    {.table = SCENE_TABLE_RUNTIME_VECTOR, .name = "RuntimeVector", .by_node = true, .has_text = true, .sparse = true, .wide_key = sizeof((struct runtime_vector){}.node) == 8, .size = sizeof(struct runtime_vector), .key_at = offsetof(struct runtime_vector, node), .offset_at = offsetof(struct runtime_vector, wire_offset), .count_at = offsetof(struct runtime_vector, wire_count), .entry = sizeof(struct u64_runtime_vector_slice_pair_map_entry), .row_at = offsetof(struct u64_runtime_vector_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_runtime_vector_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, runtime_vectors), .of = offsetof(struct sparse_sides, runtime_vectors), .validate = nullptr, .validate_text = nullptr, .equal = runtime_vector_same},
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    {.table = SCENE_TABLE_VECTOR_HIT_TARGET, .name = "VectorHitTarget", .by_node = true, .has_text = true, .sparse = true, .wide_key = sizeof((struct vector_hit_target){}.node) == 8, .size = sizeof(struct vector_hit_target), .key_at = offsetof(struct vector_hit_target, node), .offset_at = offsetof(struct vector_hit_target, targets_offset), .count_at = offsetof(struct vector_hit_target, targets_count), .entry = sizeof(struct u64_vector_hit_target_slice_pair_map_entry), .row_at = offsetof(struct u64_vector_hit_target_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_vector_hit_target_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, vector_hit_targets), .of = offsetof(struct sparse_sides, vector_hit_targets), .validate = nullptr, .validate_text = nullptr, .equal = vector_hit_target_same},
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    {.table = SCENE_TABLE_TEXT_LANGUAGE, .name = "TextLanguage", .by_node = true, .has_text = true, .sparse = true, .wide_key = sizeof((struct scene_text_language){}.node) == 8, .size = sizeof(struct scene_text_language), .key_at = offsetof(struct scene_text_language, node), .offset_at = offsetof(struct scene_text_language, tag_offset), .count_at = offsetof(struct scene_text_language, tag_count), .entry = sizeof(struct u64_scene_text_language_slice_pair_map_entry), .row_at = offsetof(struct u64_scene_text_language_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scene_text_language_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, text_languages), .of = offsetof(struct sparse_sides, text_languages), .validate = nullptr, .validate_text = nullptr, .equal = scene_text_language_same},
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    {.table = SCENE_TABLE_SCROLL_CLIP, .name = "ScrollClip", .by_node = true, .has_text = false, .sparse = true, .wide_key = sizeof((struct scroll_clip){}.node) == 8, .size = sizeof(struct scroll_clip), .key_at = offsetof(struct scroll_clip, node), .entry = sizeof(struct u64_scroll_clip_slice_pair_map_entry), .row_at = offsetof(struct u64_scroll_clip_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scroll_clip_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_clips), .of = offsetof(struct sparse_sides, scroll_clips), .validate = nullptr, .validate_text = nullptr, .equal = scroll_clip_same},
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    {.table = SCENE_TABLE_HOVER_FEEDBACK, .name = "HoverFeedback", .by_node = true, .has_text = false, .sparse = true, .wide_key = sizeof((struct hover_feedback){}.node) == 8, .size = sizeof(struct hover_feedback), .key_at = offsetof(struct hover_feedback, node), .entry = sizeof(struct u64_hover_feedback_slice_pair_map_entry), .row_at = offsetof(struct u64_hover_feedback_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_hover_feedback_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, hover_feedback), .of = offsetof(struct sparse_sides, hover_feedback), .validate = hover_feedback_check, .validate_text = nullptr, .equal = hover_feedback_same},
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    {.table = SCENE_TABLE_SCROLL_ZOOM, .name = "ScrollZoom", .by_node = true, .has_text = false, .sparse = true, .wide_key = sizeof((struct scroll_zoom){}.node) == 8, .size = sizeof(struct scroll_zoom), .key_at = offsetof(struct scroll_zoom, node), .entry = sizeof(struct u64_scroll_zoom_slice_pair_map_entry), .row_at = offsetof(struct u64_scroll_zoom_slice_pair_map_entry, value.first), .text_at = offsetof(struct u64_scroll_zoom_slice_pair_map_entry, value.second), .rows = offsetof(struct scene_revision, scroll_zooms), .of = offsetof(struct sparse_sides, scroll_zooms), .validate = nullptr, .validate_text = nullptr, .equal = scroll_zoom_same},
#endif
};
const uint32_t SIDES_COUNT = sizeof SIDES / sizeof *SIDES;
