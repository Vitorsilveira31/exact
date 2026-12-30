// apps/caltrain/data/src/map.rs
#ifndef EXACT_APPS_CALTRAIN_MAP_H
#define EXACT_APPS_CALTRAIN_MAP_H

#include "source.h"
#include "../canvas/canvas.h"

#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
enum caltrain_fill { CALTRAIN_INITIAL, CALTRAIN_LINE, CALTRAIN_TRAIN };
struct caltrain_recorder {
    enum caltrain_fill fill;
};
bool caltrain_record_2d(struct caltrain_recorder *recorder, bool p3, struct slice surface,
                        struct plan_value_list args, double width, double height, struct list_writer *out,
                        struct slice *error);
// A complete EC2D recording. The clock in args triggers the next draw.
bool caltrain_draw_2d(struct slice surface, struct plan_value_list args, double width, double height,
                      struct list_writer *out, struct slice *error);
#endif
#endif
