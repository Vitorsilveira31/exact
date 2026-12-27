int ex_book_dirty(void) {
#ifdef EX_FIELDBOOK
    return BOOK_EDITS!=BOOK_COMMITTED;
#else
    return 0;
#endif
}
int ex_book_focus(int focused) {
#ifdef EX_FIELDBOOK
    book_focused=!!focused;
    render();
    return !overflow;
#else
    (void)focused;
    return 0;
#endif
}
int ex_book_version(void) {
#ifdef EX_FIELDBOOK
    return book_revision;
#else
    return 0;
#endif
}
const char *ex_book_data(void) {
#ifdef EX_FIELDBOOK
    if (book) return encoded(book_serialized,sizeof book_serialized,book);
    return "{\"generation\":0,\"notes\":[],\"draft\":null}";
#else
    return "";
#endif
}
int ex_book_restore(const char *s,int len) {
#ifdef EX_FIELDBOOK
    if (ex_book_dirty()) return 0;
    Document *doc=&libraries[book==libraries[0].values];
    const Json *next=json_read(doc,s,len);
    if(!book_valid(next))return 0;
    const Json *prev=book;
    book=next;
    const Json *draft=json_member(next,"draft");
    if(draft) {
        BOOK_DRAFT=draft;
        BOOK_EDITS=BOOK_COMMITTED+1;
        BOOK_SELECTION=json_num(json_member(draft,"id"));
    }
    render();
    if(!overflow) {
        book_rows_version=book_rows_version==2147483647?1:book_rows_version+1;
        return 1;
    }
    book=prev;
    BOOK_DRAFT=NULL;
    BOOK_EDITS=BOOK_COMMITTED;
    overflow=0;
    render();
#else
    (void)s;(void)len;
#endif
    return 0;
}
