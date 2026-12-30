// forma/src/budget.rs
#include "forma.h"

// budget.rs:24-30
// The work left in this import's budget.
thread_local uint64_t LEFT;

// budget.rs:24-30
// The budget this import began with, for the refusal's words.
thread_local uint64_t BUDGET_LIMIT;

// budget.rs:24-30
// The depth of nested imports.
thread_local uint32_t BUDGET_DEPTH;

// budget.rs:24-30
// Whether a spend found the budget too short (not merely spent to 0).
[[maybe_unused]] static thread_local bool budget_over;
