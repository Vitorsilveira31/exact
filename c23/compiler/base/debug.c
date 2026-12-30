// The `{:?}` text of types of common.h: what messages and tests show.
#include "common.h"

void u32_option_debug(struct builder *b, struct u32_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    put_format(b, "{}", x.value);
    put(b, TEXT(")"));
}

void slice_option_debug(struct builder *b, struct slice_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    put_text_debug(b, x.value);
    put(b, TEXT(")"));
}

void size_option_debug(struct builder *b, struct size_option x) {
    if (!x.some) {
        put(b, TEXT("None"));
        return;
    }
    put(b, TEXT("Some("));
    put_format(b, "{}", x.value);
    put(b, TEXT(")"));
}

void slice_bool_pair_list_debug(struct builder *b, struct slice_bool_pair_list x) {
    put(b, TEXT("["));
    for (size_t i = 0; i < x.count; i++) {
        if (i) put(b, TEXT(", "));
        slice_bool_pair_debug(b, x.at[i]);
    }
    put(b, TEXT("]"));
}

void slice_bool_pair_debug(struct builder *b, struct slice_bool_pair x) {
    put(b, TEXT("("));
    put_text_debug(b, x.first);
    put(b, TEXT(", "));
    put(b, x.second ? TEXT("true") : TEXT("false"));
    put(b, TEXT(")"));
}
