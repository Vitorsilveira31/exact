// host.linux.local v1. The three URL patterns in the contract address
// one exclusive local record. There is no network fallback on failure.
#include "gtk-private-record.h"
#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

typedef struct {
    guint32 id;
    char *title;
} LocalRow;

typedef struct {
    int directory;
    bool uncertain;
    GBytes *snapshot;
    const char *url;
    char *schema;
    int count;
    LocalRow rows[EX_ROWS];
} LocalResource;
static LocalResource store = {.directory = -1};

static void local_row_json(GString *out, const LocalRow *row) {
    g_string_append_printf(out, "{\"id\":%u,\"title\":\"", row->id);
    for (const unsigned char *p = (const unsigned char *)row->title; *p; ++p) {
        switch (*p) {
        case '"': g_string_append(out, "\\\""); break;
        case '\\': g_string_append(out, "\\\\"); break;
        case '\b': g_string_append(out, "\\b"); break;
        case '\f': g_string_append(out, "\\f"); break;
        case '\t': g_string_append(out, "\\t"); break;
        default:
            if (*p < 32) g_string_append_printf(out, "\\u%04x", *p);
            else g_string_append_c(out, *p);
        }
    }
    g_string_append(out, "\"}");
}

static void local_list_json(GString *out, const LocalResource *s) {
    g_string_append_c(out, '[');
    for (int i = 0; i < s->count; ++i) {
        if (i) g_string_append_c(out, ',');
        local_row_json(out, s->rows + i);
    }
    g_string_append_c(out, ']');
}

static bool local_commit(LocalResource *s) {
    g_autofree char *id = g_uuid_string_random();
    g_autoptr(GString) out = g_string_new(NULL);
    g_string_append_printf(out, "{\"format\":1,\"schema\":\"%s\",\"rows\":", s->schema);
    local_list_json(out, s);
    g_string_append_c(out, '}');
    return private_replace(s->directory, "local", id, out->str, JSON_BYTES,
                           &s->snapshot, &s->uncertain);
}

static bool local_title(const Json *value) {
    return value && value->kind == J_STRING && strlen(value->text) < 1024 &&
           !strpbrk(value->text, "\r\n");
}

static bool local_restore(LocalResource *s, const char *seed) {
    g_autofree Document *doc = g_new(Document, 1);
    const Json *rows = json_read(doc, seed, strlen(seed));
    if (!rows || rows->kind != J_ARRAY || !rows->count || rows->count > EX_ROWS) return false;
    // Rust Binding::fingerprint uses the ordered IDs, excluding titles.
    g_autoptr(GString) key = g_string_new(NULL);
    g_string_append_printf(key, "v1/id:u32/title:string/%s/[", s->url);
    for (const Json *row = rows->first; row; row = row->next) {
        const Json *id = json_member(row, "id"), *title = json_member(row, "title");
        if (row->count != 2 || !local_title(title) || !id || !id->u32 || !id->number)
            return false;
        guint32 value = (guint32)id->number;
        for (int j = 0; j < s->count; ++j)
            if (s->rows[j].id == value) return false;
        g_string_append_printf(key, "%s%u", s->count ? ", " : "", value);
        s->rows[s->count++] = (LocalRow){value, g_strdup(title->text)};
    }
    g_string_append_c(key, ']');
    s->schema = g_compute_checksum_for_string(G_CHECKSUM_SHA256, key->str, key->len);
    gsize length;
    const char *bytes = g_bytes_get_data(s->snapshot, &length);
    if (!length) return local_commit(s);

    const Json *record = json_read(doc, bytes, length);
    const Json *version = json_member(record, "format");
    rows = json_member(record, "rows");
    if (!version || !version->u32 || version->number != 1 ||
        strcmp(json_text(json_member(record, "schema")), s->schema) ||
        !rows || rows->kind != J_ARRAY || rows->count != s->count) return false;
    int i = 0;
    for (const Json *row = rows->first; row; row = row->next) {
        const Json *id = json_member(row, "id"), *title = json_member(row, "title");
        LocalRow *target = &s->rows[i++];
        if (row->count != 2 || !local_title(title) || !id ||
            !id->u32 || id->number != target->id) return false;
        g_free(target->title);
        target->title = g_strdup(title->text);
    }
    return true;
}

static void local_release(LocalResource *s) {
    for (int i = 0; i < s->count; ++i) g_free(s->rows[i].title);
    g_free(s->schema);
    g_clear_pointer(&s->snapshot, g_bytes_unref);
    if (s->directory >= 0) close(s->directory);
    *s = (LocalResource){.directory = -1};
}

static bool local_open(LocalResource *s, const char *app, const char *url, const char *seed) {
    const char *path[] = {"exact-c23", "apps", app, "Local"};
    s->url = url;
    s->directory = private_directory(path, G_N_ELEMENTS(path));
    if (s->directory >= 0 && !flock(s->directory, LOCK_EX | LOCK_NB)) {
        s->snapshot = private_read(s->directory, JSON_BYTES);
        if (s->snapshot && local_restore(s, seed)) return true;
    }
    local_release(s);
    return false;
}

static bool local_boot(void) {
    if (local_open(&store, EX_LOCAL_APP_ID, EX_LOCAL_URL, EX_LOCAL_SEED)) return true;
    g_printerr("Could not open local data for %s. Check access, compatibility and other running copies.\n",
               EX_LOCAL_APP_ID);
    return false;
}

static void local_close(void) {
    local_release(&store);
}

static int local_patch(LocalResource *s, LocalRow *row, const char *key, const char *body) {
    g_autofree Document *doc = g_new(Document, 1);
    const Json *edit = json_read(doc, body, strlen(body));
    const Json *title = json_member(edit, "title");
    if (!local_title(title) || edit->count != 2 || strcmp(json_text(json_member(edit, "id")), key))
        return 400;
    char *previous = row->title;
    row->title = g_strdup(title->text);
    if (!local_commit(s)) {
        g_free(row->title);
        row->title = previous;
        return 507;
    }
    g_free(previous);
    return 200;
}

static int local_fetch(LocalResource *s, const char *method, const char *url,
                       const char *body, GString *out) {
    bool get = !strcmp(method, "GET");
    if (get && !strcmp(url, s->url)) {
        local_list_json(out, s);
        return 200;
    }
    int status = 404;
    for (int i = 0; i < s->count; ++i) {
        LocalRow *row = &s->rows[i];
        g_autofree char *path = g_strdup_printf("%s/%u", s->url, row->id);
        if (strcmp(url, path)) continue;
        status = get ? 200 : !strcmp(method, "PATCH")
            ? local_patch(s, row, strrchr(url, '/') + 1, body) : 405;
        if (status == 200) local_row_json(out, row);
        break;
    }
    if (status != 200) g_string_append(out, "null");
    return status;
}
