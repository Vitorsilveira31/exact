// Read sibling JSON at build time. Construct the same typed record list
// as an inline data declaration. No URL or external path is read at runtime.
static struct {
    char *name;
    const Json *rows;
} datasets[16];
static int dataset_count;
static char *page_urls[256];
static int page_count;
static bool literal_pages;

static void bundled_records(char *id, Type t) {
    if (!(t&ARRAY) || dataset_count==16) fail("expected a bundled record list");
    need("\"./");
    char *start=p;
    while (part(p) || *p=='-') ++p;
    if (start==p) fail("expected a sibling JSON filename");
    char *file=format("%.*s.json",(int)(p-start),start);
    need(".json\"");
    Document *doc=calloc(1,sizeof *doc);
    if (!doc) fail("data allocation failed");
    int n=read_bundle_file(doc->bytes,sizeof doc->bytes,file);
    const Json *rows=json_read(doc,doc->bytes,n);
    if (!rows || rows->kind!=J_ARRAY || rows->count>EX_ROWS) fail("invalid or oversized data list");
    Shape *s=&shapes[(t&~ARRAY)-RECORD];
    char *args="";
    for (const Json *row=rows->first;row;row=row->next) {
        if (row->kind!=J_OBJECT || row->count!=s->count) fail("invalid record in %s",file);
        char *entries="";
        for (int j=0;j<s->count;++j) {
            char *key=s->fields[j];
            const Json *v=json_member(row,key);
            if (!v) fail("missing data field %s",key);
            if (s->types[j]==STRING && v->kind==J_STRING) {
                char *value=*v->text ? data_string(v->text,(int)strlen(v->text)) : "\"\"";
                entries=format("%s{.key=\"%s\",.kind=J_STRING,.text=%s},",entries,key,value);
            } else if ((s->types[j]==NUMBER && v->kind==J_NUMBER) || (s->types[j]==BOOL && v->kind==J_BOOL))
                entries=format("%s{.key=\"%s\",.kind=%d,.number=%a},",entries,key,v->kind,v->number);
            else fail("unexpected data type for %s",key);
        }
        args=format("%s%s,",args,object_call(entries,s->count));
    }
    if (builder_count>=256 || derives>=MAX_LINES || declared>=MAX_LINES) fail("too many declarations");
    char *key=format("d%d",derives);
    derived_values[derives]=(Expr){t,key};
    derive[derives++]=format("%s=record_list(&objects[%d],(const Json *[]){%sNULL},%d);",
                               key,builder_count++,args,rows->count);
    s->rows=rows->count;
    bind(id,(Expr){t,key},false);
    decls[declared++]=(Derive){id,NULL,line,false};
    datasets[dataset_count].name=id;
    datasets[dataset_count++].rows=rows;
    next();
}
// Project a single path parameter from a declared JSON collection.
// Restrict generated documents to simple, distinct, relative path segments.
static void build_url(char *url) {
    if (page_count==256 || *url!='/' || strlen(url)>=CAP) fail("invalid static path");
    for (char *s=url+1;*s;++s)
        if (!(alpha(*s) || digit(*s) || *s=='-' || (*s=='/' && s[-1]!='/' && s[1])))
            fail("unsafe static path");
    for (int i=0;i<page_count;++i) if (eq(page_urls[i],url)) fail("duplicate static path");
    page_urls[page_count++]=url;
}
static void enumerate_pages(RouteDecl *route) {
    char *pattern=route->pattern_text, *param=pattern ? strstr(pattern,"/:") : NULL;
    if (!param || !alpha(param[2])) fail("expected a path parameter");
    route->param=param+2;
    for (char *q=route->param;*q;++q) if (!part(q)) fail("expected one final path parameter");
    need("=");
    if (web_target && take("[")) {
        // A list of authored keys publishes live routes. It does not
        // imply that the entire view is a static projection of a dataset.
        literal_pages=true;
        do {
            char value[CAP];
            if (!decoded_bytes(string(),value) || !*value || strchr(value,'/')) fail("invalid page key");
            build_url(format("%.*s/%s",(int)(param-pattern),pattern,value));
        } while (take(","));
        need("]");
        return;
    }
    char *id=name();
    const Json *rows=NULL;
    for (int i=0;i<dataset_count;++i) if (eq(datasets[i].name,id)) rows=datasets[i].rows;
    if (!rows) fail("expected a bundled list for page enumeration");
    need(".");need("map");need("(");
    char *item=name();
    need("=>");need(item);need(".");
    char *key=name();
    need(")");
    for (const Json *row=rows->first;row;row=row->next) {
        const char *value=json_text(json_member(row,key));
        if (!*value || strchr(value,'/')) fail("invalid page key");
        build_url(format("%.*s/%s",(int)(param-pattern),pattern,value));
    }
}
// A literal outlet selects by the authored navigation key, even when
// following a link changes the active tab. Limit this projection to
// fixed, published tabs. Stack and split outlets have their own writers.
static bool fixed_tab_outlet(void) {
    if (!web_target || !tabbed || declared_splits || split_width || !count ||
        !nodes[0].nav_key || nodes[0].nav_key[0]!='"') return false;
    for (int i=0;i<route_count;++i) {
        const RouteDecl *r=&routes[i];
        if (!r->build || r->never || r->parent>=0 || !r->pattern_text ||
            strchr(r->pattern_text,':')) return false;
    }
    return true;
}
static void emit_build_pages(void) {
    if (!web_target) return;
    // A data-driven publication emits no runtime. For fixed build routes
    // with head bindings also publish the cold metadata of each live page.
    bool data=false, live=false;
    for (int i=0;i<route_count;++i) if (routes[i].param) data=true;
    bool never=false;
    for (int i=0;i<route_count;++i) never|=routes[i].never;
    if (hover_styles && !never) fail("hover styles require activate=never");
    if (never) {
        for (int i=0;i<route_count;++i) {
            RouteDecl *r=&routes[i];
            if (!r->never || r->parent>=0 || (r->pattern_text && strchr(r->pattern_text,':')))
                fail("expected fixed activate=never routes");
        }
    } else if (literal_pages) {
        live=true;
    } else if (!data) {
        live=fixed_tab_outlet();
        for (int i=0;i<count;++i) if (nodes[i].tag && eq(nodes[i].tag,"head")) live=true;
        if (!live || !route_count || !routes[0].pattern_text || !eq(routes[0].pattern_text,"/")) return;
        for (int i=0;i<route_count;++i)
            if (!routes[i].build || (routes[i].pattern_text && strchr(routes[i].pattern_text,':'))) return;
    }
    bool fallback=false;
    for (int i=0;i<route_count;++i) {
        RouteDecl *r=&routes[i];
        if (data && (!r->build || (!live && !r->component) || r->parent>=0)) fail("expected static page components");
        if (!r->pattern_text) fallback=true;
        else if (!r->param) build_url(r->pattern_text);
    }
    if (live) puts("#define EX_LIVE_PAGES 1");
    const char *api=live?"ex_live_page":"ex_build_page";
    printf("EX_API(%s) const char *%s(int i) {\n",api,api);
    puts("static const char *const pages[]={");
    for (int i=0;i<page_count;++i) printf("\"%s\",\n",page_urls[i]);
    if (fallback) puts("\"/404.html\",");
    printf("NULL};return i>=0 && i<%d ? pages[i] : \"\";}\n",page_count+fallback);
}
// A scalar data declaration supplies an immutable value to every view
// and function. Keep it inline so it cannot capture the current model.
static void scalar_data(char *id,Type t) {
    char *value;
    if (t==STRING) value=string();
    else if (t==BOOL) {
        if (take("true")) value="1";
        else { need("false"); value="0"; }
    } else {
        bool negative=take("-");
        space();
        if (!digit(*p)) fail("expected a number in data");
        value=number_literal();
        if (negative) value=format("(-%s)",value);
    }
    bind(id,(Expr){t,value},false);
    next();
}
