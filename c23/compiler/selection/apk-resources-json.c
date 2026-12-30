#include "apk-resources-json.h"
#include "../base/json-reader.h"

// Reading the two fields separately also rejects repeated fields, as the typed receipt does.
bool apk_read_inventory(struct slice text, struct json *out, struct slice *error) {
    struct json_reader reader = {.text = text, .depth = JSON_DEPTH - 1, .bytes = true, .error = error};
    *out = json_object();
    for (unsigned i = 0; i < 2; i++) {
        if (json_skip(&reader) != (i ? ',' : '{'))
            return json_refuse_next(&reader, "expected the resource inventory fields");
        reader.at++;
        if (json_skip(&reader) != '"')
            return json_refuse_next(&reader, "expected an inventory field name");
        reader.at++;
        struct slice key;
        TRY(json_read_string(&reader, &key));
        if (!slice_in(key, "modules", "files") || json_get(out, key))
            return json_refuse(&reader, "unknown or repeated inventory field");
        if (json_skip(&reader) != ':')
            return json_refuse_next(&reader, "expected `:`");
        reader.at++;
        struct json value;
        TRY(json_read_value(&reader, &value));
        json_set(out, key, value);
    }
    if (json_skip(&reader) != '}')
        return json_refuse_next(&reader, "expected end of resource inventory");
    reader.at++;
    return json_skip(&reader) < 0 || json_refuse_next(&reader, "trailing characters");
}
