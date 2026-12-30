// layout/unit/src/lib.rs
#include "layout-unit.h"

const double FIT_ALLOWANCE = 1.0 / LAYOUT_UNIT_LAYOUT_UNIT_SCALE;

// lib.rs:17-19
bool layout_unit_fits(double used, double offer) {
    return used <= offer + FIT_ALLOWANCE;
}
