// Match the contract's symbol names and the three 24-point SVGs in
// apps/duo-lab/assets/icons, with the same ink as the button caption.
static bool duo_symbol(cairo_t *cr, const char *name) {
    if (!strcmp(name, "symbol:icon.split")) {
        cairo_rectangle(cr, 3, 5, 18, 14);
        cairo_move_to(cr, 12, 5);
        cairo_line_to(cr, 12, 19);
    } else if (!strcmp(name, "symbol:icon.keyboard")) {
        cairo_rectangle(cr, 3, 6, 18, 12);
        cairo_stroke(cr);
        for (int y = 8; y <= 11; y += 3)
            for (int x = 5; x <= 17; x += 3) cairo_rectangle(cr, x, y, 2, 2);
        cairo_rectangle(cr, 7, 14, 10, 2);
        cairo_fill(cr);
    } else if (!strcmp(name, "symbol:icon.next")) {
        cairo_move_to(cr, 4, 12);
        cairo_line_to(cr, 20, 12);
        cairo_move_to(cr, 14, 6);
        cairo_line_to(cr, 20, 12);
        cairo_line_to(cr, 14, 18);
    } else if (!strcmp(name, "symbol:layers")) {
        cairo_move_to(cr, 2, 8);
        cairo_line_to(cr, 12, 3);
        cairo_line_to(cr, 22, 8);
        cairo_line_to(cr, 12, 13);
        cairo_close_path(cr);
        for (int y = 12; y <= 16; y += 4) {
            cairo_move_to(cr, 2, y);
            cairo_line_to(cr, 12, y + 5);
            cairo_line_to(cr, 22, y);
        }
    } else if (!strcmp(name, "symbol:document")) {
        cairo_move_to(cr, 5, 2);
        cairo_line_to(cr, 14, 2);
        cairo_line_to(cr, 19, 7);
        cairo_line_to(cr, 19, 22);
        cairo_line_to(cr, 5, 22);
        cairo_close_path(cr);
        cairo_move_to(cr, 14, 2);
        cairo_line_to(cr, 14, 7);
        cairo_line_to(cr, 19, 7);
        for (int y = 11; y <= 17; y += 3) {
            cairo_move_to(cr, 9, y);
            cairo_line_to(cr, 15, y);
        }
    } else if (!strcmp(name, "symbol:book")) {
        for (int sign = -1; sign <= 1; sign += 2) {
            cairo_move_to(cr, 12, 6);
            cairo_rel_curve_to(cr, sign * 2, -2, sign * 7, -2, sign * 10, -1);
            cairo_rel_line_to(cr, 0, 14);
            cairo_rel_curve_to(cr, -sign * 3, -1, -sign * 8, -1, -sign * 10, 1);
            cairo_close_path(cr);
        }
    } else if (!strcmp(name, "symbol:photo")) {
        cairo_rectangle(cr, 3, 4, 18, 16);
        cairo_move_to(cr, 4, 18);
        cairo_line_to(cr, 9, 13);
        cairo_line_to(cr, 12, 16);
        cairo_line_to(cr, 17, 11);
        cairo_line_to(cr, 21, 15);
        cairo_new_sub_path(cr);
        cairo_arc(cr, 8, 9, 1.6, 0, 2 * G_PI);
    } else return false;
    cairo_stroke(cr);
    return true;
}
