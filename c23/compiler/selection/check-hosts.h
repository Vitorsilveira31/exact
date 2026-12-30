#ifndef EXACT_SELECTION_CHECK_HOSTS_H
#define EXACT_SELECTION_CHECK_HOSTS_H
#include "../base/common.h"

void check_configured(struct slice path, struct slice source, struct json_list *findings, int *status);
#endif
