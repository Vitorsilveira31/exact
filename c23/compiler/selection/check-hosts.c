// cli/src/ops/check.rs
#include "check-hosts.h"
#include "check.h"
#include "../driver/driver.h"
#include "../lower/lower.h"

struct host_finding {
    struct json diagnostic;
    struct slice_list names;
};
LIST(host_findings, struct host_finding);

struct slice_list check_configured_hosts(struct slice path) {
    struct slice_option file = path_file_name(path);
    if (!file.some || !slice_is(file.value, "app.contract"))
        return (struct slice_list){};
    struct slice_option parent = path_parent(path);
    struct manifest manifest;
    struct slice error;
    if (!parent.some || !manifest_read(parent.value.length ? parent.value : TEXT("."), &manifest, &error))
        return (struct slice_list){};
    struct json host = json_member(&manifest.json, TEXT("host"));
    struct slice_list names = TEXTS(TEXT("ios"), TEXT("macos"), TEXT("android"),
                                   TEXT("web"), TEXT("linux"), TEXT("windows"));
    struct slice_list hosts = {};
    EACH (name, names)
        if (json_member(&host, *name).kind == JSON_OBJECT)
            PUSH(&hosts, *name);
    struct json share = json_member(&manifest.json, TEXT("share_target"));
    if (!hosts.count && (manifest_data_actor(&manifest).count || manifest_frame_health_core(&manifest)
                         || json_get(&manifest.json, TEXT("controls")) || json_get(&share, TEXT("handle"))))
        PUSH(&hosts, TEXT("ios"));
    return hosts;
}

static void collect(struct json_list common, struct host_findings *found, struct slice host, struct json item) {
    EACH (other, common)
        if (json_equal(*other, item))
            return;
    EACH (other, *found) {
        if (!json_equal(other->diagnostic, item))
            continue;
        if (!slice_list_has(other->names, host))
            PUSH(&other->names, host);
        return;
    }
    PUSH(found, {.diagnostic = item, .names = TEXTS(host)});
}

// A host's refusal replaces the common warning about the same image or dialog.
static bool superseded(const struct json *item, struct host_findings found) {
    struct json actual = json_member(item, TEXT("actual"));
    if (actual.kind != JSON_STRING || !described_undescribed(slice_trim_of(actual.string, TEXT("[]"))).some)
        return false;
    struct json range = json_member(item, TEXT("range"));
    EACH (own, found) {
        struct json severity = json_member(&own->diagnostic, TEXT("severity"));
        if (severity.kind == JSON_STRING && slice_is(severity.string, "error")
            && json_equal(range, json_member(&own->diagnostic, TEXT("range"))))
            return true;
    }
    return false;
}

void check_configured(struct slice_list hosts, struct slice path, struct slice source,
                      struct json_list *findings, int *status) {
    struct host_findings found = {};
    EACH (host, hosts) {
        struct json_list own = {};
        int result = check_one_host(*host, path, source, false, &own);
        if (result > *status)
            *status = result;
        EACH (item, own)
            collect(*findings, &found, *host, *item);
    }
    if (!found.count)
        return;
    uint32_t kept = 0;
    EACH (item, *findings)
        if (!superseded(item, found))
            findings->at[kept++] = *item;
    findings->count = kept;
    EACH (own, found) {
        struct json message = json_member(&own->diagnostic, TEXT("message"));
        struct slice hosts = slice_join(own->names, TEXT(", "));
        json_set(&own->diagnostic, TEXT("message"), json_text(format("[{}] {}", hosts, message.string)));
        PUSH(findings, own->diagnostic);
    }
}
