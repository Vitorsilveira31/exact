// forma/src/budget.rs
#include "forma.h"

// budget.rs:24-30
// Whether a spend found the budget too short (not merely spent to 0).
[[maybe_unused]] static thread_local bool OVER;
