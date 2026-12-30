// android/tool/src/native_views/{channels,push}.rs and contract/cli/src/manifest/channels.rs
#include "apk-stage-record.h"
#include "apk-providers.h"
#include "apk-stage-activity.h"
#include "../base/file.h"

#define SETTINGS "google-services.json"
#define PACKAGE "exact.modules.exact_notifications"

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static struct slice field(const struct json *row, struct slice key) {
    struct json value = json_member(row, key);
    return value.kind == JSON_STRING ? value.string : TEXT("");
}

static bool sound_file(struct slice app, struct slice path, struct u8_list *bytes, struct slice *error) {
    struct file_error io;
    struct slice file, root;
    if (!path_canonical(path_join(app, path), &file, &io))
        return refuse(error, format("cannot be read: {}", io.text));
    if (!path_canonical(app, &root, &io))
        return refuse(error, io.text);
    if (!path_starts_with(file, root))
        return refuse(error, TEXT("is outside the app's folder"));
    if (!file_read(file, bytes, &io))
        return refuse(error, format("cannot be read: {}", io.text));
    return true;
}

static bool channel_sound(struct slice app, struct slice res, struct slice id, struct slice path,
                          struct slice *name, struct slice *error) {
    struct u8_list bytes;
    if (!sound_file(app, path, &bytes, error))
        return refuse(error, format("app.json: the sound {:?} {}", path, *error));
    // Android stores the resource name, so replacing the sound must preserve it.
    struct u8_x32 hash = sha256(id);
    *name = format("exact_sound_{}", hex_text(hash.at, 8));
    struct slice raw = path_join(res, TEXT("raw"));
    struct file_error io;
    if (!directory_make_all(raw, &io))
        return refuse(error, io.text);
    struct slice extension = path;
    slice_rsplit_once(path, TEXT("."), nullptr, &extension);
    return apk_stage_write(raw, format("{}.{}", *name, extension), text_of_bytes(bytes), error);
}

bool apk_stage_notifications(struct slice app, struct slice dir, struct slice_option strings, struct slice *arg,
                             struct slice *error) {
    struct manifest manifest;
    TRY(android_manifest(app, &manifest, error));
    struct json host = json_member(&manifest.json, TEXT("host"));
    struct json android = json_member(&host, TEXT("android"));
    struct json rows = json_member(&android, TEXT("notificationChannels"));
    struct slice res = path_join(dir, TEXT(".sounds"));
    struct slice_list channels = {};
    struct slice_set seen = {};
    if (rows.kind == JSON_ARRAY) {
        EACH (row, rows.array) {
            struct slice id = field(row, TEXT("id")), importance = field(row, TEXT("importance"));
            if (!slice_set_add(&seen, id))
                return refuse(error, format("app.json: host.android.notificationChannels declares {:?} twice", id));
            uint8_t level = slice_is(importance, "min") ? 1 : slice_is(importance, "low") ? 2
                          : slice_is(importance, "high") ? 4 : 3;
            struct slice key, name;
            TRY(apk_stage_literal(id, &key, error));
            TRY(apk_stage_literal(field(row, TEXT("name")), &name, error));
            struct slice_list values = TEXTS(key, name, format("{}", level));
            struct json sound = json_member(row, TEXT("sound"));
            if (sound.kind == JSON_STRING) {
                struct slice resource, quoted;
                TRY(channel_sound(app, res, id, sound.string, &resource, error));
                TRY(apk_stage_literal(resource, &quoted, error));
                PUSH(&values, quoted);
            }
            PUSH(&channels, format(PACKAGE ".ReminderChannel({})", slice_join(values, TEXT(", "))));
        }
    }
    if (strings.some) {
        struct slice values = path_join(res, TEXT("values"));
        struct file_error io;
        if (!directory_make_all(values, &io))
            return refuse(error, io.text);
        TRY(apk_stage_write(values, TEXT("strings.xml"), strings.value, error));
    }
    *arg = channels.count ? format("listOf({})", slice_join(channels, TEXT(", "))) : TEXT("");
    return true;
}

static bool plain(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++) {
        char c = value.at[i];
        if (!is_ascii_alphanumeric(c) && c != '-' && c != '.' && c != '_' && c != ':')
            return false;
    }
    return value.length != 0;
}

bool apk_push_settings(struct slice app, struct slice package, struct slice *xml, struct slice *error) {
    struct slice add = format("Add the Android app {} to your Firebase project and save its " SETTINGS
                              " beside app.json.", package);
    struct u8_list text;
    struct file_error io;
    if (!file_read(path_join(app, TEXT(SETTINGS)), &text, &io))
        return refuse(error, format("Push on Android needs " SETTINGS ": {}. {}", io.text, add));
    struct json file;
    if (!json_parse(text_of_bytes(text), &file, error))
        return refuse(error, format(SETTINGS ": {}. {}", *error, add));
    struct json clients = json_member(&file, TEXT("client"));
    const struct json *client = nullptr;
    if (clients.kind == JSON_ARRAY) {
        EACH (candidate, clients.array) {
            struct json info = json_member(candidate, TEXT("client_info"));
            struct json android = json_member(&info, TEXT("android_client_info"));
            if (slice_equal(field(&android, TEXT("package_name")), package)) {
                client = candidate;
                break;
            }
        }
    }
    if (!client)
        return refuse(error, format(SETTINGS " has no client for {}. {}", package, add));
    struct json info = json_member(client, TEXT("client_info")), keys = json_member(client, TEXT("api_key"));
    struct json project = json_member(&file, TEXT("project_info"));
    const struct json *key = json_at(&keys, 0);
    struct slice_slice_pair_list values = LIST_OF(struct slice_slice_pair_list,
        {TEXT("google_app_id"), field(&info, TEXT("mobilesdk_app_id"))},
        {TEXT("google_api_key"), key ? field(key, TEXT("current_key")) : TEXT("")},
        {TEXT("gcm_defaultSenderId"), field(&project, TEXT("project_number"))},
        {TEXT("project_id"), field(&project, TEXT("project_id"))});
    struct builder out = {};
    put(&out, TEXT("<resources>"));
    EACH (item, values) {
        if (!plain(item->second))
            return refuse(error, format(SETTINGS " has no valid {} for {}. Download the file again.", item->first, package));
        put_format(&out, "<string name=\"{}\" translatable=\"false\">{}</string>", item->first, item->second);
    }
    put(&out, TEXT("</resources>"));
    *xml = built(&out);
    return true;
}

bool apk_push_sources(struct slice dir, struct slice channels, struct slice *error) {
    TRY(apk_stage_write(dir, TEXT("PushProvider.kt"), apk_push_source(), error));
    struct slice source = format("package " PACKAGE "\n\ninternal val pushChannels: List<ReminderChannel> = {}\n",
                                 channels.length ? channels : TEXT("emptyList()"));
    return apk_stage_write(dir, TEXT("PushChannels.kt"), source, error);
}
