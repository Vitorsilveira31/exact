// Media remains in host-managed handles. The Contract sees metadata only.
#ifdef EX_PLAYER
static const Json *player_queue;
static int playlist_version;
static DeviceEvent shortcut_event;
static bool basename_ok(const char *s) {
    // A host with no playlist export grant supplies an empty filename.
    if (*s=='#' || equal(s,".") || equal(s,"..")) return false;
    for (const char *p=s;*p;) {
        bool first=p==s;
        unsigned c=next_character(&p);
        if (c=='/' || c=='\\' || c==':' || c<32 || (c>=127 && c<=159) || c==0xfeff ||
            ((first || !*p) && whitespace(c)) || p-s>255) return false;
    }
    return true;
}
static bool playlist_valid(const Json *root) {
    const Json *tracks=json_member(root,"tracks"),*seed=json_member(root,"seed");
    if (!tracks || tracks->kind!=J_ARRAY || tracks->count<1 || tracks->count>32 ||
        !seed || seed->kind!=J_NUMBER || !(seed->number>=0 && seed->number<=4294967295.0) ||
        seed->number!=(unsigned)seed->number) return false;
    for (const Json *row=tracks->first;row;row=row->next) {
        const char *id=json_text(json_member(row,"id"));
        const char *format=json_text(json_member(row,"format"));
        const Json *title=json_member(row,"title"), *name=json_member(row,"name");
        if (!*id || !basename_ok(id) || !title || title->kind!=J_STRING || units(title->text)>255 ||
            !name || name->kind!=J_STRING || !basename_ok(name->text)) return false;
        if (!equal(format,"MP4") && !equal(format,"WAV") && !equal(format,"MP3")) return false;
        for (const Json *p=tracks->first;p!=row;p=p->next)
            if (equal(id,json_text(json_member(p,"id")))) return false;
    }
    return true;
}
static const Json *sorted_rows(ArrayJoin *dst,const Json *list,double *weights) {
    int count=0;
    for (const Json *row=list?list->first:NULL;row;row=row->next) {
        if (count>=JSON_VALUES) {overflow=1;return NULL;}
        int i=count++;
        double key=weights[i];
        while (i>0 && weights[i-1]>key) {
            weights[i]=weights[i-1];
            dst->rows[i]=dst->rows[i-1];
            --i;
        }
        weights[i]=key;
        dst->rows[i]=*row;
    }
    for (int i=0;i<count;++i) dst->rows[i].next=i+1<count?dst->rows+i+1:NULL;
    dst->root=(Json){.kind=J_ARRAY,.first=count?dst->rows:NULL,.count=count};
    return &dst->root;
}
#endif
