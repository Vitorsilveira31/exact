// engine/api/src/viewport.rs
#include "api.h"

// viewport.rs:38-44
struct viewport_controller_margins viewport_controller_margins_from_f32_x2(struct f32_x2 arg0) {
    return (struct viewport_controller_margins){
        .left = arg0.at[0], .right = arg0.at[1], .first_section_top = 0.};
}
