// contract/lower/src/theme/retained.rs
#include "../lower.h"

// retained.rs:25-66
struct scan_said retained_scan(struct lower_cx *cx, const struct ast_file *file,
                               const struct ast_component *root, const struct design *design,
                               struct rows_declared *declared, struct typing (*typing)(void *context),
                               void *context, struct u32_u8_pair_set declaration_arms,
                               struct ast_attr_list carried_rows) {
    if (!cx->keep_design_scan)
        return scan_read_bind_lite(file, root, design);
    // The expansion is scanned independently of the design, but for the rows
    // `var_tokens::carry` wrote by its token names. Fonts are read anew:
    // a changed font file can change a row's font checks without moving
    // the program whose types the driver validated.
    struct typing typed = typing(context);
    struct slice_declared_view_map views = native_typed_declarations(cx);
    struct design_scan_option offered = TAKE(&cx->design_scan);
    struct design_scan scan;
    if (offered.some && rows_declared_equal(offered.value.declared, declared)
        && slice_declared_view_map_equal(offered.value.views, views)
        && ast_attr_list_equal(offered.value.carried_rows, carried_rows)) {
        scan = offered.value;
    } else {
        struct scan_read read = scan_read_of(cx, file, root, declared, &typed, declaration_arms);
        struct lower_rows_row_list rows = rows_grouped(TAKE(&read.rows));
        scan = (struct design_scan){declared, views, ast_attr_list_clone(carried_rows), read, rows};
    }
    if (!lower_cx_stops_at_refusal(cx)) {
        cx->rows = lower_rows_row_list_clone(scan.rows);
        cx->left = left_clone(&scan.read.left);
    }
    struct scan_said said = scan_read_bind(&scan.read, design);
    cx->design_scan = (struct design_scan_option){true, scan};
    return said;
}
