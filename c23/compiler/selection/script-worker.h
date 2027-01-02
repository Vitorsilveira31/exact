#ifndef EXACT_SELECTION_SCRIPT_WORKER_H
#define EXACT_SELECTION_SCRIPT_WORKER_H

#include "script-module.h"

struct script_worker;
bool script_worker_start(struct script_worker **out, struct script_module *module,
                         const struct api_call_data_capability *call, struct slice *error);
bool script_worker_next(struct script_worker *worker, const struct api_reply *answer,
                        struct api_work_data_capability *request, struct api_reply *result,
                        bool *done, struct slice *error);
void script_worker_close(struct script_worker *worker);

#endif
