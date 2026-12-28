// Lists own their text so a model snapshot never points into an input
// or a response that can change later. Most hosts have short fixed rows.
#ifdef EX_SHEET
enum { LIST_ROWS=26, LIST_WIDTH=1040 };
#elif defined(EX_FILES)
enum { LIST_ROWS=128, LIST_WIDTH=256 };
#elif defined(EX_DUO)
enum { LIST_ROWS=EX_ROWS, LIST_WIDTH=1024 };
#else
#ifdef EX_STRING_ROWS
enum { LIST_ROWS=EX_STRING_ROWS };
#else
enum { LIST_ROWS=EX_ROWS };
#endif
#ifdef EX_EVENT_STREAMS
enum { LIST_WIDTH=CAP };
#else
enum { LIST_WIDTH=256 };
#endif
#endif

typedef struct {
    int count;
#ifdef EX_EVENT_STREAMS
    // A single event may fill the response budget. Keep a shared byte
    // budget for the entire list, with offsets that survive struct copies.
    int end[LIST_ROWS];
    char bytes[LIST_ROWS*256>CAP ? LIST_ROWS*256 : CAP];
#else
    char item[LIST_ROWS][LIST_WIDTH];
#endif
#if defined(EX_SHEET) || defined(EX_CHAT_HISTORY) || defined(EX_FILES)
    const void *source;
#endif
} List;

static const char *list_text(const List *list,int i) {
    if (i<0 || i>=list->count) return "";
#ifdef EX_EVENT_STREAMS
    return list->bytes+(i ? list->end[i-1] : 0);
#else
    return list->item[i];
#endif
}

static bool list_push(List *out,const char *text) {
    int row=out->count;
    if (row>=LIST_ROWS) { overflow=1; return false; }
#ifdef EX_EVENT_STREAMS
    int first=row ? out->end[row-1] : 0;
    char *dst=out->bytes+first;
    int room=(int)sizeof out->bytes-first;
    if (room>LIST_WIDTH) room=LIST_WIDTH;
#else
    char *dst=out->item[row];
    int room=LIST_WIDTH;
#endif
    int n=0;
    while (n<room && text[n]) { dst[n]=text[n]; ++n; }
    if (n==room) { overflow=1; return false; }
    dst[n]=0;
#ifdef EX_EVENT_STREAMS
    out->end[row]=first+n+1;
#endif
    ++out->count;
    return true;
}

[[maybe_unused]] static const List *literal_list(List *dst,const char **values) {
    dst->count=0;
    for (;*values;++values) if (!list_push(dst,*values)) break;
    return dst;
}
static void append_list(List *dst,const List *src,int start,int end) {
    for (int i=start;i<end;++i)
        if (!list_push(dst,list_text(src,i))) break;
}
