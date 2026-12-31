// A pages block changes the type of a resource from a record to a list
// of records. Detect it before parsing the optional token in the call.
static bool page_block_ahead(void) {
    char *at=p,*start=cursor;
    bool pages=false;
    while (start<limit) {
        p=start;
        if (!end()) {
            pages=p-start>indent && take("pages");
            break;
        }
        start+=strlen(start)+1;
    }
    p=at;
    return pages;
}

static int page_options(int level, int maximum, char **when) {
    if (indent != level) fail("expected a page limit");
    need("limit");
    int n = integer();
    if (n < 1 || n > maximum) fail("expected a page limit from 1 to %d", maximum);
    next();
    *when = NULL;
    if (indent == level && take("when")) {
        *when = as(expression(0), BOOL);
        next();
    }
    return n;
}

static const char *page_gate="1";
static bool page_problems;
static Expr page_failure_read(void) {
    space();
    char *id=alpha(*p) ? name() : NULL;
    if (!id || !take(")")) fail("[type-resource-pages-status] pass one paginated resource to failureMore");
    Binding *owner=lookup(id);
    for (int i=0;owner && i<resource_count;++i) {
        if (resources[i].name!=owner->name) continue;
        if (!resources[i].pages)
            fail("[type-resource-pages-status] failureMore requires a paginated resource, got '%s'",id);
        page_problems=source_problems=true;
        return (Expr){request_failure_type()|OPTIONAL,format("page_failure(&pages%d,request_failures+%d)",i,i)};
    }
    fail("[type-resource-pages-status] unknown resource '%s' passed to failureMore",id);
}

static void paged_resource(int i, SourceDecl *s) {
    ResourceDecl *r=&resources[i];
    if (s->live || s->post || s->count!=1 || s->types[0]!=STRING || !s->in_address[0] ||
        s->templated || r->events || s->result<RECORD || s->result>=ARRAY)
        fail("expected a page GET with one string URL parameter and a record result");
    char *token=name();
    need("??");
    char *first=as(look_expression(&address_reads,true),STRING);
    need(")");
    int level=block(indent);
    need("pages"); need(token); need(":"); need("string");
    next();
    if (indent!=level) fail("expected the next page token");
    need("next");
    char *row=name();
    need("=>"); need(row); need(".");
    char *key=name();
    Shape *shape=&shapes[s->result-RECORD];
    int field=0;
    while (field<shape->count && !eq(shape->fields[field],key)) ++field;
    if (field==shape->count || shape->types[field]!=(STRING|OPTIONAL))
        fail("expected an optional string page token");
    next();
    char *active;
    int n = page_options(level, MAX_REQUESTS - i, &active);
    r->conditional = active != NULL;
    if (!active) active = "1";
    if (indent==level && take("as")) {
        need("shape");
        if (type()!=s->result) fail("incorrect page shape");
        next();
    }
    // Give each accepted page its own response document. The tail uses
    // the same source, so headers and request limits apply to every page.
    http_members=true;
    r->pages=n;
    for (int j=1;j<n;++j)
        r[j]=(ResourceDecl){.name=r->name,.source=s};
    resource_count=i+n;
    for (int j=0;j<n;++j) r[j].after=-1;
    r[n-1].prepare=format("prepare_pages(&pages%d,page_rows%d,resources+%d,%d,"
        "(%s)&&(%s),%s,\"%s\",%s,\"%s\",model.refresh[%d]);",
        i,i,i,n,page_gate,active,s->url,s->params[0],first,key,i);
    bind(r->name,project(s->result|ARRAY,format("&pages%d.value",i)),false);
}

static void emit_pagination(void) {
    if (page_problems) {
        // The failed slot follows the accepted prefix. A repeated token
        // fails after HTTP decoding, so it has no transport error.
        puts("static const Json *page_failure(const PageSet *set, Result *errors) {\n"
             "if (!set->failedMore) return NULL;\n"
             "Result *error=errors+set->value.count;\n"
             "if (set->repeated) *error=(Result){.failed=1,.failure_code=\"pagination\","
             ".message=\"non-advancing pagination cursor\"};\n"
             "return result_error(error);\n}");
    }
    for (int i=0;i<resource_count;++i) if (resources[i].pages) {
        printf("static PageSet pages%d; static Json page_rows%d[%d];\n",i,i,resources[i].pages);
    }
}
