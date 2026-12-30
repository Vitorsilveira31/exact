// Balanced line selection (LLP 1186 §5.5).
#ifndef COMPILER_TEXT_BALANCE_H
#define COMPILER_TEXT_BALANCE_H
#include "../layout-unit/layout-unit.h"
#include "../layout/layout.h"
#include "../text/text.h"

// Indices address the caller's break opportunities, including zero and the paragraph end. The
// measurement callback accounts for hanging spaces, tabs and discretionary hyphens.
struct text_balance_balance {
    struct size_list greedy;
    double width;
    size_t count;
    struct f64_list previous;
    struct f64_list current;
    struct size_list_list parents;
    size_t line;
    size_t end;
    size_t start;
    size_t chunk_remaining;
    bool measuring;
};

#include "support.h"

// ---- text/balance/src/lib.rs -------------------------------------------------------------------

struct text_balance_balance text_balance_balance_new(size_t opportunities, struct size_list greedy, struct layout_unit width, size_t max_lines);
// Construct the optional search used by a paragraph's checkpointed line cursor.
struct balance_search *text_balance_search(size_t opportunities, struct size_list greedy, struct layout_unit width, size_t max_lines);
struct size_list_option text_balance_balance_poll(struct text_balance_balance *self, struct job_budget *budget, struct f64_option (*measure)(void *context, size_t, size_t, struct job_budget *), void *context);
#endif
