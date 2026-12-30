#ifndef EXACT_SELECTION_CHECK_H
#define EXACT_SELECTION_CHECK_H
#include "../base/common.h"

int check_contract(int argc, char **argv);
int check_one_host(struct slice host, struct slice path, struct slice source, bool strict, struct json_list *findings);
#endif
