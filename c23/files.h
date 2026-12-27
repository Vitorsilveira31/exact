// Hosts retain the selected directory and all file handles. The Contract
// can present a handle back to the host but never constructs a path.
#ifdef EX_FILES
enum { FILE_LIMIT=1024, FILE_PAGE=128, FILE_TEXT=12288 };
typedef struct {
    char args[6*CAP+2048], id[256];
    int token, failed;
    const Json *result;
} FileRequest;
static FileRequest file_requests[3];
static int file_sequence, files_revision;
static DeviceEvent shortcut_event;
static const List empty_tiles;
static Words directory_names;
static void files_init(void) {
    for(int i=0;i<3;++i) {
        file_requests[i].token=file_requests[i].failed=0;
        file_requests[i].result=NULL;
        file_requests[i].args[0]=0;
    }
    directory_names.count=0;
}
static int file_length(const char *s) {
    int n=0;
    while(s[n])++n;
    return n;
}
static void file_request(int slot,const char *id,Json *args,int count) {
    FileRequest *r=file_requests+slot;
    static char encoded_args[sizeof r->args];
    Json root=provider_object(args,count);
    encoded(encoded_args,sizeof encoded_args,&root);
    if (overflow || equal(encoded_args,r->args))return;
    if (file_length(id)>=256) {overflow=1;return;}
    for (int j=0;(r->id[j]=id[j]);++j) {}
    for (int j=0;(r->args[j]=encoded_args[j]);++j) {}
    file_sequence=file_sequence==2147483647?1:file_sequence+1;
    r->token=file_sequence;
    r->failed=0;
    r->result=NULL;
}
static const Json *files_preview(int slot,int active,const char *id) {
    FileRequest *r=file_requests+slot;
    if (!active || !*id) {
        r->token=r->failed=0;
        r->args[0]=0;
        return r->result=NULL;
    }
    file_request(slot,id,&(Json){.key="id",.kind=J_STRING,.text=id},1);
    return r->result;
}
static int word_index(const Words *w,const char *term) {
    for(int i=0;i<w->count;++i)if(equal(w->word[i],term))return i;
    return -1;
}
static const Words *filter_names(Words *dst,const Words *src,const char *term) {
    static char lower[CAP];
    dst->count=0;
    for(int i=0;i<src->count;++i)
        if (search(lower_text(lower,src->word[i]),term,0))dst->word[dst->count++]=src->word[i];
    return words_done(dst);
}
static Numbers matching_lines(const Words *src,const char *term) {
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
static void file_insert(FilePage *page,int n,const Json *row,double key) {
    if(n>=FILE_PAGE){overflow=1;return;}
    while(n && page->weight[n-1]<key) {
        page->rows[n]=page->rows[n-1];page->weight[n]=page->weight[n-1];--n;
    }
    page->rows[n]=*row;
    page->weight[n]=key;
}
static const Json *file_link(FilePage *page,int n) {
    if(n>FILE_PAGE){overflow=1;return NULL;}
    for(int i=0;i<n;++i)page->rows[i].next=i+1<n?page->rows+i+1:NULL;
    page->root=(Json){.kind=J_ARRAY,.count=n,.first=n?page->rows:NULL};
    return &page->root;
}
static const Json *files_directory(const char *id,int page,const char *term,int text,int reverse,
                                   double revision,const char *reveal) {
    Json args[]={{.key="id",.kind=J_STRING,.text=id},{.key="term",.kind=J_STRING,.text=term},
        {.key="inText",.kind=J_BOOL,.number=text},{.key="revision",.kind=J_NUMBER,.number=revision}};
    file_request(0,id,args,4);
    const Json *root=file_requests[0].result;
    directory_names.count=0;
    words_done(&directory_names);
    if (!root)return NULL;
    // Sort once per host reply. Page, direction and reveal are projections
    // of that reply and do not require another directory read.
    static const Json *order[FILE_LIMIT];
    static char names[FILE_LIMIT][1025],query[CAP];
    static int total, generation, last_reverse;
    if (generation!=file_sequence || last_reverse!=reverse) {
        generation=file_sequence;
        last_reverse=reverse;
        const Json *list=json_member(root,"entries");
        lower_text(query,term);
        total=0;
        static int sorted[FILE_LIMIT];
        for(const Json *row=list->first;row;row=row->next) {
            const char *name=json_text(json_member(row,"name"));
            lower_text(names[total],name);
            if(!text && !search(names[total],query,0))continue;
            int lo=0,hi=total;
            while(lo<hi) {
                int mid=(lo+hi)/2;
                int diff=compare(names[sorted[mid]],names[total]);
                if(reverse?diff>=0:diff<=0)lo=mid+1;else hi=mid;
            }
            for(int k=total;k>lo;--k){order[k]=order[k-1];sorted[k]=sorted[k-1];}
            order[lo]=row;
            sorted[lo]=total++;
        }
    }
    directory_names.count=total;
    for(int k=0;k<total;++k)directory_names.word[k]=json_text(json_member(order[k],"name"));
    words_done(&directory_names);
    int found=*reveal?word_index(&directory_names,reveal):-1;
    if(found>=0)page=found/FILE_PAGE;
    if(page<0)page=0;
    if(page>(total-1)/FILE_PAGE)page=(total-1)/FILE_PAGE;
    static Json fields[8],directory,indices[FILE_PAGE];
    static FilePage view;
    int n=0;
    for(int j=page*FILE_PAGE;j<total && n<FILE_PAGE;++j,++n) {
        view.rows[n]=*order[j];
        indices[n]=(Json){.key="index",.kind=J_NUMBER,.number=n,.next=view.rows[n].first};
        view.rows[n].first=&indices[n];
        ++view.rows[n].count;
    }
    fields[0]=nested_object("location",json_member(root,"location"));
    fields[1]=nested_object("up",json_member(root,"up"));
    fields[2]=(Json){.key="term",.kind=J_STRING,.text=term};
    fields[3]=(Json){.key="page",.kind=J_NUMBER,.number=page};
    fields[4]=(Json){.key="total",.kind=J_NUMBER,.number=total};
    fields[5]=(Json){.key="more",.kind=J_BOOL,.number=page*FILE_PAGE+n<total};
    fields[6]=nested_object("skipped",json_member(root,"skipped"));
    fields[7]=nested_object("entries",file_link(&view,n));
    directory=provider_object(fields,8);
    return &directory;
}
#endif
#if defined(EX_FILES) || defined(EX_CALTRAIN)
static void file_pair(char *dst,int n) {dst[0]='0'+n/10;dst[1]='0'+n%10;}
static const char *files_datetime(char *out,double ms,int date) {
    if(ms<0 || ms>=253402300800000.)return "";
    long long stamp=(long long)ms;
    if (!date) {
        file_pair(out,(stamp/3600000)%24);out[2]=':';file_pair(out+3,(stamp/60000)%60);
        out[5]=0;return out;
    }
    // Gregorian 400-year cycles, with March as the first month.
    int day=(int)(stamp/86400000)+719468;
    int cycle=day/146097, rem=day%146097;
    int year=(rem-rem/1460+rem/36524-rem/146096)/365;
    day=rem-(365*year+year/4-year/100);
    int month=(5*day+2)/153;
    day-=(153*month+2)/5;
    year+=400*cycle+(month>9);
    integer_text(out,year);
    out[4]='-';file_pair(out+5,month>9?month-9:month+3);
    out[7]='-';file_pair(out+8,day+1);out[10]=0;
    return out;
}
#endif
