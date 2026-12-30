// engine/core-plan/src/inspection/events.rs
#include "../core-plan.h"

// events.rs:4-41
void events_inspect(const struct plan *p, struct core_plan_links links,
                    void (*record)(void *context, struct slice, size_t), void *context) {
    if (!(links.property_mask & LINKS_TIMERS))
        record(context, TEXT("timers.unlinked"), p->timers.count);
    EACH (timer, p->timers) {
        struct slice key;
        if (timer->frame)
            key = TEXT("completion.timers.frame");
        else if (timer->change)
            key = TEXT("completion.timers.change");
        else
            key = TEXT("completion.timers.interval_ms");
        record(context, key, 1);
    }
    record(context, TEXT("completion.module_events"), p->module_events.count);
    if (!theme_contextual(links)) {
        size_t ended = 0;
        EACH (sequence, p->sequences)
            if (sequence->ended.some)
                ended++;
        record(context, TEXT("completion.sequences.ended"), ended);
    }
    if (p->router.some) {
        uint32_t router = p->router.value;
        record(context, TEXT("routes.unlinked"), !links.routes.some ? 1 : 0);
        size_t writes = 0;
        EACH (write, p->writes)
            if (write->slot == router)
                writes++;
        record(context, TEXT("routes.navigation-effect"), writes);
    }
    EACH (route, p->routes) {
        struct slice pattern = plan_str(p, route->pattern);
        record(context, TEXT("routes.pattern.root"), slice_is(pattern, "/") ? 1 : 0);
        EACH (seg, slice_split(pattern, TEXT("/"))) {
            if (!seg->length)
                continue;
            struct slice key = slice_starts(*seg, TEXT(":")) ? TEXT("routes.pattern.parameter")
                                                             : TEXT("routes.pattern.literal");
            record(context, key, 1);
        }
    }
}
