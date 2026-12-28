// Use the upstream compiler's pinned CLDR dataset. No CLDR library, locale
// database or fetch is needed by the app. Only localized formatters load it.
#include "language-fields.h"
#define FORMAT_NAME(field) #field,
static const char *const format_fields[] = { FORMAT_FIELDS(FORMAT_NAME) };
#undef FORMAT_NAME
#undef FORMAT_FIELDS

static FILE *open_cldr(void) {
    const char *override = getenv("EXACT_CLDR_FILE");
    if (override && *override) return fopen(override, "rb");
    const char *file = "contract/lower/cldr/formats.json";
    const char *slash = strrchr(compiler_path, '/');
    if (slash) {
        FILE *f = fopen(format("%.*s/../../%s", (int)(slash - compiler_path), compiler_path, file),"rb");
        if (f) return f;
    }
    FILE *f = fopen(format("../%s",file),"rb");
    return f ? f : fopen(file,"rb");
}
static const Json *cldr_lookup(const Json *entries, const char *name) {
    char tag[256];
    size_t n = strlen(name);
    if (n >= sizeof tag) return NULL;
    for (size_t i = 0; i <= n; ++i) tag[i] = (char)tolower((unsigned char)name[i]);
    char *ext = strstr(tag, "-u-");
    if (ext) *ext = 0;
    for (;;) {
        for (const Json *l = entries->first; l; l = l->next)
            if (same_tag(tag, l->key)) return l;
        char *cut = strrchr(tag, '-');
        if (!cut) return NULL;
        *cut = 0;
    }
}
typedef struct { const Json *items[64]; int count; } LocaleValues;
static void cldr_merge(const Json *entries, const Json *locale, LocaleValues *fields) {
    const char *parent = strrchr(locale->key, '-');
    if (parent) {
        const Json *base = cldr_lookup(entries, format("%.*s", (int)(parent - locale->key), locale->key));
        if (base) cldr_merge(entries, base, fields);
    }
    for (int i = 0; i < LF_COUNT; ++i) {
        const Json *v = json_member(locale, format_fields[i]);
        if (!v) continue;
        LocaleValues *field = &fields[i];
        if (v->kind == J_OBJECT) {
            // Regional entries replace individual items in their parent's list.
            for (const Json *item = v->first; item; item = item->next) {
                char *end;
                long index = strtol(item->key, &end, 10);
                if (*end || index < 0 || index >= field->count) fail("invalid CLDR field index");
                field->items[index] = item;
            }
        } else if (v->kind == J_ARRAY) {
            field->count = 0;
            for (const Json *item = v->first; item; item = item->next) {
                if (field->count == 64) fail("oversized CLDR field");
                field->items[field->count++] = item;
            }
        } else if (v->kind == J_STRING) *field = (LocaleValues){{v}, 1};
        else fail("invalid CLDR field");
    }
}
static void cldr_bytes(const Json *value, int *column) {
    if (value->kind == J_ARRAY) {
        for (const Json *part = value->first; part; part = part->next) {
            if (part != value->first) printf("\\035");
            cldr_bytes(part,column);
        }
    } else if (value->kind == J_STRING) {
        for (const unsigned char *c = (const unsigned char *)value->text; *c; ++c) {
            if (++*column > 48) { puts("\""); putchar('"'); *column = 0; }
            printf("\\%03o", *c);
        }
    } else fail("invalid CLDR text");
}
static bool used_format_field(int field) {
    if (field==LF_digits) return true;
    if (field<=LF_decimalStyle) return number_formats;
    if (field<LF_medium) return styled_numbers;
    if (field==LF_durations) return duration_used;
    if (field==LF_relativeTimes) return relative_used;
    return dates_used;
}
static void emit_cldr(void) {
    if (!language_count || !(dates_used || number_formats)) return;
    FILE *f = open_cldr();
    if (!f) fail("cannot read contract/lower/cldr/formats.json (EXACT_CLDR_FILE)");
    if (fseek(f,0,SEEK_END)) fail("cannot read CLDR size");
    long length = ftell(f);
    if (length < 1 || length > 8 * 1024 * 1024) fail("invalid CLDR size");
    rewind(f);
    char *text = malloc((size_t)length + 1);
    int capacity = (int)length / 2 + 2;
    Json *values = malloc((size_t)capacity * sizeof *values);
    if (!text || !values || fread(text,1,(size_t)length,f) != (size_t)length) fail("cannot read CLDR data");
    fclose(f);
    const Json *doc = json_read_into(text, (int)length + 1, values, capacity, text, (int)length);
    const Json *entries = json_member(doc,"locales");
    if (!entries || entries->kind != J_OBJECT) fail("invalid CLDR data");
    puts("static const char *const language_formats[EX_LANGUAGES][LANGUAGE_WIDTH]={");
    for (int i = 0; i < language_count; ++i) {
        const Json *locale = cldr_lookup(entries,languages[i].tag);
        if (!locale) locale = cldr_lookup(entries,"en");
        if (!locale) fail("missing default CLDR data");
        LocaleValues fields[LF_COUNT] = {0};
        cldr_merge(entries,locale,fields);
        puts("{");
        for (int j = 0; j < LF_COUNT; ++j) {
            if (!used_format_field(j)) continue;
            printf("[%d]=\"", j);
            int column = 0;
            for (int k = 0; k < fields[j].count; ++k) {
                if (k) printf("\\037");
                cldr_bytes(fields[j].items[k],&column);
            }
            puts("\",");
        }
        puts("},");
    }
    puts("};");
    free(text);
    free(values);
}
