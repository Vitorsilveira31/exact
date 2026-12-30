#ifndef COMPILER_SDUI_LEDGER_H
#define COMPILER_SDUI_LEDGER_H
#include "host.h"

bool sdui_begin_attempt(ExactSduiHost *host, struct u64_u64_pair widget);
void sdui_quarantine(ExactSduiHost *host, struct u64_u64_pair widget);
void sdui_bless(ExactSduiHost *host, struct u64_u64_pair widget);
#endif
