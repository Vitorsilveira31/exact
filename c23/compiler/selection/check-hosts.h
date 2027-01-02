#ifndef EXACT_SELECTION_CHECK_HOSTS_H
#define EXACT_SELECTION_CHECK_HOSTS_H
#include "../base/common.h"

struct slice_list check_configured_hosts(struct slice path);
void check_configured(struct slice_list hosts, struct slice path, struct slice source,
                      struct json_list *findings, int *status);
#endif
