#ifndef EXACT_ANDROID_HYBRID_APP_HTTP_H
#define EXACT_ANDROID_HYBRID_APP_HTTP_H
#include "hybrid.h"

#if EXACT_APP_HTTP
void hybrid_close_app_http(struct hybrid_session *s);
bool hybrid_send_app_http(struct hybrid_session *s, const struct api_call_data_capability *call,
                          uint64_t activation);
bool hybrid_drain_app_http(struct hybrid_session *s);
bool hybrid_complete_app_http(struct hybrid_session *s, uint64_t module,
                              const struct u8_list_api_call_failure_result *result);
#endif
#endif
