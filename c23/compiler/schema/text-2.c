// kernel/schema/src/text.rs
#include "schema.h"

// text.rs:494-501
struct text_run text_run_new(struct slice text, struct schema_text_text_style style) {
    return (struct text_run){.text = text, .style = style, .inline_ = {}, .edges = {}};
}
