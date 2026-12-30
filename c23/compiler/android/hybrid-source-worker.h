#ifndef EXACT_ANDROID_HYBRID_SOURCE_WORKER_H
#define EXACT_ANDROID_HYBRID_SOURCE_WORKER_H
#include "hybrid-ibex.h"
#include "../apps/source.h"

void *hybrid_worker_start(app_query *query, void (*wake)(void *), void *context);
void hybrid_worker_pump(void *provider, struct hybrid_session *session, uint64_t now_ms);
void hybrid_worker_close(void *provider);
#endif
