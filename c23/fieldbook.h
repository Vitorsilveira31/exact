// The original store orders by pin and revision. The private serialized
// snapshot includes a checkpoint and is exchanged with the host as UTF-8.
#ifdef EX_FIELDBOOK
enum { LIBRARY_LIMIT=512, BOOK_PAGE=40 };
static const char *const folders[]={"all","pinned","inbox","work","ideas","journal","done"};
static Document libraries[2];
static const Json *book, *book_next;
static int book_focused,book_revision,book_rows_version;
static char book_serialized[JSON_BYTES];
static const Json *book_page(void) {
    static Json page,focus;
    focus=(Json){.kind=J_BOOL,.key="hasFocus",.number=book_focused};
    page=provider_object(&focus,1);
    return &page;
}
static void book_init(void) {
    book=book_next=NULL;
    book_focused=1;
    book_revision=book_rows_version=0;
}
static bool book_folder(const Json *note,const char *key) {
    if (json_num(json_member(note,"done"))) return equal(key,"done");
    return equal(key,"all") || (equal(key,"pinned") && json_num(json_member(note,"pinned"))) ||
           equal(key,json_text(json_member(note,"folder")));
}
static int book_length(const char *s) {int n=0;while(s[n])++n;return n;}
static int book_prefix(const char *s,const char *p) {
    int n=0;
    while(*p && *p==*s) {++s;++p;++n;}
    return !*p?n:0;
}
// Strip the inline image payload from search and word counts, retaining
// the caption. Keep malformed markup as ordinary text.
static const char *book_prose(const char *s) {
    static char text[CAP];
    int n=0;
    while(*s && n<CAP-1) {
        if (*s=='!' && s[1]=='[') {
            const char *p=s+2;
            while(*p && *p!='[' && *p!=']' && *p!='\r' && *p!='\n')++p;
            int len=book_prefix(p,"](data:image/png;base64,");
            if (!len)len=book_prefix(p,"](data:image/jpeg;base64,");
            if(len) {
                const char *q=p+len;
                while((*q>='0' && *q<='9') || (*q>='a' && *q<='z') || (*q>='A' && *q<='Z') ||
                      *q=='+' || *q=='/' || *q=='=') ++q;
                if(q>p+len && *q==')') {
                    s+=2;
                    while(s<p && n<CAP-1)text[n++]=*s++;
                    s=q+1;
                    continue;
                }
            }
        }
        text[n++]=*s++;
    }
    text[n]=0;
    return text;
}
[[maybe_unused]] static const Json *book_stats(const char *body) {
    static Json out,fields[3];
    const char *text=book_prose(body);
    int words=0,word=0;
    for (const char *p=text;*p;) {
        unsigned c=(unsigned char)*p++;
        if(c>=192) {
            c&=c<224?31:c<240?15:7;
            while((*p&192)==128)c=c*64+(*p++&63);
        }
        if(whitespace(c))word=0;
        else if(!word){++words;word=1;}
    }
    fields[0]=(Json){.kind=J_NUMBER,.key="words",.number=words};
    fields[1]=(Json){.kind=J_NUMBER,.key="minutes",.number=(words+199)/200};
    fields[2]=(Json){.kind=J_NUMBER,.key="characters",.number=units(text)};
    out=provider_object(fields,3);
    return &out;
}
static int book_before(const Json *a,const Json *b) {
    double x=json_num(json_member(a,"pinned")),y=json_num(json_member(b,"pinned"));
    return x!=y ? x>y : json_num(json_member(a,"revision"))>json_num(json_member(b,"revision"));
}
static const Json *book_list(const char *folder,const char *query,int page,int selected) {
    static Json out,fields[7],rows[BOOK_PAGE],counts[7];
    static char lowered[CAP],term[CAP],text[CAP];
    const Json *matches[LIBRARY_LIMIT];
    const Json *notes=json_member(book,"notes");
    lower_text(term,trim(lowered,query));
    int total=0;
    for(int j=0;j<7;++j) counts[j]=(Json){.kind=J_NUMBER,.next=j==6?NULL:&counts[j+1]};
    for(const Json *note=notes?notes->first:NULL;note;note=note->next) {
        for(int j=0;j<7;++j) counts[j].number+=book_folder(note,folders[j]);
        if (!book_folder(note,folder))continue;
        if (*term && !search(lower_text(text,json_text(json_member(note,"title"))),term,0) &&
            !search(lower_text(text,json_text(json_member(note,"tags"))),term,0) &&
            !search(lower_text(text,book_prose(json_text(json_member(note,"body")))),term,0))continue;
        int k=total++;
        while(k>0 && book_before(note,matches[k-1])){matches[k]=matches[k-1];--k;}
        matches[k]=note;
    }
    int last=total?(total-1)/BOOK_PAGE:0;
    if(page<0)page=0;
    if(page>last)page=last;
    int current=page*BOOK_PAGE;
    for(int j=0;j<total;++j)if(json_num(json_member(matches[j],"id"))==selected)current=j;
    page=current/BOOK_PAGE;
    int start=page*BOOK_PAGE,n=total-start;
    if(n>BOOK_PAGE)n=BOOK_PAGE;
    for(int j=0;j<n;++j) {
        rows[j]=*matches[start+j];
        rows[j].next=j+1==n?NULL:&rows[j+1];
    }
    fields[0]=(Json){.kind=J_ARRAY,.key="rows",.count=n,.first=n?rows:NULL};
    fields[1]=nested_object("detail",total?matches[current]:NULL);
    fields[2]=(Json){.kind=J_NUMBER,.key="total",.number=total};
    fields[3]=(Json){.kind=J_NUMBER,.key="page",.number=page};
    fields[4]=(Json){.kind=J_NUMBER,.key="lastPage",.number=last};
    fields[5]=(Json){.kind=J_ARRAY,.key="counts",.count=7,.first=counts};
    fields[6]=(Json){.kind=J_NUMBER,.key="generation",.number=json_num(json_member(book,"generation"))};
    out=provider_object(fields,7);
    return &out;
}
static bool book_note(const Json *v,int draft) {
    if (!v || v->kind!=J_OBJECT || v->count!=8) return false;
    const char *keys[]={"id","revision","title","body","folder","tags","pinned","done"};
    for(int j=0;j<8;++j) {
        const Json *field=json_member(v,keys[j]);
        if (!field)return false;
        if(j<2) {
            if(field->kind!=J_NUMBER || field->number<(draft?0:1) ||
               field->number>2147483646 || field->number!=(int)field->number)return false;
        } else if (j<6) {
            if (field->kind!=J_STRING || book_length(field->text)>=CAP)return false;
        } else if(field->kind!=J_BOOL)return false;
    }
    for(int j=2;j<6;++j)if(equal(json_text(json_member(v,"folder")),folders[j]))return true;
    return false;
}
static bool book_valid(const Json *root) {
    const Json *notes=json_member(root,"notes"),*draft=json_member(root,"draft"),*epoch=json_member(root,"generation");
    if(!notes || notes->kind!=J_ARRAY || notes->count>LIBRARY_LIMIT ||
       !epoch || epoch->kind!=J_NUMBER || epoch->number<0 || epoch->number>2147483646 ||
       epoch->number!=(int)epoch->number || (draft && !book_note(draft,1)))return false;
    for(const Json *p=notes->first;p;p=p->next) {
        if(!book_note(p,0) || json_num(json_member(p,"revision"))>epoch->number)return false;
        for(const Json *q=notes->first;q!=p;q=q->next)
            if(json_num(json_member(q,"id"))==json_num(json_member(p,"id")))return false;
    }
    return true;
}
static void book_error(Result *out,const char *msg) {
    out->failed=1;
    copy_text(out->message,msg);
}
static void book_mutate(Result *out,int op,const Json *note,double id,double revision) {
    static Json scalar[6];
    *out=(Result){0};
    const Json *notes=json_member(book,"notes");
    double generation=json_num(json_member(book,"generation"));
    if(op==4) {
        scalar[op]=(Json){.kind=J_NUMBER,.number=generation};
        out->external=&scalar[op];return;
    }
    if(note) {
        if(!book_note(note,1)) {book_error(out,"Invalid note.");return;}
        id=json_num(json_member(note,"id"));
        revision=json_num(json_member(note,"revision"));
    }
    static Json rows[LIBRARY_LIMIT];
    int count=0;
    bool found=false;
    for(const Json *row=notes?notes->first:NULL;row;row=row->next) {
        if ((op==1 || op==5) && id==json_num(json_member(row,"id"))) {
            if (json_num(json_member(row,"revision"))!=revision)break;
            found=true;continue;
        }
        rows[count++]=*row;
    }
    if ((op==1 || op==5) && id && !found) {
        book_error(out,"This note changed in another window. Duplicate your draft or revert.");return;
    }
    if (op==1 || op==5)++generation;
    ObjectStorage updated;
    if(op==1) {
        if(!id)id=generation;
        if(count==LIBRARY_LIMIT) {book_error(out,"The library is full.");return;}
        Json patch[]={{.key="id",.kind=J_NUMBER,.number=id},{.key="revision",.kind=J_NUMBER,.number=generation}};
        rows[count++]=*update_record(&updated,note,patch,2);
    }
    for(int i=0;i<count;++i)rows[i].next=i+1<count?&rows[i+1]:NULL;
    Json fields[]={{.kind=J_NUMBER,.key="generation",.number=generation},
                   {.kind=J_ARRAY,.key="notes",.count=count,.first=count?rows:NULL},
                   nested_object("draft",op==2?note:NULL)};
    Json root=provider_object(fields,3);
    Document *target=&libraries[book==libraries[0].values];
    int before=overflow;
    const char *s=encoded(book_serialized,sizeof book_serialized,&root);
    book_next=overflow?NULL:json_read(target,s,book_length(s));
    overflow=before;
    if (!book_next) {book_error(out,"The library is too large.");return;}
    if (op==1) {
        out->count=2;
        out->cells[0]=(Json){.kind=J_NUMBER,.key="id",.number=id};
        out->cells[1]=(Json){.kind=J_NUMBER,.key="revision",.number=generation};
    } else {
        scalar[op]=(Json){.kind=op==5?J_NUMBER:J_BOOL,.number=op==5?id:1};
        out->external=&scalar[op];
    }
}
#endif
