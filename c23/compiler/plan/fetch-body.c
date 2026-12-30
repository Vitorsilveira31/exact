// plan/src/fetch_body.rs
#include "plan.h"

// Whether a `{name}` in `template` names `name`: the text between a `{` and the next `}`, when no `{` comes first.
static bool fetch_body_names(struct slice template, struct slice name) {
    for (uint32_t open = 0; open < template.length; open++) {
        if (template.at[open] != '{')
            continue;
        uint32_t end = open + 1;
        while (end < template.length && template.at[end] != '{' && template.at[end] != '}')
            end++;
        if (end < template.length && template.at[end] == '}'
            && slice_equal(slice_range(template, open + 1, end), name))
            return true;
    }
    return false;
}

// fetch_body.rs:6-16
bool plan_fetch_body_carries(const struct plan *self, const struct fetches_row *row, struct slice name) {
    if (!slice_is(plan_str(self, row->body), "json"))
        return true;
    if (fetch_body_names(plan_str(self, row->url), name))
        return true;
    EACH (header, plan_fetch_parts(self, row->headers))
        if (fetch_body_names(header->second, name))
            return false;
    return true;
}
