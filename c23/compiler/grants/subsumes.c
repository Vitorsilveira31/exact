// grants/src/subsumes.rs
#include "grants.h"

// subsumes.rs:9-12
bool subsumes_host_has_empty_label(struct slice host) {
    struct slice rest;
    struct slice trimmed = slice_strip_suffix(host, TEXT("."), &rest) ? rest : host;
    struct slice_list labels = slice_split(trimmed, TEXT("."));
    EACH (label, labels) {
        if (!label->length)
            return true;
    }
    return false;
}

// subsumes.rs:15-23
bool subsumes_host_strictly_under(struct slice host, struct slice suffix) {
    struct slice head;
    if (!slice_strip_suffix(host, suffix, &head))
        return false;
    return head.length > 1 && slice_ends(head, TEXT(".")) && !subsumes_host_has_empty_label(host)
           && !subsumes_host_has_empty_label(suffix);
}
