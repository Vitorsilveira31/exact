// markdown/src/block.rs
#include "markdown.h"

// Whether any line could open a fence outside a table or code block.
// block.rs:329-332
bool block_has_fence_marker(struct slice source) {
    bool marker = slice_contains(source, TEXT("```")) || slice_contains(source, TEXT("~~~"));
    if (!marker)
        return false;
    struct slice_list lines = slice_lines(source);
    EACH (line, lines)
        if (block_fence(*line).some)
            return true;
    return false;
}
