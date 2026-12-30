#ifndef EXACT_SELECTION_CHECK_MOBILE_H
#define EXACT_SELECTION_CHECK_MOBILE_H
#include "../driver/driver.h"

struct slice check_mobile_hint(struct slice key);
bool check_engine_host(const struct plan *plan, const struct source_map *map, struct slice host,
                       struct slice *error, struct compile_error_list *errors);
void check_mobile_locations(const struct source_map *map, const struct plan *plan,
                            const struct admission_site_set *sites, struct compile_error *issue);
void check_mobile_warnings(const struct plan *plan, const struct source_map *map, struct slice host,
                           bool admitted, bool strict, struct compile_error_list *warnings);
bool check_mobile_host(struct plan *plan, const struct source_map *map, struct slice host, struct slice *error,
                       struct compile_error_list *errors);
#endif
