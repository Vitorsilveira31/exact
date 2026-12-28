// Keep the public language type string. Only a direct text binding may use
// decoded bytes with embedded zeroes. Other consumers require a C string.
typedef struct { char *text, *span; } LocationValue;
static LocationValue locations[MAX_LINES];
static int location_count;
static bool location_derive[MAX_LINES];
static char *location_string(char *span) {
    if (location_count==MAX_LINES) fail("too many location values");
    char *text=format("nav_string(%s)",span);
    locations[location_count++]=(LocationValue){text,span};
    return text;
}
static char *location_span(char *text) {
    for (int i=0;i<location_count;++i)
        if (locations[i].text==text) return locations[i].span;
    return NULL;
}

// Contract router declarations and expressions. Names are validated identifiers.
// URL literals use the same escaping as other Contract strings.
typedef struct {
    char *name, *fallback;
    bool identity, boolean, integer, negative, empty_default, read_as_text;
    EnumDecl *choices;
} QueryDecl;
static QueryDecl queries[MAX_LINES];
static int query_count, parameter_count;
typedef struct {
    QueryDecl *query, *captures;
    int queries, capture_count;
    char *name, *pattern, *detents, *component;
    int parent, tab, window;
    bool build, never;
    char *pattern_text, *match_path, *param, *empty;
    int width, min_width, min_pane, max_pane, pane_node, empty_node;
} RouteDecl;
static void enumerate_pages(RouteDecl *route);
static void emit_build_pages(void);
static RouteDecl routes[256];
static int route_count, tab_count, roots[EX_ROWS], tab_context = -1;
static bool client_routes, retains_route;
static bool tabbed, fragment_read, stack_read, depth_read;
static bool route_address_read;
static bool declared_splits, split_outlet;
static RouteDecl *screen_route;
static char *guard_pending, *guard_id, *guard_target, *guard_test;
static RouteDecl *guard_route, *guard_redirect;
static bool resetting;
static void window_mode(RouteDecl *r) {
    if (!web_target || !take("window")) return;
    need("=");
    if (take("reuse")) r->window=1;
    else if (take("single")) r->window=2;
    else {need("new");r->window=3;}
}
static unsigned guard_sources;
static char *router, *back_call, *navigate_call;
static char *active_stack = "(&model.tabs[model.nav.selected])";

static QueryDecl *route_query(const RouteDecl *route, const char *key) {
    for (int i=0; i<route->queries; ++i)
        if (eq(route->query[i].name,key)) return &route->query[i];
    return NULL;
}

static bool typed_routes;
static void route_kind(QueryDecl *param, char *kind) {
    if (eq(kind,"string")) return;
    param->boolean=eq(kind,"bool");
    param->negative=eq(kind,"int");
    param->integer=param->negative || eq(kind,"uint");
    if (!param->boolean && !param->integer) {
        param->choices=enum_for(enum_type(kind));
        if (!param->choices) fail("unknown route parameter type '%s'",kind);
    }
}

static void route_captures(RouteDecl *route) {
    route->captures=queries+parameter_count;
    const char *at=route->pattern_text;
    while ((at=strstr(at,"/:"))) {
        if (parameter_count==MAX_LINES) fail("too many route parameters");
        QueryDecl *param=queries+parameter_count++;
        ++route->capture_count;
        at+=2;
        size_t n=strcspn(at,":/");
        if (!n) fail("expected path parameter");
        for (size_t i=0;i<n;++i)
            if (!alpha(at[i]) && at[i]!='$' && !(i && digit(at[i]))) fail("invalid path parameter");
        param->name=format("%.*s",(int)n,at);
        for (QueryDecl *q=route->captures;q<param;++q)
            if (eq(q->name,param->name)) fail("route-pattern: repeated path parameter '%s'",param->name);
        at+=n;
        if (*at!=':') continue;
        ++at;
        while (*at==' ') ++at;
        n=strcspn(at,"/");
        route_kind(param,format("%.*s",(int)n,at));
        at+=n;
        if (param->choices || param->negative || param->boolean) typed_routes=true;
    }
}

static int path_dots(const char *s, size_t n) {
    int count=0;
    while (n && count<2) {
        if (*s=='.') { ++s; --n; }
        else if (n>=3 && s[0]=='%' && s[1]=='2' && (s[2]=='e' || s[2]=='E')) {
            s+=3; n-=3;
        } else return 0;
        ++count;
    }
    return n ? 0 : count;
}

// Compare the serialized path, as exact-location does. Queries and fragments
// do not affect which route owns a location.
static char *location_path(const char *url) {
    static const char hex[]="0123456789ABCDEF";
    char clean[CAP], result[3*CAP+2];
    int n=0, out=0;
    if (*url=='/') ++url;
    size_t len=strlen(url);
    while (len && (unsigned char)url[len-1]<=' ') --len;
    for (size_t i=0;i<len && url[i]!='?' && url[i]!='#';++i)
        if (!strchr("\t\n\r",url[i])) clean[n++]=url[i];
    clean[n]=0;
    for (const char *s=clean;;) {
        size_t size=strcspn(s,"/\\");
        int dots=path_dots(s,size);
        if (dots==2) while (out && result[--out]!='/') {}
        if (!dots || !s[size]) result[out++]='/';
        if (!dots) for (size_t j=0;j<size;++j) {
            unsigned char c=s[j];
            if (c<0x21 || c>0x7e || strchr("\"<>`^{}|",c)) {
                result[out++]='%';
                result[out++]=hex[c>>4];
                result[out++]=hex[c&15];
            } else result[out++]=c;
        }
        if (!s[size]) break;
        s+=size+1;
    }
    return format("%.*s",out,result);
}

// A parameter absorbs any one nonempty segment. A literal cannot cover
// all the values of a parameter in a later pattern.
static bool covers_path(const char *pattern,const char *path) {
    if (!pattern || !path) return false;
    while (*pattern && *path) {
        ++pattern; ++path;
        size_t a=strcspn(pattern,"/"), b=strcspn(path,"/");
        if (*pattern==':' ? !b : a!=b || memcmp(pattern,path,a)) return false;
        pattern+=a; path+=b;
    }
    return !*pattern && !*path;
}

static void validate_route(RouteDecl *r) {
    const char *path=r->pattern_text;
    if (path) {
        if ((unsigned char)path[strlen(path)-1]<=' ') fail("route-pattern: trailing space");
        for (const char *s=path; *s && path[1];) {
            ++s;
            size_t n=strcspn(s,"/");
            if (!n || path_dots(s,n)) fail("route-pattern: empty or dot segment in '%s'",r->name);
            if (*s!=':') for (size_t j=0;j<n;++j)
                if ((unsigned char)s[j]<' ' || strchr(":?#*(){}+\\",s[j]))
                    fail("route-pattern: invalid literal in '%s'",r->name);
            s+=n;
        }
        r->match_path=location_path(path);
        for (RouteDecl *earlier=routes;earlier<r;++earlier)
            if (!earlier->param && covers_path(earlier->match_path,r->match_path))
                fail("route-shadowed: '%s' already matches '%s'",earlier->name,r->name);
    }
    for (int parent=r->parent;parent>=0;parent=routes[parent].parent) {
        RouteDecl *owner=&routes[parent];
        if (!owner->pattern_text) fail("route-parent-param: notfound cannot be a parent");
        for (int i=0;i<owner->capture_count;++i) {
            const char *key=owner->captures[i].name;
            int j=0;
            while (j<r->capture_count && !eq(r->captures[j].name,key)) ++j;
            if (j==r->capture_count) fail("route-parent-param: '%s' needs '%s'",r->name,key);
        }
    }
}

static bool route_integer(const char *text, bool signed_value) {
    if (signed_value && *text=='-') {
        ++text;
        if (*text=='0') return false;
    }
    size_t n=strspn(text,"0123456789");
    return n && !text[n] && (n==1 || *text!='0') &&
           (n<16 || (n==16 && strcmp(text,"9007199254740991")<=0));
}

static void query_default(QueryDecl *q) {
    q->fallback="\"\"";
    if (!take("=")) return;
    space();
    char literal[CAP];
    if (*p=='"') {
        q->fallback=string();
        if (!decoded_bytes(q->fallback,literal)) fail("invalid query default");
    } else {
        char *start=p;
        if (alpha(*p)) name();
        else {take("-");number_literal();}
        if (p-start>=CAP) fail("oversized query default");
        memcpy(literal,start,p-start);
        literal[p-start]=0;
        q->fallback=format("\"%s\"",literal);
    }
    if (!*literal) q->empty_default=q->boolean || q->integer || q->choices;
    else if ((q->boolean && !eq(literal,"true") && !eq(literal,"false")) ||
             (q->integer && !route_integer(literal,q->negative)) ||
             (q->choices && !find_variant(q->choices,literal)))
        fail("route-param-type: invalid default for '%s'",q->name);
}

static void route_queries(RouteDecl *route) {
    route->query=queries+parameter_count;
    do {
        if (parameter_count==MAX_LINES) fail("too many query parameters");
        ++query_count;
        QueryDecl *query=&queries[parameter_count++];
        query->name=name();
        if (route_query(route,query->name)) fail("duplicate query parameter '%s'",query->name);
        space();
        if (*p==':' && !end()) {
            need(":");
            route_kind(query,name());
            if (query->integer || query->boolean || query->choices) typed_routes=true;
        }
        query->identity=take("identity");
        query_default(query);
        if (!query->identity) query->identity=take("identity");
        ++route->queries;
    } while (take("&"));
}

// Match the outlet's declared props, without inserting query defaults
// into the visit URL or changing a direct searchParam read.
static Expr outlet_argument(const RouteDecl *route,char *key,Type type,Expr fallback) {
    char *visit=route->width ? format("nav_recent(%s,\"%s\")",active_stack,route->name)
                             : format("nav_top(%s)",active_stack);
    Type text=id_type(type) && !numeric_id(type) ? type : STRING;
    QueryDecl *param=NULL;
    for (int i=0;i<route->capture_count;++i)
        if (eq(route->captures[i].name,key)) param=route->captures+i;
    bool query=!param;
    if (query) param=route_query(route,key);
    if (param) {
        if (!query && type==NUMBER && param->integer && !param->negative)
            return (Expr){NUMBER,format("nav_id_param(%s,\"%s\")",visit,key)};
        char *span=query ? format("nav_query(%s,%s,\"%s\")",buffer(),visit,key) :
                           format("nav_parameter(%s,%s,\"%s\",1)",buffer(),visit,key);
        if (query && !eq(param->fallback,"\"\"")) span=format("nav_default(%s,%s)",span,param->fallback);
        if (param->boolean && type==BOOL) return (Expr){BOOL,format("equal(nav_string(%s),\"true\")",span)};
        if (param->integer && (type==NUMBER || (id_type(type) && numeric_id(type)))) {
            char *number=format("nav_integer(%s)",span);
            return (Expr){type,type==NUMBER ? number : format("decimal(%s,%s)",buffer(),number)};
        }
        if (type!=text) fail("route-param-type: incompatible prop '%s'",key);
        param->read_as_text=true;
        return (Expr){text,location_string(span)};
    }
    if (eq(key,"visitId")) return (Expr){text,format("decimal(%s,%s->id)",buffer(),visit)};
    if (eq(key,"url")) return (Expr){text,format("%s->url",visit)};
    if (eq(key,"entry")) return (Expr){ENTRY,visit};
    if (fallback.code) return fallback;
    fail("missing route prop '%s'",key);
}

static RouteDecl *named_route(char *code) {
    char literal[CAP];
    if (decoded_bytes(code,literal))
        for (int i=0;i<route_count;++i)
            if (eq(routes[i].name,literal)) return &routes[i];
    fail("expected a declared route name literal");
}

static char *path_value(const QueryDecl *param, Expr value) {
    if (param->boolean) return format("(%s?\"true\":\"false\")",as(value,BOOL));
    if (param->choices) return as(value,STRING);
    if (value.type==NUMBER) return format("decimal(%s,%s)",buffer(),value.code);
    if (param->integer && (!id_type(value.type) || !numeric_id(value.type)))
        fail("type-argument: expected a number or numeric ID for '%s'",param->name);
    return key_text(value);
}

#include "compile-route-fragments.h"
static Expr route_path(void) {
    char *route=as(expression(0),STRING), *args="", *query="", *keys[MAX_ARGS];
    int count=0, positional=0;
    char literal[CAP], *owner=NULL;
    if (decoded_bytes(route,literal) && !strncmp(literal,"./",2)) {
        RouteDecl *child=relative_route(literal+2);
        route=data_string(child->name,(int)strlen(child->name));
        owner=format("nav_recent(%s,\"%s\")",active_stack,outlet_route->name);
        for (int i=0;i<outlet_route->capture_count;++i) {
            const char *key=outlet_route->captures[i].name;
            if (i>=child->capture_count || !eq(child->captures[i].name,key))
                fail("route-parent-param: expected '%s' in the child path",key);
            args=format("%snav_param(%s,%s,\"%s\",true),",args,buffer(),owner,key);
            ++positional;
        }
    }
    RouteDecl *decl=named_route(route);
    while (take(",")) {
        space();
        char *start=p,*key=alpha(*p) ? name() : NULL;
        if (key && take("=") && *p!='=' && *p!='>') {
            const QueryDecl *param=route_query(decl,key);
            if (!param) fail("unknown query parameter '%s'",key);
            if (count==MAX_ARGS) fail("too many named query arguments");
            for (int i=0;i<count;++i)
                if (eq(keys[i],key)) fail("duplicate query argument '%s'",key);
            keys[count++]=key;
            char *text=path_value(param,expression(0));
            query=format("%s\"%s\",%s,",query,key,text);
        } else {
            if (count) fail("path parameters must precede query arguments");
            p=start;
            if (positional==decl->capture_count) fail("too many path parameters");
            char *arg=path_value(decl->captures+positional++,expression(0));
            args=format("%s%s,",args,arg);
        }
    }
    need(")");
    if (positional!=decl->capture_count) fail("missing path parameter");
    char *call=owner ? format("nav_relative(%s,\"%s\",",owner,outlet_route->name) : "nav_path(";
    return (Expr){STRING,format("%s%s,route_table,%s,(const char*[]){%sNULL},%s)",
        call,buffer(),route,args,count ? format("(const char*[]){%sNULL}",query) : "NULL")};
}

static char *split_condition(const RouteDecl *r) {
    return format("(model.split_folded||model.split_room>=%d)",r->min_width);
}

static void split_declaration(RouteDecl *r) {
    declared_splits=true;
    space();
    if (isupper((unsigned char)*p)) r->component=name();
    for (;;) {
        int *field;
        if (take("width")) field=&r->width;
        else if (take("minWidth")) field=&r->min_width;
        else if (take("minPane")) field=&r->min_pane;
        else if (take("maxPane")) field=&r->max_pane;
        else if (take("empty")) {
            if (r->empty) fail("duplicate empty pane");
            need("=");
            r->empty=name();
            continue;
        } else break;
        if (*field) fail("duplicate split dimension");
        need("=");
        *field=integer();
        if (*field<=0) fail("expected a positive split dimension");
    }
    if (!r->width) r->width=320;
    if (!r->min_width) r->min_width=600;
    if (r->width>=r->min_width) fail("minWidth must exceed width");
    if ((r->min_pane || r->max_pane) && (!r->min_pane || r->min_pane>=r->max_pane ||
        r->width<r->min_pane || r->width>r->max_pane)) fail("invalid split pane bounds");
    int parents=0;
    for (int i=r->parent;i>=0;i=routes[i].parent) {
        const RouteDecl *outer=&routes[i];
        if (!outer->width) continue;
        int minimum=outer->min_pane ? outer->min_pane : outer->width;
        if (++parents>1 || r->min_width<outer->min_width ||
            (r->min_pane && minimum>=r->min_width-r->min_pane)) fail("invalid nested split");
    }
}

static void route_block(int level, int parent,bool fragment) {
    enter();
    while (indent == level) {
        if (parent<0 && route_fragment_header()) {
            skip_route_body(level);
            continue;
        }
        char *use=route_fragment_call();
        if (use) {
            if (parent<0) fail("syntax-expected: mount a fragment under a route");
            RouteFragment *definition=find_route_fragment(use);
            mounted_fragments=true;
            next();
            Position after=position();
            restore(definition->body);
            route_block(indent,parent,true);
            restore(after);
            continue;
        }
        if (shop_app && take("redirect")) {
            string();need("->");name();next();continue;
        }
        if (route_count == 256) fail("too many routes");
        int index = route_count++;
        RouteDecl *r = &routes[index];
        bool tab = take("tab");
        r->name = name();
        if (fragment) r->name=format("%s.%s",routes[parent].name,r->name);
        for (int i = 0; i < index; ++i)
            if (eq(routes[i].name, r->name)) fail("route-duplicate: duplicate route '%s'", r->name);
        if (tab) {
            if (parent >= 0 || tab_count == EX_ROWS) fail("expected up to 16 top-level tabs");
            tabbed = true;
            r->tab = tab_count;
            roots[tab_count++] = index;
        } else
            r->tab = parent < 0 ? 0 : routes[parent].tab;
        r->parent = parent;
        if (eq(r->name, "notfound")) {
            if (tab || index == 0) fail("invalid notfound route");
            r->pattern = "\"\"";
        } else {
            space();
            if (p[0] != '"' || (!fragment && p[1] != '/')) fail("a route must start with /");
            r->pattern = string();
            char path[CAP];
            if (!decoded_bytes(r->pattern,path)) fail("invalid route pattern");
            if (fragment) {
                const char *base=routes[parent].pattern_text;
                if (!base) fail("syntax-expected: fragments need a named route");
                size_t n=strlen(base);
                while (n && base[n-1]=='/') --n;
                r->pattern_text=format("%.*s/%s",(int)n,base,path);
                r->pattern=data_string(r->pattern_text,(int)strlen(r->pattern_text));
            } else r->pattern_text=format("%s",path);
            route_captures(r);
            if (take("?")) route_queries(r);
            if (take("modal")) {
                r->detents = "\"\"";
                if(duo && take("sizing")){need("=");string();}
                if (take("detents")) {
                    need("=");
                    r->detents = string();
                }
            }
        }
        space();
        if (web_target && !duo && take("split")) split_declaration(r);
        if(duo && (*p && *p!=':')) {
            if(take("fullscreen")) r->detents="\"large\"";
            else if(!r->detents)need("split");
            while(!end()){
                name();need("=");space();
                if(*p=='"')string();
                else if(digit(*p))integer();
                else name();
            }
        }
        window_mode(r);
        space();
        if (isupper((unsigned char)*p)) r->component=name();
        if (!r->window) window_mode(r);
        if (take("render")) {
            need("=");
            if (web_target && take("client")) client_routes=true;
            else if (!take("request")) {
                need("build");
                r->build=true;
                if (take("pages")) enumerate_pages(r);
                if (web_target && take("activate")) {
                    need("="); need("never");
                    r->never=true;
                }
            }
            space();
            if (!r->component && isupper((unsigned char)*p)) r->component=name();
        }
        validate_route(r);
        next();
        if (web_target && indent>level && take("when")) {
            if (guard_route || index==0) fail("expected a single guarded leaf route");
            guard_route=r;
            guard_id=name();
            need("else"); need("redirect");
            guard_target=name();
            next();
            if (indent>level) fail("expected a single guard on a leaf");
        } else if (indent > level) route_block(indent, index,fragment);
        if (r->width && route_count==index+1) fail("split route needs a child");
    }
    --depth;
}
static void parse_routes(void) {
    router = name();
    if (web_target && take("pending")) { need("="); guard_pending=name(); }
    int level=block(0);
    index_route_fragments(level);
    route_block(level,-1,false);
    if (!tabbed) tab_count = 1;
    if (!route_count) fail("route-pattern: missing root");
    for (int i=0;i<tab_count;++i)
        if (routes[roots[i]].capture_count) fail("route-pattern: expected a literal root");
    bool boot=false;
    for (int i=0;i<route_count;++i)
        if (!routes[i].match_path || eq(routes[i].match_path,"/")) boot=true;
    if (!boot) fail("route-root: declare / or notfound");
    if (guard_route && !guard_pending) {
        for (int i=0;i<route_count;++i)
            if (eq(routes[i].name,guard_target)) guard_redirect=&routes[i];
        if (!guard_redirect || guard_redirect==guard_route || !guard_redirect->pattern_text ||
            strchr(guard_redirect->pattern_text,':')) fail("expected a static guard redirect");
    }
    if (guard_pending) {
        if (!guard_route || tabbed || declared_splits || query_count || !eq(routes[0].pattern_text,"/"))
            fail("expected a guarded route under a static root");
        for (int j=0;j<route_count;++j) {
            RouteDecl *r=&routes[j];
            if (r->detents || r->build || !r->component || (r->pattern_text && strchr(r->pattern_text,':')))
                fail("expected static guarded paths with components");
            if (eq(r->name,guard_target)) guard_redirect=r;
            if (j && r->parent<0 && r->pattern_text) r->parent=0;
        }
        if (!guard_redirect || guard_redirect==guard_route || !guard_redirect->pattern_text)
            fail("invalid guard redirect");
    }
}

static void emit_constraints(RouteDecl *route) {
    bool first=true;
    for (int query=0;query<=1;++query) {
        int n=query ? route->queries : route->capture_count;
        QueryDecl *params=query ? route->query : route->captures;
        for (int i=0;i<n;++i) {
            QueryDecl param=params[i];
            if (param.empty_default && !param.read_as_text)
                fail("route-param-type: empty default needs a text prop for '%s'",param.name);
            if (!param.boolean && !param.integer && !param.choices) continue;
            if (first) printf("(const RouteRule[]){");
            first=false;
            printf("{\"%s\",%d,%d,%d,",param.name,query,param.integer,param.negative);
            if (param.choices) {
                printf("(const char *const[]){");
                for (int k=0;k<param.choices->count;++k)
                    printf("\"%s\",",variants[param.choices->first+k].name);
                printf("NULL}");
            } else printf("NULL");
            printf("},");
        }
    }
    printf(first ? "NULL" : "{0}}");
}
static void emit_routes(void) {
    if (!router) return;
    emit_build_pages();
    if (client_routes) puts("#define EX_CLIENT_ROUTES 1");
    if (fragment_read) puts("#define EX_ROUTE_FRAGMENT 1");
    puts("#define EX_ROUTES 1\nstatic const Route routes[] = {");
    for (int i = 0; i < route_count; ++i) {
        RouteDecl r = routes[i];
        printf("{\"%s\",%s,%d,%d,", r.name, r.pattern, r.parent, r.tab);
        bool first=true;
        for (int k=0;k<r.queries;++k) if (r.query[k].identity) {
            if (first) printf("(const char *const[]){");
            first=false;
            printf("\"%s\",%s,",r.query[k].name,r.query[k].fallback);
        }
        printf(first ? "NULL" : "NULL}");
        if (typed_routes) {
            printf(",");
            emit_constraints(&r);
        }
        puts("},");
    }
    puts("};\nstatic const int roots[] = {");
    for (int i = 0; i < tab_count; ++i)
        printf("%d,", roots[i]);
    printf("};\nstatic const RouteTable route_table={routes,roots,%d,%d,%d};\n", route_count, tab_count,
           tabbed);
}

// Test data sources may return the built-in records. Preserve field order,
// including the first occurrence of each capture (contract/types/src/routes.rs).
static Type oracle_entry, oracle_router, oracle_files;
static void oracle_route_shapes(void) {
    if (!test_oracle || !router || entry_shape) return;
    char *save=p;
    bool route=take("Entry") || take("Router");
    p=save;
    if (!route) return;
    Shape params={.name="Params"};
    for (int i=0;i<route_count;++i) {
        for (int c=0;c<routes[i].capture_count;++c) {
            char *key=routes[i].captures[c].name;
            int j=0;
            while (j<params.count && !eq(params.fields[j],key)) ++j;
            if (j<params.count) continue;
            if (j==MAX_FIELDS) fail("too many route parameters");
            params.fields[j]=key;
            params.types[params.count++]=STRING;
        }
    }
    Type param=imported_shape(params);
    oracle_entry=imported_shape((Shape){.name="Entry",.count=6,
        .fields={"id","name","url","tab","params","fragment"},
        .types={NUMBER,STRING,STRING,STRING,param,STRING}});
    Type tab=imported_shape((Shape){.name="Tab",.count=2,.fields={"name","stack"},
                                    .types={STRING,ARRAY|oracle_entry}});
    oracle_router=imported_shape((Shape){.name="Router",.count=3,.fields={"tab","tabs","next"},
                                        .types={STRING,ARRAY|tab,NUMBER}});
    entry_shape=true;
}
static Expr oracle_shared_files(Expr entry,char *name) {
    if (!oracle_entry || entry.type!=oracle_entry) fail("expected a source Entry");
    if (!oracle_files) {
        Type picked=imported_shape((Shape){.name="Picked",.count=7,
            .fields={"path","name","type","size","width","height","duration"},
            .types={STRING,STRING,STRING,NUMBER,NUMBER|OPTIONAL,NUMBER|OPTIONAL,NUMBER|OPTIONAL}});
        oracle_files=imported_shape((Shape){.name="SharedFiles",.count=3,
            .fields={"files","dropped","pending"},.types={ARRAY|picked,NUMBER,NUMBER}});
    }
    return (Expr){oracle_files,format("oracle_shared(%s,%s)",entry.code,name)};
}

static bool oracle_router_value(const Binding *b) {
    return oracle_router && b && b->value.type==oracle_router;
}
static char *install_router(const Binding *b) {
    return format("oracle_route(route_table,%s,&pending.nav,pending.tabs);",b->value.code);
}
static char *saved_stacks[MAX_LINES];
static int saved_router(const Binding *b) {
    if (b && b->writable && b->value.type==STACK)
        for (int i=0;i<MAX_LINES;++i)
            if (saved_stacks[i]==b->value.code) return i;
    return -1;
}
static char *save_router(const char *dest,int slot) {
    return format("%s.s%d=model.nav;for(int j=0;j<%d;++j)%s.savedTabs%d[j]=model.tabs[j];",
                  dest,slot,tab_count,dest,slot);
}
// Restoring a snapshot must not recycle ids issued since it was saved.
static bool saved_navigation;
static char *restore_router(int slot) {
    saved_navigation=true;
    return format("pending.nav=model.s%d;"
                  "if(pending.nav.next<model.nav.next) pending.nav.next=model.nav.next;"
                  "for(int j=0;j<%d;++j)pending.tabs[j]=model.savedTabs%d[j];",slot,tab_count,slot);
}
// Only a literal location or template is checked here. State and action
// arguments may contain a runtime location, including one handled by notfound.
static void check_location(const char *start,const char *end,const char *value) {
    int groups=0;
    while (start<end && (*start=='(' || *start==' ' || *start=='\t')) {
        if (*start=='(') ++groups;
        ++start;
    }
    if (start==end || (*start!='"' && *start!='`')) return;
    char delimiter=*start++;
    while (start<end && *start!=delimiter) {
        if (*start=='\\' && start+1<end) ++start;
        ++start;
    }
    if (start==end) return;
    ++start;
    while (start<end) {
        if (*start==')') --groups;
        else if (*start!=' ' && *start!='\t') return;
        ++start;
    }
    if (groups) return;
    if (delimiter=='`') fail("route-template: use path() for computed locations");
    char raw[CAP];
    if (!decoded_bytes(value,raw)) return;
    char *address=location_path(raw);
    for (int i=0;i<route_count;++i)
        if (covers_path(routes[i].match_path,address)) return;
    fail("route-no-match: no declared route for '%s'",raw);
}
static char *nav_operation(void) {
    char *op = name();
    // web/src/route_moves.rs includes reset among the history operations.
    if (check_only && web_target && (eq(op,"back") || eq(op,"select") || eq(op,"reset")))
        retains_route=true;
    char *verb = web_target && eq(op,"reset") ? "NAV_RESET" : eq(op, "back")      ? "NAV_BACK"
                 : eq(op, "select")  ? "NAV_SELECT"
                 : eq(op, "push")    ? "NAV_PUSH"
                 : eq(op, "replace") ? "NAV_REPLACE"
                 : eq(op, "open")    ? "NAV_OPEN"
                 : eq(op, "go")      ? "NAV_GO"
                                     : NULL;
    if (!verb) fail("unsupported route action '%s'", op);
    need("(");
    char *load="";
    if (!take(router)) {
        space();
        char *start=p;
        Binding *target=lookup(name());
        int saved=saved_router(target);
        if (oracle_router_value(target)) load=install_router(target);
        else if (web_target && saved>=0) load=restore_router(saved);
        else if (web_target && take("(")) {
            p=start;
            enter();
            load=nav_operation();
            --depth;
        } else fail("expected a router");
    }
    char *arg = "\"\"";
    if (!eq(op, "back")) {
        need(",");
        char *start=p;
        arg = as(look_expression(&address_reads,true), STRING);
        if (!eq(op,"select")) check_location(start,p,arg);
    }
    need(")");
    if (eq(op,"reset")) {
        if (*load) fail("reset needs the active router");
        resetting=true;
        if (!guard_pending)
            return format("if(nav_apply(route_table,&pending.nav,pending.tabs,NAV_RESET,%s))pending.reset_id=pending.nav.next;",arg);
        return format("if(nav_apply(route_table,&pending.nav,pending.tabs,NAV_RESET,%s)){"
                      "pending.guard_reset=pending.nav.next; pending.recheck=true;}",arg);
    }
    return format("%snav_apply(route_table,&pending.nav,pending.tabs,%s,%s);", load, verb, arg);
}

static char *nav_statement(void){
    need("=");
    space();
    char *at=p;
    char *op=name();
    p=at;
    Binding *local_nav=lookup(op);
    if (oracle_router_value(local_nav)) {
        need(op);
        return install_router(local_nav);
    }
    int saved=saved_router(local_nav);
    if (saved>=0) {
        need(op);
        if (web_target) return restore_router(saved);
        return format("pending.nav=model.s%d;for(int j=0;j<%d;++j)pending.tabs[j]=model.savedTabs%d[j];",
                      saved,tab_count,saved);
    }
    if (local_nav && local_nav->value.type==STACK && !strncmp(local_nav->value.code,"(&preview",9)) {
        int slot=atoi(local_nav->value.code+9);
        need(op);
        return format("pending.nav=preview%d_nav;for(int j=0;j<%d;++j) pending.tabs[j]=preview%d[j];",
                      slot,tab_count,slot);
    }
    if((web_target && eq(op,"reset")) || eq(op,"go") || eq(op,"push") || eq(op,"back") || eq(op,"open") || eq(op,"select") || eq(op,"replace"))
        return nav_operation();
    char *cond=as(expression(-1),BOOL);
    need("?");
    char *yes=nav_operation();
    need(":");
    char *no=nav_operation();
    return format("if(%s){%s}else{%s}",cond,yes,no);
}
// Fold slice(0, visits.map(...id).indexOf(id)).at(-1) to a direct
// search on the existing stack, retaining its original visit IDs.
static Expr stack_predecessor(Expr x) {
    need("(");need("0");need(",");
    Binding *b=lookup(name());
    if(!b || b->value.type!=STACK || !eq(b->value.code,x.code))fail("expected this navigation stack");
    need(".");need("map");need("(");char *v=name();need("=>");need(v);need(".");need("id");need(")");
    need(".");need("indexOf");need("(");char *key=as(expression(0),NUMBER);need(")");need(")");
    need(".");need("at");need("(");need("-");need("1");need(")");
    return (Expr){ENTRY|OPTIONAL,format("nav_previous(%s,%s)",x.code,key)};
}
static Expr route_call(char *id) {
    if (eq(id, "fragment")) {
        fragment_read=true;
        Expr entry=expression(0);
        need(")");
        if (oracle_entry && entry.type==oracle_entry)
            return (Expr){STRING,format("oracle_entry_text(%s,\"fragment\")",entry.code)};
        return (Expr){STRING,format("(%s)->fragment",as(entry,ENTRY))};
    }
    char *stack=active_stack;
    if (!take(router)) {
        Binding *target=lookup(name());
        if (oracle_router_value(target)) stack=format("oracle_route(route_table,%s,NULL,NULL)",target->value.code);
        else if (target && target->value.type==STACK && (eq(id,"top") || saved_router(target)>=0))
            stack=target->value.code;
        else fail("expected navigation value");
    }
    need(")");
    if (eq(id, "top")) return (Expr){ENTRY, format("nav_top(%s)", stack)};
    if (eq(id, "stack")) {
        stack_read=true;
        return (Expr){STACK, stack};
    }
    depth_read=true;
    return (Expr){NUMBER, format("%s->count", stack)};
}

static Expr route_member(Expr x) {
    char *field = name();
    if (x.type == TAB) {
        if (eq(field, "stack")) return (Expr){STACK, x.code};
        if (eq(field, "name")) return (Expr){STRING, format("(%s)->name", x.code)};
    }
    if (x.type == ENTRY) {
        if (eq(field, "params")) {
            need(".");
            char *span=format("nav_parameter(%s,%s,\"%s\",1)",buffer(),x.code,name());
            return (Expr){STRING,location_string(span)};
        }
        if (eq(field, "id")) return (Expr){NUMBER, format("(%s)->id", x.code)};
        if (eq(field,"url") || eq(field,"fragment")) route_address_read=true;
        if (eq(field, "name") || eq(field, "tab") || eq(field, "url") || eq(field,"fragment"))
            return (Expr){STRING, format("(%s)->%s", x.code, field)};
    }
    fail("unknown route property '%s'", field);
}

// Do not copy a NavStack (and all its URL storage) to filter a
// presentation. Give each possible visit its own predicate buffers.
static void visit_predicates(char **conditions,char *stack) {
    need("filter");need("(");
    bool parens=take("(");
    char *item=name();
    char *index=parens && take(",") ? name() : NULL;
    if (parens) need(")");
    need("=>");
    char *predicate=p;
    int outer=bound;
    for (int j=0;j<EX_ROWS;++j) {
        p=predicate;
        bind(item,(Expr){ENTRY,format("nav_frame(%s,%d)",stack,j)},false);
        if (index) bind(index,(Expr){NUMBER,format("%d",j)},false);
        conditions[j]=as(expression(0),BOOL);
        bound=outer;
    }
    need(")");
}

static Expr stack_map(Expr x) {
    need("(");
    bool paren = take("(");
    char *id = name();
    if (paren) need(")");
    need("=>");
    need(id);
    need(".");
    if (take("id")) {
        need(")");
        return (Expr){VISIT_IDS,x.code};
    }
    need("url");
    need(")");
    return (Expr){LIST, format("nav_urls(%s,%s)", list_buffer(), x.code)};
}
