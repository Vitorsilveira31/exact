// Store JSON as UTF-8 bytes under the current Windows account. Registry
// names ignore case, so encode the full app and field key byte by byte.
typedef struct {
    wchar_t *name;
    char *saved;
    bool warned;
} WinSetting;

typedef struct {
    HKEY root;
    WinSetting *fields;
} WinSettings;

static wchar_t *setting_name(const char *key) {
    static const wchar_t digits[] = L"0123456789abcdef";
    size_t n = strlen(key);
    if (!n || n > 8191) return NULL;
    wchar_t *name = calloc(n * 2 + 1, sizeof *name);
    if (name) {
        for (size_t i = 0; i < n; ++i) {
            unsigned char b = (unsigned char)key[i];
            name[2 * i] = digits[b >> 4];
            name[2 * i + 1] = digits[b & 15];
        }
    }
    return name;
}

static void close_settings(WinSettings *settings) {
    if (settings->fields) {
        for (int i = 0; i < ex_persist_count(); ++i) {
            free(settings->fields[i].name);
            free(settings->fields[i].saved);
        }
        free(settings->fields);
    }
    if (settings->root) RegCloseKey(settings->root);
    *settings = (WinSettings){0};
}

static void open_settings(WinSettings *settings) {
    int count = ex_persist_count();
    settings->fields = calloc(count, sizeof *settings->fields);
    HKEY key;
    if (!settings->fields || RegCreateKeyEx(HKEY_CURRENT_USER, L"Software\\Exact\\C23\\Settings",
            0, NULL, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &key, NULL) != ERROR_SUCCESS)
        goto unavailable;
    settings->root = key;
    for (int i = 0; i < count; ++i) {
        settings->fields[i].name = setting_name(ex_persist_key(i));
        if (!settings->fields[i].name) goto unavailable;
    }
    ex_persist_begin();
    for (int i = 0; i < count; ++i) {
        DWORD n = EX_PERSIST_BYTES - 1;
        char *data = ex_persist_buffer();
        LSTATUS rc = RegGetValue(settings->root, NULL, settings->fields[i].name,
                                 RRF_RT_REG_BINARY, NULL, data, &n);
        if (rc == ERROR_FILE_NOT_FOUND) continue;
        if (rc != ERROR_SUCCESS || !ex_persist_load(i, data, (int)n))
            OutputDebugString(L"Exact: invalid setting. Keeping the initial value.\n");
    }
    if (!ex_persist_apply())
        OutputDebugString(L"Exact: settings refused. Keeping the initial values.\n");
    for (int i = 0; i < count; ++i) {
        settings->fields[i].saved = _strdup(ex_persist_json(i));
        if (!settings->fields[i].saved) goto unavailable;
    }
    return;

unavailable:
    close_settings(settings);
    OutputDebugString(L"Exact: unable to open settings. Changes will not be saved.\n");
}

static void save_settings(WinSettings *settings) {
    if (!settings->root) return;
    for (int i = 0; i < ex_persist_count(); ++i) {
        WinSetting *slot = &settings->fields[i];
        const char *value = ex_persist_json(i);
        if (!strcmp(value, slot->saved)) continue;
        char *copy = *value ? _strdup(value) : NULL;
        if (copy && RegSetValueEx(settings->root, slot->name, 0, REG_BINARY,
                                 (const BYTE *)copy, (DWORD)strlen(copy)) == ERROR_SUCCESS) {
            free(slot->saved);
            slot->saved = copy;
            slot->warned = false;
        } else {
            free(copy);
            if (!slot->warned) OutputDebugString(L"Exact: unable to save setting. Keeping its previous value.\n");
            slot->warned = true;
        }
    }
}
