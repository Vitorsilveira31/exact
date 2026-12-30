// contract/cli/src/declaration/json.rs
#include "../driver.h"

// json.rs:11-20
bool json_is_json(const struct json *ty) {
    struct slice t = {};
    json_is_text(ty, &t);
    t = slice_trim(t);
    for (;;) {
        struct slice inner;
        if (slice_strip_suffix(t, TEXT("[]"), &inner)) {
            t = inner;
        } else if (slice_strip_prefix(t, TEXT("option<"), &inner)) {
            t = slice_ends(inner, TEXT(">")) ? slice_to(inner, inner.length - 1) : inner;
        } else {
            return slice_starts(t, TEXT("json<")) && slice_ends(t, TEXT(">"));
        }
    }
}

// json.rs:23-38
bool json_holds(struct slice held) {
    held = slice_trim(held);
    struct slice inner;
    if (slice_strip_suffix(held, TEXT("[]"), &inner))
        return json_holds(inner);
    if (slice_strip_prefix(held, TEXT("option<"), &inner) && slice_ends(inner, TEXT(">")))
        return json_holds(slice_to(inner, inner.length - 1));
    bool enumerated = slice_starts(held, TEXT("enum<")) && slice_ends(held, TEXT(">"))
                      && !slice_contains(slice_from(held, 5), TEXT("<"));
    bool named = held.length > 0 && is_ascii_upper(held.at[0]);
    for (uint32_t i = 0; named && i < held.length; i++)
        named = is_ascii_alphanumeric(held.at[i]) || held.at[i] == '_';
    return enumerated || named || slice_in(held, "any", "number", "string", "bool");
}
