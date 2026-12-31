#ifndef EXACT_SELECTION_CHECK_H
#define EXACT_SELECTION_CHECK_H
#include "../base/common.h"

int check_contract(int argc, char **argv);
int check_one_host(struct slice host, struct slice path, struct slice source, bool strict, struct json_list *findings);
// The language server's check: the no-host run, then each named host with host-only
// findings merged under their names, over the editor's open buffers.
void check_lsp_hosts(struct slice_list hosts, struct slice path, struct slice source,
                     const struct slice_slice_map *overlays, struct json_list *findings,
                     struct slice_list *read_files);
#endif
