// Hosts retain the selected directory and all file handles. The Contract
// can present a handle back to the host but never constructs a path.
#ifdef EX_FILES
enum { FILE_LIMIT=1024, FILE_PAGE=128, FILE_TEXT=12288 };
typedef struct {
    char args[6*CAP+2048], id[256];
    int kind, token, failed, readers;
    Document doc;
    const Json *result;
    const Json *order[FILE_LIMIT];
    int total, reverse;
} FileRequest;
// A request and its JSON stay in place as individual readers come and go.
static struct {
    FileRequest storage[EX_FILE_READS], *reads[EX_FILE_READS];
} file_requests;
static int file_sequence, files_revision;
static DeviceEvent shortcut_event;
static const Json *file_close(int slot) {
    FileRequest *r=file_requests.reads[slot];
    file_requests.reads[slot]=NULL;
    if (r && !--r->readers) r->token=0;
    return NULL;
}
static void files_init(void) {
    for(int i=0;i<EX_FILE_READS;++i) file_close(i);
}
[[maybe_unused]] static bool file_pending(int slot) {
    const FileRequest *r=file_requests.reads[slot];
    return r && r->token;
}
[[maybe_unused]] static bool file_failed(int slot) {
    const FileRequest *r=file_requests.reads[slot];
    return r && r->failed;
}
static int file_length(const char *s) {
    int n=0;
    while(s[n])++n;
    return n;
}
static FileRequest *file_request(int slot,int kind,const char *id,Json *args,int count) {
    FileRequest *r=file_requests.reads[slot];
    static char encoded_args[sizeof r->args];
    Json root=provider_object(args,count);
    encoded(encoded_args,sizeof encoded_args,&root);
    if (overflow || file_length(id)>=256) {overflow=1;return NULL;}
    if (r && r->kind==kind && equal(encoded_args,r->args)) return r;
    file_close(slot);
    r=NULL;
    for (int i=0;i<EX_FILE_READS;++i) {
        FileRequest *other=&file_requests.storage[i];
        if (!other->readers) {
            if (!r) r=other;
        } else if (other->kind==kind && equal(encoded_args,other->args)) {
            ++other->readers;
            file_requests.reads[slot]=other;
            return other;
        }
    }
    if (!r) {overflow=1;return NULL;}
    file_requests.reads[slot]=r;
    r->readers=1;
    r->kind=kind;
    for (int j=0;(r->id[j]=id[j]);++j) {}
    for (int j=0;(r->args[j]=encoded_args[j]);++j) {}
    file_sequence=file_sequence==2147483647?1:file_sequence+1;
    r->token=file_sequence;
    r->failed=0;
    r->result=NULL;
    r->reverse=-1;
    return r;
}
[[maybe_unused]] static const Json *files_preview(int slot,int kind,const char *id) {
    if (!*id) return file_close(slot);
    FileRequest *r=file_request(slot,kind,id,&(Json){.key="id",.kind=J_STRING,.text=id},1);
    return r ? r->result : NULL;
}
[[maybe_unused]] static Numbers matching_lines(const Words *src,const char *term) {
    Numbers result={0};
    static char lower[CAP];
    for(int j=0;j<src->count;++j)if(search(lower_text(lower,src->word[j]),term,0)) {
        if(result.count==FILE_TEXT+1){overflow=1;break;}
        result.items[result.count++]=j;
    }
    return result;
}
// Stable descending sort for the two per-page modes in the Contract.
typedef struct {Json root,rows[FILE_PAGE];double weight[FILE_PAGE];} FilePage;
[[maybe_unused]] static void file_insert(FilePage *page,int n,const Json *row,double key) {
    if(n>=FILE_PAGE){overflow=1;return;}
    while(n && page->weight[n-1]<key) {
        page->rows[n]=page->rows[n-1];page->weight[n]=page->weight[n-1];--n;
    }
    page->rows[n]=*row;
    page->weight[n]=key;
}
[[maybe_unused]] static const Json *file_link(FilePage *page,int n) {
    if(n>FILE_PAGE){overflow=1;return NULL;}
    for(int i=0;i<n;++i)page->rows[i].next=i+1<n?page->rows+i+1:NULL;
    page->root=(Json){.kind=J_ARRAY,.count=n,.first=n?page->rows:NULL};
    return &page->root;
}
static FileRequest *directory_request(int slot,const char *id,const char *term,int text,int reverse,
                                      double revision) {
    Json args[]={{.key="id",.kind=J_STRING,.text=id},{.key="term",.kind=J_STRING,.text=term},
        {.key="inText",.kind=J_BOOL,.number=text},{.key="revision",.kind=J_NUMBER,.number=revision}};
    FileRequest *r=file_request(slot,0,id,args,4);
    if (!r || !r->result) return NULL;
    if (r->reverse==reverse) return r;
    r->reverse=reverse;
    const Json **order=r->order;
    // Case conversion can expand a name. Keep just the two comparison
    // keys in full text buffers, leaving the original names untouched.
    static char current[CAP],pivot[CAP],query[CAP];
    const Json *list=json_member(r->result,"entries");
    lower_text(query,term);
    int total=0;
    for(const Json *row=list->first;row;row=row->next) {
        const char *name=json_text(json_member(row,"name"));
        lower_text(current,name);
        if(!text && !search(current,query,0))continue;
        int lo=0,hi=total;
        while(lo<hi) {
            int mid=(lo+hi)/2;
            const char *other=json_text(json_member(order[mid],"name"));
            int diff=compare(lower_text(pivot,other),current);
            if(reverse?diff>=0:diff<=0)lo=mid+1;else hi=mid;
        }
        for(int k=total;k>lo;--k)order[k]=order[k-1];
        order[lo]=row;
        ++total;
    }
    r->total=total;
    return r;
}
[[maybe_unused]] static const Json *files_names_close(int slot,Words *out) {
    file_close(slot);
    out->count=0;
    return &words_done(out)->indices;
}
[[maybe_unused]] static const Json *files_names(int slot,Words *out,const char *id,const char *term,int reverse,double revision) {
    const FileRequest *r=directory_request(slot,id,term,0,reverse,revision);
    out->count=r ? r->total : 0;
    for(int k=0;k<out->count;++k)out->word[k]=json_text(json_member(r->order[k],"name"));
    return &words_done(out)->indices;
}
#ifdef EX_FILE_PAGES
static const Json *files_directory(int slot,int index,const char *id,int page,const char *term,
                                   int text,int reverse,double revision,const char *reveal) {
    const FileRequest *r=directory_request(slot,id,term,text,reverse,revision);
    if (!r)return NULL;
    const Json *root=r->result;
    int total=r->total;
    if (*reveal) for(int k=0;k<total;++k) {
        if (!equal(json_text(json_member(r->order[k],"name")),reveal)) continue;
        page=k/FILE_PAGE;
        break;
    }
    if(page<0)page=0;
    if(page>(total-1)/FILE_PAGE)page=(total-1)/FILE_PAGE;
    static struct {
        Json fields[8],directory,indices[FILE_PAGE];
        FilePage view;
    } pages[EX_FILE_PAGES];
    Json *fields=pages[index].fields,*indices=pages[index].indices;
    FilePage *view=&pages[index].view;
    int n=0;
    for(int j=page*FILE_PAGE;j<total && n<FILE_PAGE;++j,++n) {
        view->rows[n]=*r->order[j];
        indices[n]=(Json){.key="index",.kind=J_NUMBER,.number=n,.next=view->rows[n].first};
        view->rows[n].first=&indices[n];
        ++view->rows[n].count;
    }
    fields[0]=nested_object("location",json_member(root,"location"));
    fields[1]=nested_object("up",json_member(root,"up"));
    fields[2]=(Json){.key="term",.kind=J_STRING,.text=term};
    fields[3]=(Json){.key="page",.kind=J_NUMBER,.number=page};
    fields[4]=(Json){.key="total",.kind=J_NUMBER,.number=total};
    fields[5]=(Json){.key="more",.kind=J_BOOL,.number=page*FILE_PAGE+n<total};
    fields[6]=nested_object("skipped",json_member(root,"skipped"));
    fields[7]=nested_object("entries",file_link(view,n));
    pages[index].directory=provider_object(fields,8);
    return &pages[index].directory;
}
#endif
#endif
