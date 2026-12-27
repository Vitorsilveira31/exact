// Read and validate the catalogs once. Only referenced keys are emitted.
// Locale and message indices are independent of filesystem enumeration order.
#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif

enum { MAX_LANGUAGES = 128, MAX_MESSAGE_ARGS = 32 };
typedef struct {
    const char *tag;
    const Json *entries;
} LanguageTable;
typedef struct {
    const char *key, *quoted, *args[MAX_MESSAGE_ARGS], *patterns[MAX_LANGUAGES];
    int count, index;
} LanguageText;
static LanguageTable languages[MAX_LANGUAGES];
static int language_count, message_count, used_messages;
static LanguageText messages[JSON_VALUES];
static const char *compiler_path;

static bool same_tag(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { ++a; ++b; }
    return !*a && !*b;
}
static bool language_tag(const char *tag) {
    bool first = true;
    for (;;) {
        const char *word = tag;
        while (alpha(*tag) || (!first && digit(*tag))) {
            if (*tag == '_') return false;
            ++tag;
        }
        if (tag - word < (first ? 2 : 1) || tag - word > 8) return false;
        if (!*tag) return true;
        if (*tag++ != '-') return false;
        first = false;
    }
}
static const Json *language_json(const char *file) {
    FILE *f = fopen(file, "rb");
    if (!f) fail("cannot read %s", file);
    Document *doc = malloc(sizeof *doc);
    if (!doc) fail("cannot allocate a catalog");
    int length = (int)fread(doc->bytes, 1, sizeof doc->bytes, f);
    if (ferror(f)) fail("cannot read %s", file);
    fclose(f);
    const Json *value = json_read(doc, doc->bytes, length);
    if (!value || value->kind != J_OBJECT) fail("invalid or oversized %s", file);
    return value;
}
static void language_file(const char *dir, const char *entry) {
    size_t n = strlen(entry);
    if (n < 5 || !eq(entry + n - 5, ".json")) return;
    const char *tag = format("%.*s", (int)n - 5, entry);
    if (n > 260 || !language_tag(tag)) fail("invalid language table %s", entry);
    if (language_count == MAX_LANGUAGES) fail("too many languages");
    for (int j = 0; j < language_count; ++j)
        if (same_tag(languages[j].tag, tag)) fail("duplicate language table %s", entry);
    int i = language_count++;
    while (i && strcmp(languages[i - 1].tag, tag) > 0) {
        languages[i] = languages[i - 1];
        --i;
    }
    languages[i] = (LanguageTable){tag, language_json(format("%s/%s", dir, entry))};
}

// Compile the simple message grammar into literal bytes and argument
// indices. Byte 1 escapes itself. Arguments are never parsed as markup.
static char *compile_message(LanguageText *message, const char *text, bool base) {
    unsigned char pattern[CAP];
    int n = 0;
    const char *start = text;
    while (isspace((unsigned char)*start)) ++start;
    if (*start == '.') fail("unsupported message selector in '%s'", message->key);
    while (*text) {
        if (n >= CAP - 2) fail("message '%s' is too long", message->key);
        if (*text == '{') {
            ++text;
            while (isspace((unsigned char)*text)) ++text;
            if (*text == '$') ++text;
            const char *word = text;
            if (!alpha(*text)) fail("invalid placeholder in '%s'", message->key);
            while (part(text)) ++text;
            char *arg = format("%.*s", (int)(text - word), word);
            while (isspace((unsigned char)*text)) ++text;
            if (*text != '}') fail("unterminated placeholder in '%s'", message->key);
            ++text;
            int i = 0;
            while (i < message->count && !eq(arg, message->args[i])) ++i;
            if (i == message->count) {
                if (!base) fail("unknown placeholder '%s' for '%s'", arg, message->key);
                if (i == MAX_MESSAGE_ARGS) fail("too many placeholders in '%s'", message->key);
                message->args[message->count++] = arg;
            }
            pattern[n++] = 1;
            pattern[n++] = (unsigned char)(i + 2);
        } else {
            if (*text == '}') fail("unescaped } in '%s'", message->key);
            if (*text == '\\') {
                ++text;
                if (!*text || !strchr("{}\\", *text)) fail("bad escape in '%s'", message->key);
            }
            if (*text == 1) pattern[n++] = 1;
            pattern[n++] = (unsigned char)*text++;
        }
    }
    return n ? data_string((const char *)pattern, n) : "\"\"";
}
static void read_languages(const char *compiler) {
    compiler_path = compiler;
    const char *file = strrchr(path, '/');
    int root = file ? (int)(file + 1 - path) : 0;
    const char *dir = format("%.*sstrings", root, path);
    const Json *base = json_member(json_member(manifest, "strings"), "base");
#ifdef _WIN32
    struct _finddata_t row;
    intptr_t handle = _findfirst(format("%s/*.json", dir), &row);
    if (handle != -1) {
        do { language_file(dir,row.name); } while (_findnext(handle,&row) == 0);
        _findclose(handle);
    } else if (!base && errno == ENOENT) return;
#else
    DIR *entries = opendir(dir);
    if (!entries) {
        if (!base && errno == ENOENT) return;
        fail("cannot read %s", dir);
    }
    struct dirent *row;
    while ((row = readdir(entries))) language_file(dir, row->d_name);
    closedir(entries);
#endif
    // The semantics corpus names the entry after the case. In that case
    // read just the neighboring language settings, without selecting an app.
    if (!manifest) {
        const char *settings = format("%.*sapp.json", root, path);
        FILE *f = fopen(settings,"rb");
        if (f) {
            fclose(f);
            base = json_member(json_member(language_json(settings), "strings"), "base");
        }
    }
    const char *tag = base ? json_text(base) : "en";
    int i = 0;
    while (i < language_count && !same_tag(tag, languages[i].tag)) ++i;
    if (i == language_count) fail("no table for base language '%s'", tag);
    LanguageTable first = languages[i];
    memmove(languages + 1, languages, (size_t)i * sizeof *languages);
    languages[0] = first;
    for (int j = 0; j < language_count; ++j)
        for (const Json *text = languages[j].entries->first; text; text = text->next) {
            if (text->kind != J_STRING || !*text->key) fail("expected a flat table of strings");
            int k = 0;
            while (k < message_count && !eq(messages[k].key, text->key)) ++k;
            if (k == message_count) {
                if (j) fail("unknown translated key '%s'", text->key);
                ++message_count;
                messages[k].key = text->key;
                messages[k].quoted = data_string(text->key, (int)strlen(text->key));
            }
            LanguageText *m = &messages[k];
            if (m->patterns[j]) fail("duplicate message '%s'", m->key);
            m->patterns[j] = compile_message(m, text->text, !j);
        }
}
static Expr translated_text(void) {
    char *key = string();
    int k = 0;
    while (k < message_count && !eq(messages[k].quoted, key)) ++k;
    if (k == message_count) fail("missing string key in the base catalog");
    LanguageText *m = &messages[k];
    if (!m->index) m->index = ++used_messages;
    const char *values[MAX_MESSAGE_ARGS] = {0};
    while (take(",")) {
        char *arg = name();
        int i = 0;
        while (i < m->count && !eq(m->args[i], arg)) ++i;
        if (i == m->count || values[i]) fail("unexpected argument '%s' for '%s'", arg, m->key);
        need("=");
        Expr x = expression(0);
        values[i] = x.type == NUMBER ? format("decimal(%s,%s)", buffer(), x.code) :
                    x.type == BOOL ? format("(%s?\"true\":\"false\")", x.code) : as(x, STRING);
    }
    need(")");
    char *args = "";
    for (int i = 0; i < m->count; ++i) {
        if (!values[i]) fail("missing argument '%s' for '%s'", m->args[i], m->key);
        args = format("%s%s,", args, values[i]);
    }
    return (Expr){STRING,format("language_text(%s,language_messages[%d],(const char *const[]){%sNULL})",
                                 buffer(),m->index-1,args)};
}
static void emit_languages(void) {
    if (!language_count) return;
    printf("static const char *const language_tags[EX_LANGUAGES]={");
    for (int i = 0; i < language_count; ++i) printf("\"%s\",",languages[i].tag);
    puts("};");
    if (!used_messages) return;
    printf("[[maybe_unused]] static const char *const language_messages[%d][EX_LANGUAGES]={\n",used_messages);
    for (int k = 0; k < message_count; ++k) {
        LanguageText *m = &messages[k];
        if (!m->index) continue;
        printf("[%d]={",m->index-1);
        for (int i = 0; i < language_count; ++i)
            printf("%s,",m->patterns[i] ? m->patterns[i] : "NULL");
        puts("},");
    }
    puts("};");
}
