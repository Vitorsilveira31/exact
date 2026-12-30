// sdui/host/src/runtime.rs and engine/core/src/sub_arena.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "ledger.h"
#include "../base/file.h"

enum { MAX_MARKS = 1024, HEADER = 9, ENTRY = 18, MAX_BYTES = HEADER + MAX_MARKS * ENTRY };
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

struct mark {
    uint8_t attempts;
    bool quarantined;
};
MAP(mark_map, struct u64_u64_pair, struct mark, u64_u64_pair_order);
struct sdui_ledger {
    struct mark_map marks;
    struct slice path;
};

static struct sdui_ledger *ledger(ExactSduiHost *host) {
    if (!host->ledger)
        host->ledger = NEW(struct sdui_ledger);
    return host->ledger;
}

static struct mark *entry(struct sdui_ledger *log, struct u64_u64_pair widget) {
    struct mark_map *marks = &log->marks;
    if (marks->count == MAX_MARKS && !mark_map_has(*marks, widget)) {
        uint32_t kept = 0;
        EACH (row, *marks)
            if (row->value.attempts || row->value.quarantined)
                marks->at[kept++] = *row;
        marks->count = kept;
        if (kept == MAX_MARKS) {
            uint32_t index = 0;
            while (index < kept && marks->at[index].value.quarantined)
                index++;
            REMOVE(marks, index == kept ? 0 : index, 1);
        }
    }
    return mark_map_entry(marks, widget, nullptr);
}

static void load(struct sdui_ledger *log) {
    struct file_information info;
    if (!file_status(log->path, &info, nullptr) || info.size < HEADER || info.size > MAX_BYTES)
        return;
    struct u8_list bytes;
    if (!file_read(log->path, &bytes, nullptr) || bytes.count != info.size || memcmp(bytes.at, "X3QP", 4)
        || bytes.at[4] != 1)
        return;
    uint32_t count;
    memcpy(&count, bytes.at + 5, sizeof count);
    if (count > MAX_MARKS || bytes.count != HEADER + count * ENTRY)
        return;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *row = bytes.at + HEADER + i * ENTRY;
        struct u64_u64_pair key;
        memcpy(&key.first, row, 8);
        memcpy(&key.second, row + 8, 8);
        struct mark *mark = entry(log, key);
        if (row[16] > mark->attempts)
            mark->attempts = row[16];
        mark->quarantined |= row[17] != 0;
    }
}

static bool save(const struct sdui_ledger *log) {
    if (!log->path.length)
        return true;
    uint32_t count = 0;
    uint8_t *bytes = allocate(HEADER + log->marks.count * ENTRY);
    memcpy(bytes, "X3QP", 4);
    bytes[4] = 1;
    EACH (entry, log->marks) {
        if (!entry->value.attempts && !entry->value.quarantined)
            continue;
        uint8_t *row = bytes + HEADER + count++ * ENTRY;
        memcpy(row, &entry->key.first, 8);
        memcpy(row + 8, &entry->key.second, 8);
        row[16] = entry->value.attempts;
        row[17] = entry->value.quarantined;
    }
    memcpy(bytes + 5, &count, sizeof count);
    struct slice_option parent = path_parent(log->path);
    struct slice dir = parent.some && parent.value.length ? parent.value : TEXT(".");
    if (!directory_make_all(dir, nullptr))
        return false;
    // The mark must survive a crash during decoding, before a successful mount clears it.
    struct slice tmp = path_join(dir, format(".widget_quarantine.tmp-{}-{}", process_id(), random_u64()));
    struct file_options create = {.write = true, .create_new = true};
    int32_t fd;
    if (!file_open(tmp, create, &fd, nullptr))
        return false;
    struct slice contents = {(const char *)bytes, HEADER + count * ENTRY};
    bool synced = file_write_to(fd, contents, nullptr) && file_synchronize(fd, nullptr);
    file_close(fd);
    if (!synced || !file_rename(tmp, log->path, nullptr)) {
        file_remove(tmp, nullptr);
        return false;
    }
    if (file_open(dir, (struct file_options){.read = true}, &fd, nullptr)) {
        file_synchronize(fd, nullptr);
        file_close(fd);
    }
    return true;
}

int32_t exact_sdui_set_quarantine_path(ExactSduiHost *host, const uint8_t *ptr, size_t len) {
    HOST_CALL;
    struct slice path;
    if (!host || !len || !sdui_read_string(ptr, len, &path))
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_ledger *log = ledger(host);
    log->path = slice_copy(path);
    load(log);
    return EXACT_SDUI_OK;
}

bool sdui_begin_attempt(ExactSduiHost *host, struct u64_u64_pair widget) {
    struct sdui_ledger *log = ledger(host);
    bool existing = mark_map_has(log->marks, widget);
    struct mark *mark = entry(log, widget);
    if (mark->quarantined || mark->attempts >= 2)
        return false;
    mark->attempts++;
    if (save(log))
        return true;
    if (existing)
        mark->attempts--;
    else
        mark_map_remove(&log->marks, widget, nullptr);
    return false;
}

void sdui_quarantine(ExactSduiHost *host, struct u64_u64_pair widget) {
    struct sdui_ledger *log = ledger(host);
    struct mark *mark = entry(log, widget);
    if (!mark->quarantined) {
        mark->quarantined = true;
        save(log);
    }
}

void sdui_bless(ExactSduiHost *host, struct u64_u64_pair widget) {
    struct sdui_ledger *log = ledger(host);
    struct mark *mark = mark_map_get(log->marks, widget);
    if (mark && !mark->quarantined && mark->attempts) {
        mark->attempts = 0;
        save(log);
    }
}
#endif
