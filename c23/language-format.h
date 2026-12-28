// The lists and their nested items have the same delimiters as the Exact
// format records. Slice them in place without parsing JSON in the runtime.
#ifdef EX_LANGUAGE_FORMATS
#include "language-fields.h"
#undef FORMAT_FIELDS
#ifdef EX_ELAPSED
enum { LANGUAGE_WIDTH=LF_COUNT };
#else
enum { LANGUAGE_WIDTH=LF_durations };
#endif
static const char *const language_formats[EX_LANGUAGES][LANGUAGE_WIDTH];
typedef struct { const char *s; int n; } Phrase;
typedef struct { char *out; int n; } Label;
static Phrase phrase(const char *s) {
    int n = 0;
    while (s[n]) ++n;
    return (Phrase){s,n};
}
static Phrase lang_field(int field) { return phrase(language_formats[language_index][field]); }
static Phrase phrase_at(Phrase text, int index, char separator) {
    int start = 0;
    for (int i = 0; i <= text.n; ++i) {
        if (i < text.n && text.s[i] != separator) continue;
        if (!index--) return (Phrase){text.s + start, i - start};
        start = i + 1;
    }
    return (Phrase){"",0};
}
static Phrase lang_item(int field, int i) { return phrase_at(lang_field(field),i,31); }
static Phrase lang_part(Phrase text, int i) { return phrase_at(text,i,29); }
static int phrase_number(Phrase text) {
    int n = 0;
    for (int i = 0; i < text.n; ++i) {
        if (text.s[i] < '0' || text.s[i] > '9' || n > 10000) return -1;
        n = n * 10 + text.s[i] - '0';
    }
    return n;
}
static void label_char(Label *label, char c) {
    if (label->n >= CAP - 1) overflow = 1;
    else label->out[label->n++] = c;
}
static void label_append(Label *label, Phrase text) {
    for (int i = 0; i < text.n; ++i) label_char(label, text.s[i]);
}
static void label_digit(Label *label, int digit) {
    const char *p = language_formats[language_index][LF_digits];
    if (!*p) { label_char(label,'0' + digit); return; }
    for (int i = 0; *p; ++i) {
        const char *start = p++;
        while (((unsigned char)*p & 0xc0) == 0x80) ++p;
        if (i == digit) { label_append(label,(Phrase){start,(int)(p - start)}); return; }
    }
    overflow = 1;
}
static const char *label_end(Label *label) {
    label->out[label->n] = 0;
    return label->out;
}
static const char *language_pair(char *out, Phrase pattern, Phrase first, Phrase second) {
    Label label = {out,0};
    for (int i = 0; i < pattern.n; ++i) {
        const char *p = pattern.s + i;
        if (i + 2 < pattern.n && *p == '{' && p[2] == '}' && (p[1] == '#' || p[1] == 'D' || p[1] == 'T')) {
            label_append(&label,p[1] == 'T' ? second : first);
            i += 2;
        } else if (i + 3 < pattern.n && *p == '{' && (unsigned char)p[1] == 0xc2 &&
                   (unsigned char)p[2] == 0xa4 && p[3] == '}') {
            label_append(&label,second);
            i += 3;
        } else label_char(&label,*p);
    }
    return label_end(&label);
}
#endif
