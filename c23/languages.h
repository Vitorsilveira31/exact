// The selected table is part of the app's environment, available even
// while initializing state. Untranslated keys fall back to the base.
#ifdef EX_LANGUAGES
static const char *const language_tags[EX_LANGUAGES];
static int language_index;
EX_API(ex_language_tag) const char *ex_language_tag(void) { return language_tags[language_index]; }
static char language_lower(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}
EX_API(ex_language) int ex_language(const char *tag) {
    int length = 0;
    language_index = 0;
    while (tag && tag[length]) {
        char c = language_lower(tag[length]);
        if (length == 64 || (c == '-' && (!length || !tag[length + 1] || tag[length + 1] == '-'))) return 0;
        if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '-') return 0;
        ++length;
    }
    while (length > 0) {
        for (int i = 0; i < EX_LANGUAGES; ++i) {
            const char *name = language_tags[i];
            int j = 0;
            while (j < length && language_lower(tag[j]) == language_lower(name[j])) ++j;
            if (j == length && !name[j]) {
                language_index = i;
                return 1;
            }
        }
        while (length && language_lower(tag[--length]) != '-') {}
    }
    return 0;
}
[[maybe_unused]] static const char *language_text(char *out, const char *const *tables, const char *const *args) {
    const char *p = tables[language_index] ? tables[language_index] : tables[0];
    int n = 0;
    while (*p) {
        if (*p == 1 && p[1] > 1) {
            const char *arg = args[p[1] - 2];
            p += 2;
            while (*arg && n < CAP-1) out[n++] = *arg++;
            if (*arg) { overflow = 1; break; }
        } else {
            if (n >= CAP-1) { overflow = 1; break; }
            if (*p == 1) ++p;
            out[n++] = *p++;
        }
    }
    out[n] = 0;
    return out;
}
#endif
