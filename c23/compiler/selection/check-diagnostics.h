#ifndef EXACT_SELECTION_CHECK_DIAGNOSTICS_H
#define EXACT_SELECTION_CHECK_DIAGNOSTICS_H
#include "../driver/driver.h"

struct slice check_display_path(struct slice file);
void check_diagnostic_details(const struct check_diagnostic *diagnostic, const struct check_report *report,
                              struct json *finding, struct json_list *holes);
#endif
