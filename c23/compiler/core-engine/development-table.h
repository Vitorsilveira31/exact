// contract/cli/src/development_table.rs
#pragma once
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
bool dev_read_table(struct u8_list bytes, struct u8_list plan, struct development_table *out,
                    struct slice *error);
#endif
