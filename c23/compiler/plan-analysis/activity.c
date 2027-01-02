#include "activity.h"
#include "../../engine/number.h"

static uint32_t digit_count(uint64_t value) {
    uint32_t count = 1;
    while (value >= 10) {
        value /= 10;
        count++;
    }
    return count;
}

static uint32_t number_bound(const struct json *number) {
    double value;
    json_is_f64(number, &value);
    uint32_t bytes = json_print(json_f64(value)).length;
    if (number->kind != JSON_DOUBLE) {
        uint32_t original = json_print(*number).length;
        if (original > bytes)
            bytes = original;
    }
    if (value != 0 && (fabs(value) < 1e-4 || fabs(value) > 0x1p53)) {
        int point;
        uint64_t digits = shortest_digits(fabs(value), true, &point);
        while (digits && digits % 10 == 0)
            digits /= 10;
        uint32_t significant = digit_count(digits);
        uint32_t exponent = digit_count(point < 1 ? 1 - point : point - 1);
        uint32_t swift = is_negative(value) + significant + (significant > 1)
                         + 2 + (exponent < 2 ? 2 : exponent);
        if (swift > bytes)
            bytes = swift;
    }
    return bytes > 24 ? 24 : bytes;
}

static uint64_t string_bound(struct slice text) {
    uint64_t bytes = 2;
    for (uint32_t i = 0; i < text.length; ++i) {
        unsigned char c = text.at[i];
        if (c == '"' || c == '\\' || c == '/' || c == '\b' || c == '\t'
            || c == '\n' || c == '\f' || c == '\r')
            bytes += 2;
        else if (c < 0x20)
            bytes += 6;
        else if (c == 0xe2 && text.length - i >= 3 && (uint8_t)text.at[i + 1] == 0x80
                 && ((uint8_t)text.at[i + 2] == 0xa8 || (uint8_t)text.at[i + 2] == 0xa9)) {
            bytes += 6;
            i += 2;
        } else
            bytes++;
    }
    return bytes;
}

static uint64_t encoded_bound(const struct json *value) {
    uint64_t bytes = 2;
    switch (value->kind) {
    case JSON_NULL: return 4;
    case JSON_BOOL: return value->boolean ? 4 : 5;
    case JSON_UNSIGNED:
    case JSON_SIGNED:
    case JSON_DOUBLE: return number_bound(value);
    case JSON_STRING: return string_bound(value->string);
    case JSON_ARRAY:
        EACH (item, value->array)
            bytes += (item != value->array.at) + encoded_bound(item);
        return bytes;
    case JSON_OBJECT:
        EACH (field, value->object)
            bytes += (field != value->object.at) + string_bound(field->key) + 1
                     + encoded_bound(&field->value);
        return bytes;
    }
    UNREACHABLE("invalid activity JSON");
}

uint64_t activity_payload_bytes(struct slice kind, struct slice generation, struct slice shape,
                                const struct json *state) {
    struct json attributes = OBJECT({TEXT("kind"), json_text(kind)},
                                    {TEXT("generation"), json_text(generation)},
                                    {TEXT("shape"), json_text(shape)});
    struct json content = OBJECT({TEXT("shape"), json_text(shape)}, {TEXT("state"), *state});
    return encoded_bound(&attributes) + encoded_bound(&content);
}
