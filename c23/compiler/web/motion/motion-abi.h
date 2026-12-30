#ifndef WEB_MOTION_ABI_H
#define WEB_MOTION_ABI_H
#include "../../motion/host-style.h"
#include "../../../engine/heap.h"

#define MOTION_EXPORT(name) __attribute__((export_name(#name)))
struct f64_list *motion_ops(void);
#endif
