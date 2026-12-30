// Names that more than one file shares and that the generated header does not declare: the parts of
// the constant link tables.
#ifndef CORE_PLAN_SHARED_H
#define CORE_PLAN_SHARED_H
#include "core-plan.h"

// links.c: a keyed region's rows, with the paragraph check and without it.
extern const struct region_tree REGION_TREE;
extern const struct region_tree REGION_TREE_WITHOUT_PARAGRAPHS;
bool links_router(const struct plan *plan, struct core_route_routes *routes, const struct plan_value *value);
bool links_shape(const struct plan *p,
                 const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
                 const struct column_link *columns, struct slice *error);
// regions.c
extern const struct description_margins DESCRIPTION_MARGINS;
bool regions_check_program(
    const struct plan *p,
    const struct admission_host_style_unit_style_value_reader_metrics_column_option_tuple *styles,
    const struct column_link *columns, struct slice *error);
// state/guards.c
extern const struct route_ops ROUTE_OPS;
// presentation.c and sites.c
extern const struct rotation_checks ROTATION_PHOTO_CHECKS;
extern const struct filter_checks SITES_FOREGROUND_CHECKS;
// paint-2.c: the bind of a unit whose filters are open to any value, and of one whose are not.
struct bound_style *paint_bind_open(const struct plan *p, struct bindings_row b,
                                    struct computed_declaration_option (*parse)(const struct plan *,
                                                                                struct bindings_row,
                                                                                const struct plan_value *),
                                    struct computed_mounted_option mounted);
struct bound_style *paint_bind_closed(const struct plan *p, struct bindings_row b,
                                      struct computed_declaration_option (*parse)(const struct plan *,
                                                                                  struct bindings_row,
                                                                                  const struct plan_value *),
                                      struct computed_mounted_option mounted);
// computed.c: the prepare of the line heights that a reader with the theme gives.
struct bound_style *style_unit_prepare_height(const struct style_unit *self, const struct plan *p,
                                              struct bindings_row b, struct metrics_column_option column,
                                              bool regional);
// atoms.c: the members of `ATOM_LINK_NONE`.
struct atom_room_option atoms_none_room(struct slice kind, struct slice name);
struct atom_paint_option atoms_none_paint(const struct plan *plan, struct slice kind, struct slice name);
struct u32_x2_option atoms_none_colour(const struct plan *plan, struct slice text);
// columns.c
extern const struct columns_link COLUMNS_STORE;
void columns_admit_tabbed(const struct plan *p, struct vm_admission *a);
// The members of a column link. `decoration` follows, or `columns_no_decoration`.
#define COLUMNS_WITH(admission, publication)                                                                 \
    .store = &COLUMNS_STORE, .kind = support_held_kind, .flags = columns_flags, .state = columns_state,      \
    .admit = admission, .publish = publication,                                                              \
    .atoms = {atoms_none_room, atoms_none_paint, atoms_none_colour}
#endif
