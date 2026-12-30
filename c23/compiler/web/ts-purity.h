#ifndef COMPILER_WEB_TS_PURITY_H
#define COMPILER_WEB_TS_PURITY_H
#include "ts-esm.h"
#include "../driver/sources/ts-source.h"

#if CONTRACT_TS_IMPORTS
bool web_ts_admit(struct ts_tokens t, bool entry, struct web_ts_grants *grants,
                  struct slice_set *exports, struct slice *error);
#endif
#endif
