// engine/core-link/src/terminal.rs
#include "core-link.h"

// links.rs:214-219 with COLUMN = 5
static struct computed_declaration_option parse_terminal(const struct plan *plan, struct bindings_row binding,
                                                         const struct plan_value *value) {
    return links_parse_in(5, plan, binding, value);
}

// terminal.rs:8-14
// Built at run time: DYNAMIC_STYLES and TERMINAL_LINK are not constant expressions.
struct style_unit terminal_styles(void) {
    struct style_unit styles = DYNAMIC_STYLES;
    styles.grid = (struct grid_link_option){true, TERMINAL_LINK};
    styles.typography = terminal_with_typography;
    styles.parse = parse_terminal;
    styles.line_height = (struct line_heights_option){true, line_heights_with_theme(parse_terminal)};
    return styles;
}

// terminal.rs:16-18
const struct source_links TERMINAL_DATA = {
    .viewport = viewport_project,
    .terminal_surface = terminal_surface_project,
    .members = LINK_MEMBERS_CALLS,
    .visit_inputs = visits_frame,
    .paginated = true,
    .failures = true,
    .mutation_owners = true,
    .lower = link_lower,
    .sends = true,
    .calls = true,
    .schedule = true,
};
