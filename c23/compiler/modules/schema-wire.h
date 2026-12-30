#ifndef MODULES_SCHEMA_WIRE_H
#define MODULES_SCHEMA_WIRE_H
#include "modules.h"
#include "../base/serde.h"

// The declaration export and the per-slice projection serialize the same schema values.
extern const struct serde_type module_wire_type, module_wire_grants, module_wire_view, module_wire_stream;
#endif
