#ifndef COMPILER_WEB_INSTANCES_H
#define COMPILER_WEB_INSTANCES_H
#include "timers.h"

struct web_visit_context {
    struct web_scope row, arm;
};

bool web_visit_request(struct web_projection *page, uint32_t id, struct web_visit_context *visit,
                       struct slice *error);
bool web_visit_inputs(struct web_projection *page, struct web_timers *timers, struct slice *error);
bool web_root_initializers(struct web_projection *page, struct builder *out, struct slice *error);

bool web_instance_slot(const struct plan *plan, const struct web_scope *scope, uint32_t slot,
                       struct slice *local, struct slice *error);
bool web_keyed_scope(const struct plan *plan, const struct web_scope *scope);
struct slice web_result_frames(const struct web_projection *context);
void web_instances_child(struct web_timers *row, struct web_timers *parent, struct builder *nodes);
void web_instances_finish(struct web_timers *timers);
bool web_instance_mount(struct web_projection *context, struct web_scope *scope, struct web_timers *timers,
                        struct builder *values, struct slice guard, struct slice *error);
#endif
