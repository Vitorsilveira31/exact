// engine/core-link/src/terminal.rs
#include "core-link.h"

// From terminal-2.c.
struct style_unit terminal_styles(void);
extern const struct source_links TERMINAL_DATA;

// terminal.rs:24-31
struct core_plan_links terminal(void) {
    struct core_plan_links links = links_dynamic(METRICS_COLUMN_TERMINAL);
    links.layout = terminal_driver_terminal;
    links.styles = BOX(terminal_styles());
    links.data = &TERMINAL_DATA;
    return links;
}
