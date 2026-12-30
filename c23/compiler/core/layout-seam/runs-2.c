// engine/core/src/layout_seam/runs.rs
#include "../core.h"

#if EXACT_HOST_APPKIT
static bool runs_any_ascii_space(struct owned_text_run_list runs) {
    for (uint32_t i = 0; i < runs.count; i++)
        for (size_t j = 0; j < runs.at[i].text.length; j++)
            if (is_ascii_space((uint8_t)runs.at[i].text.at[j]))
                return true;
    return false;
}

// runs.rs:392-443
// The native measure callback takes one whitespace mode per paragraph. Resolve
// its runs here on Tier 1, leaving source strings and Tier 2 offsets intact.
struct typography_rows_slice_list_pair runs_mac_measure_text(struct owned_text_run_list runs,
                                                             struct typography_rows paragraph) {
    const uint8_t PRE_LINE = 3;
    if (!runs_any_ascii_space(runs))
        return (struct typography_rows_slice_list_pair){paragraph, {}};
    LIST(run_builders, struct builder);
    struct run_builders result = {};
    struct size_option pending = {};
    bool after_cr = false;
    bool at_start = true;
    for (uint32_t i = 0; i < runs.count; i++) {
        const struct owned_text_run *run = &runs.at[i];
        bool preserve = run->whitespace == WHITE_SPACE_PRE || run->whitespace == WHITE_SPACE_PRE_WRAP;
        bool lines = preserve || run->whitespace == PRE_LINE;
        PUSH(&result, (struct builder){});
        for (uint32_t offset = 0; offset < run->text.length;) {
            uint32_t ch = next_code_point(run->text, &offset);
            bool pair = after_cr && ch == '\n';
            after_cr = ch == '\r';
            if (pair)
                continue;
            if (lines && (ch == '\r' || ch == '\n')) {
                pending = (struct size_option){};
                put_byte(&result.at[i], '\n');
                at_start = true;
            } else if (!preserve && is_ascii_space(ch)) {
                if (!at_start && !pending.some)
                    pending = (struct size_option){true, i};
            } else {
                struct size_option previous = TAKE(&pending);
                if (previous.some)
                    put_byte(&result.at[previous.value], ' ');
                put_code_point(&result.at[i], ch);
                at_start = false;
            }
        }
    }
    // Keep the paragraph's wrapping and clamp, but never trim a run again.
    if (paragraph.whitespace == WHITE_SPACE_NOWRAP)
        paragraph.clamp = 1;
    if (paragraph.whitespace == WHITE_SPACE_NOWRAP || paragraph.whitespace == WHITE_SPACE_PRE)
        paragraph.whitespace = WHITE_SPACE_PRE;
    else
        paragraph.whitespace = WHITE_SPACE_PRE_WRAP;
    struct slice_list texts = {};
    for (uint32_t i = 0; i < result.count; i++)
        PUSH(&texts, built(&result.at[i]));
    return (struct typography_rows_slice_list_pair){paragraph, texts};
}
#endif
