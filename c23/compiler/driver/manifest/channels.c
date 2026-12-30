// contract/cli/src/manifest/channels.rs
#include "../driver.h"

static struct json_ref_list manifest_channel_rows(const struct manifest *self);

// channels.rs:19-22
static struct json_ref_list manifest_channel_rows(const struct manifest *self) {
    struct json host = json_member(&self->json, TEXT("host"));
    struct json android = json_member(&host, TEXT("android"));
    struct json rows = json_member(&android, TEXT("notificationChannels"));
    struct json_ref_list out = {};
    struct json_list *items = json_is_array(&rows);
    if (items) {
        EACH (item, *items)
            PUSH(&out, item);
    }
    return out;
}

// channels.rs:24-26
struct slice_list manifest_channel_ids(const struct manifest *self) {
    struct slice_list ids = {};
    struct json_ref_list rows = manifest_channel_rows(self);
    EACH (row, rows) {
        struct json id = json_member(*row, TEXT("id"));
        struct slice text = {};
        if (json_is_text(&id, &text))
            PUSH(&ids, text);
    }
    return ids;
}
