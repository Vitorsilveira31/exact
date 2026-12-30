// contract/cli/src/terminal.rs
#include "driver.h"

// terminal.rs:69-71
struct slice terminal_no_middle_ellipsis(struct slice target) {
    return format("`{}` cannot shorten the middle of a line. Give the part that has to stay, such as a file "
                  "name, a `text` of its own, or write `text-overflow=\"ellipsis\"`.",
                  target);
}

// terminal.rs:74-76
struct slice terminal_no_concentric_corner(struct slice target) {
    return format(
        "`{}` cannot fit a corner to the box around it. Write the radius of that box less the distance "
        "between the two edges, such as `border-radius=16` in a card with `border-radius=24 padding=8`.",
        target);
}

// terminal.rs:79-81
struct slice terminal_no_line_gap(struct slice target) {
    return format(
        "`{}` cannot put room between lines that keep their height. Write a height for every line, such "
        "as `line-height=1.5`.",
        target);
}
