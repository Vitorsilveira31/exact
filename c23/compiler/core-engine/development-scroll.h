// engine/core-engine/src/development/authored_scroll.rs
#pragma once
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
struct dev_followed {
    uint32_t ticket;
    struct slice outcome;
    struct slot_id_list under_way;
};
LIST(dev_followed_list, struct dev_followed);

bool dev_scroll_bound(const struct plan *plan);
void dev_apply_authored_offsets(struct core_engine_core_engine *self);
void dev_reveal_rows(struct core_engine_core_engine *self, struct dev_followed_list *followed);
bool dev_reveal_elements(struct core_engine_core_engine *self, struct slice_plan_value_list_pair_list commands,
                         struct dev_followed_list *followed, struct api_write_list *writes, enum verdict *error);
struct u32_list dev_scrollable(struct core_engine_core_engine *self);
struct u32_f64_x2_pair_list dev_scroll_offsets(struct core_engine_core_engine *self);
#endif
