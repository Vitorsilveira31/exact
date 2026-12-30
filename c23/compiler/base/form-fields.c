// The fields of an `application/x-www-form-urlencoded` query, as the form_urlencoded crate (1.2) decodes them.
#include "outside.h"
#include "base.h"

// Decodes `+` as a space, then the `%XX` escapes. A `%` that is not followed by two hex digits stays.
static struct slice decode_component(struct slice text) {
    uint8_t *bytes = allocate(text.length);
    uint32_t count = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t byte = (uint8_t)text.at[i];
        if (byte == '+') {
            bytes[count++] = ' ';
        } else if (byte == '%' && i + 2 < text.length && hex_digit((uint8_t)text.at[i + 1]) >= 0
                   && hex_digit((uint8_t)text.at[i + 2]) >= 0) {
            bytes[count++] =
                (uint8_t)(hex_digit((uint8_t)text.at[i + 1]) * 16 + hex_digit((uint8_t)text.at[i + 2]));
            i += 2;
        } else {
            bytes[count++] = byte;
        }
    }
    return lossy_utf8((const char *)bytes, count);
}

struct slice_slice_pair_list form_fields(struct slice query) {
    struct slice_slice_pair_list fields = {};
    struct slice rest = query;
    while (rest.length) {
        uint32_t amp = slice_find(rest, TEXT("&"), 0);
        struct slice sequence = amp == NONE ? rest : slice_to(rest, amp);
        rest = slice_from(rest, amp == NONE ? rest.length : amp + 1);
        if (!sequence.length) continue;
        struct slice name = sequence, value = {sequence.at + sequence.length, 0};
        uint32_t equals = slice_find(sequence, TEXT("="), 0);
        if (equals != NONE) {
            name = slice_to(sequence, equals);
            value = slice_from(sequence, equals + 1);
        }
        PUSH(&fields, ((struct slice_slice_pair){decode_component(name), decode_component(value)}));
    }
    return fields;
}
