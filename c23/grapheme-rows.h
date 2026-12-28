// One stable buffer per call site. Each row owns a NUL-terminated copy
// of its original byte range. Indices count UTF-16 units, as in string.slice.
enum { GRAPHEME_LIMIT=256 };
typedef struct {
    Json array, rows[GRAPHEME_LIMIT], fields[GRAPHEME_LIMIT][2];
    char text[CAP+GRAPHEME_LIMIT];
} GraphemeRows;
static GraphemeRows clusters[EX_GRAPHEME_LISTS];
static const Json *grapheme_rows(GraphemeRows *out,const char *text) {
    int offset=0, pos=0;
    out->array=(Json){.kind=J_ARRAY};
    while (*text) {
        int units;
        const char *end=grapheme_end(text,&units);
        int i=out->array.count;
        if (i==GRAPHEME_LIMIT || end-text>=(int)sizeof out->text-pos) {
            overflow=1;
            return NULL;
        }
        Json *pair=out->fields[i];
        pair[0]=(Json){.kind=J_STRING,.key="segment",.text=out->text+pos};
        pair[1]=(Json){.kind=J_NUMBER,.key="index",.number=offset};
        out->rows[i]=provider_object(pair,2);
        if (i) out->rows[i-1].next=&out->rows[i];
        else out->array.first=out->rows;
        out->array.count++;
        offset+=units;
        while (text<end) out->text[pos++]=*text++;
        out->text[pos++]=0;
    }
    return &out->array;
}
