// engine/stdlib/src/unicode.rs
#include "stdlib.h"
#include "../../engine/unicode.h"


// unicode.rs:20-28
struct unicode_form_option unicode_form_from_name(struct slice name) {
    if (slice_is(name, "NFC"))
        return (struct unicode_form_option){true, UNICODE_FORM_NFC};
    if (slice_is(name, "NFD"))
        return (struct unicode_form_option){true, UNICODE_FORM_NFD};
    if (slice_is(name, "NFKC"))
        return (struct unicode_form_option){true, UNICODE_FORM_NFKC};
    if (slice_is(name, "NFKD"))
        return (struct unicode_form_option){true, UNICODE_FORM_NFKD};
    return (struct unicode_form_option){};
}

// unicode.rs:33-50
struct slice_option unicode_normalize(struct slice text, enum unicode_form form, size_t max_bytes) {
    // The enum of the forms has the same order as the engine's.
    struct slice out = normalized(text, (enum normal_form)form);
    if (out.length > max_bytes)
        return (struct slice_option){};
    return (struct slice_option){true, out};
}

// unicode.rs:54-70
struct slice_option unicode_fold_accents(struct slice text, size_t max_bytes) {
    struct slice out = without_accents(text);
    if (out.length > max_bytes)
        return (struct slice_option){};
    return (struct slice_option){true, out};
}

// unicode.rs:73-76
bool unicode_is_ideographic(struct slice text) {
    for (uint32_t offset = 0; offset < text.length;)
        if (is_ideographic(next_code_point(text, &offset)))
            return true;
    return false;
}

// unicode.rs:78-87
struct slice_option unicode_collect_bounded(struct scalar_list chars,
                                                                    size_t max_bytes) {
    struct builder out = {};
    size_t length = 0;
    EACH (c, chars) {
        size_t bytes = character_length(*c);
        if (length + bytes > max_bytes)
            return (struct slice_option){};
        length += bytes;
        put_code_point(&out, *c);
    }
    return (struct slice_option){true, built(&out)};
}
