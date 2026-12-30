// engine/core-engine/src/viewport/owner.rs
#include "../core-engine.h"

// owner.rs:324-330
bool core_engine_core_engine_set_grouped_card_floor(bool data, bool edits, bool routes, uint32_t select,
                                                    struct core_engine_core_engine *self, float points,
                                                    struct slice *error) {
    (void)data;
    (void)edits;
    (void)routes;
    (void)select;
    int32_t units;
    struct core_fault refusal = {};
    if (!points_point_units(points, &units, &refusal)) {
        *error = TEXT("invalid grouped list margin");
        return false;
    }
    self->host.grouped_card_floor = (struct i32_option){true, units};
    return true;
}
