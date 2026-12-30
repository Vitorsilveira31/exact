#ifndef COMPILER_WEB_TIMERS_H
#define COMPILER_WEB_TIMERS_H
#include "projection.h"

struct web_clock;
struct web_initial_checks;

struct web_timers {
    struct builder script, initial, begin, prepare, release;
    bool elapsed, active, conditional, dynamic_slots, development;
    struct web_timers *root;
    struct builder *factory;
    uint32_t next_slot;
    struct u32_list *owned;
    struct web_initial_checks *initial_checks;
    struct web_clock *clock;
    bool (*depends)(struct web_projection *, struct plan_code, bool);
    bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *, struct slice *);
};

struct web_reads {
    struct u32_set slots;
    bool replies;
};

bool web_evaluate_tracking(struct web_projection *context, struct plan_code code,
                           struct plan_value *value, struct web_reads *reads, struct slice *error);

bool web_timers_prepare(struct web_projection *context, struct web_timers *timers,
                        struct u32_set *writable,
                        bool (*depends)(struct web_projection *, struct plan_code, bool),
                        bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *,
                                       struct slice *),
                        struct slice *error);
bool web_timers_mount(struct web_projection *context, struct web_timers *timers, uint32_t def,
                      uint32_t base, struct slice guard, struct builder *values, struct slice *error);
bool web_timers_finish(struct web_timers *timers, struct slice *error);
#endif
