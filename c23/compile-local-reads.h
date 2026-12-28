// Scalar Web package reads use the same resource slots, stale-answer
// checks, result validation and refresh tokens as ordinary JSON sources.
static struct {
    char *package, *method;
    SourceDecl *source;
} local_reads[MAX_REQUESTS];
static int local_read_count;
static Type local_read_type(void) {
    if (take("boolean") || take("bool")) return BOOL;
    if (take("number")) return NUMBER;
    if (take("string")) return STRING;
    fail("expected a scalar local read type");
}
static void local_read_signature(char *package, char *method, char *alias) {
    if (source_count == MAX_REQUESTS) fail("too many sources");
    for (int i=0;i<source_count;++i)
        if (eq(sources[i].name,alias)) fail("duplicate source '%s'",alias);
    SourceDecl *s=&sources[source_count++];
    s->name=alias;
    s->pointer="\"\"";
    s->local=true;
    char *url=format("local:read/%d",local_read_count);
    need("(");
    if (!take(")")) {
        do {
            int k=s->count;
            if (k==MAX_ARGS) fail("too many local read parameters");
            char *param=name();
            for (int j=0;j<k;++j)
                if (eq(param,s->params[j])) fail("duplicate read parameter '%s'",param);
            need(":");
            s->params[k]=param;
            s->types[k]=local_read_type();
            s->in_address[k]=true;
            url=format("%s%c%s={%s}",url,k?'&':'?',param,param);
            ++s->count;
        } while (take(","));
        need(")");
    }
    need("->");
    s->result=local_read_type();
    if (!end()) fail("unexpected syntax in local read '%s'",method);
    s->url_literal=s->url=format("\"%s\"",url);
    local_reads[local_read_count].package=package;
    local_reads[local_read_count].method=method;
    local_reads[local_read_count++].source=s;
}
static bool import_reads(char **names,char **aliases,int n) {
    if (strncmp(p,"\"local/",7)) return false;
    char *start=p+7,*end_name=start;
    while (alpha(*end_name) || digit(*end_name) || *end_name=='-') ++end_name;
    if (start==end_name || *end_name!='"') return false;
    char *package=format("%.*s",(int)(end_name-start),start);
    const Json *packages=json_member(manifest,"packages");
    if (!packages || packages->kind!=J_ARRAY) return false;
    const char *id=format("local/%s",package);
    bool listed=false;
    for (const Json *item=packages->first;item;item=item->next)
        if (eq(json_text(item),id)) listed=true;
    if (!listed) return false;

    const char *relative=format("modules/%s/module.contract",package);
    const char *slash=strrchr(path,'/');
    FILE *f=fopen(format("%.*s%s",slash?(int)(slash-path+1):0,path,relative),"rb");
    if (!f) return false; // Built-in providers can have other module layouts.
    static char api[65536];
    size_t size=fread(api,1,sizeof api,f);
    if (size==sizeof api || ferror(f) || memchr(api,0,size)) fail("invalid or oversized %s",relative);
    fclose(f);
    api[size]=0;
    char *caller=p;
    bool module=false,found[MAX_FIELDS]={0};
    int matches=0;
    for (char *row=api;row && *row;) {
        p=row;
        row=strpbrk(row,"\r\n");
        if (row) *row++=0;
        if (end()) continue;
        if (!module) {
            if (!take("module") || !take(":") || !end()) break;
            module=true;
            continue;
        }
        if (!take("read")) continue;
        char *method=name(),*args=p;
        for (int j=0;j<n;++j) if (eq(method,names[j])) {
            if (found[j]) fail("duplicate read '%s'",method);
            p=args;
            local_read_signature(package,method,aliases[j]);
            found[j]=true;
            ++matches;
        }
    }
    p=caller;
    if (!matches) return false;
    if (matches!=n) fail("expected declared reads in '%s'",id);
    p=end_name+1;
    return true;
}
static void emit_local_reads(void) {
    if (!local_read_count) return;
    printf("#define EX_LOCAL_READS [");
    for (int i=0;i<local_read_count;++i) {
        SourceDecl *s=local_reads[i].source;
        printf("%s[\"%s\",\"%s\",[",i?",":"",local_reads[i].package,local_reads[i].method);
        for (int k=0;k<s->count;++k)
            printf("%s[\"%s\",\"%s\"]",k?",":"",s->params[k],
                   s->types[k]==BOOL?"boolean":s->types[k]==NUMBER?"number":"string");
        printf("]]");
    }
    puts("]");
}
