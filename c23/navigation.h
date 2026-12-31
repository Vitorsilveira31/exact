// Private to exact.c. A route entry owns its URL and fragment. Copying the
// model therefore also snapshots every tab without rebasing any pointers.
#ifdef EX_TYPED_ROUTES
typedef struct {
    const char *key;
    bool query, integer, negative;
    const char *const *choices;
} RouteRule;
#endif
typedef struct {
    const char *name, *pattern;
    int parent, tab;
    const char *const *identity; // name/default pairs, terminated by NULL
#ifdef EX_TYPED_ROUTES
    const RouteRule *rules;
#endif
} Route;
typedef struct {
    const Route *routes;
    const int *roots;
    int count, tabs, tabbed;
} RouteTable;
#ifdef EX_ROUTE_REDIRECTS
typedef struct {
    Route source;
    int target;
} RouteRedirect;
static const RouteRedirect route_redirects[EX_ROUTE_REDIRECTS];
#endif
typedef struct {
    int id;
    const char *name, *tab, *pattern;
    char url[CAP], fragment[CAP], location[CAP];
} Visit;
typedef struct {
    const char *name;
    int count;
    Visit entries[EX_ROWS];
} NavStack;
typedef struct {
    int selected, next;
} Navigation;
enum { NAV_PUSH, NAV_REPLACE, NAV_SELECT, NAV_OPEN, NAV_BACK, NAV_GO, NAV_RESET };

static Visit *nav_last(NavStack *s) { return &s->entries[s->count - 1]; }
[[maybe_unused]] static const Visit *nav_top(const NavStack *s) { return &s->entries[s->count - 1]; }

// Hidden slots still bind attributes. Give them a valid visit.
[[maybe_unused]] static const Visit *nav_frame(const NavStack *s, int row) {
    return row < s->count ? s->entries + row : nav_top(s);
}

[[maybe_unused]] static const Visit *nav_recent(const NavStack *s, const char *name) {
    for (int j = s->count - 1; j >= 0; --j)
        if (equal(s->entries[j].name,name)) return &s->entries[j];
    // Supplies valid strings even when the matching template is hidden.
    return nav_top(s);
}

static bool nav_one_of(const Visit *visit,const char *const *names) {
    for (;*names;++names) if (equal(visit->name,*names)) return true;
    return false;
}
[[maybe_unused]] static const Visit *nav_recent_any(const NavStack *s,const char *const *names) {
    for (int i=s->count-1;i>=0;--i)
        if (nav_one_of(&s->entries[i],names)) return s->entries+i;
    return nav_top(s);
}

static int nav_write(char *buf, int at, int c) {
    if (at >= CAP - 1) {
        overflow = 1;
        return at;
    }
    buf[at] = (char)c;
    buf[at + 1] = 0;
    return at + 1;
}
static int nav_encode(char *buf, int at, unsigned char c) {
    const char *hex = "0123456789ABCDEF";
    at = nav_write(buf, at, '%');
    at = nav_write(buf, at, hex[c >> 4]);
    return nav_write(buf, at, hex[c & 15]);
}

[[maybe_unused]] static const char *escape_html(char *out, const char *s) {
    int n=0;
    out[0]=0;
    for (; *s && !overflow; ++s) {
        const char *entity=*s=='&' ? "&amp;" : *s=='<' ? "&lt;" : *s=='>' ? "&gt;" :
                           *s=='"' ? "&quot;" : *s=='\'' ? "&#39;" : NULL;
        if (!entity) n=nav_write(out,n,*s);
        else while (*entity) n=nav_write(out,n,*entity++);
    }
    return out;
}

[[maybe_unused]] static const char *encode_uri_component(char *out, const char *s) {
    int n=0;
    out[0]=0;
    for(;*s && !overflow;++s) {
        unsigned char c=*s;
        bool safe=(c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9');
        for(const char *ok="-_.!~*'()";*ok;++ok)if(c==*ok)safe=true;
        n=safe?nav_write(out,n,c):nav_encode(out,n,c);
    }
    return out;
}

// Refusing a path during a link projection clears only its href. The
// same invalid parameter during an action must refuse the whole action.
static bool projecting_link, refused_path;
static const char *nav_encode_segment(char *out, const char *s) {
    if (!*s || equal(s,".") || equal(s,"..")) {
        if (projecting_link) refused_path=true;
        else overflow=1;
        return "";
    }
    return encode_uri_component(out,s);
}

// The Web encodeRouteSegment builtin refuses path separators. Keep
// implicit route parameters on their own encoding path.
[[maybe_unused]] static const char *web_encode_segment(char *out, const char *s) {
    for (const char *at=s; *at; ++at)
        if (*at=='/' || *at=='\\') return nav_encode_segment(out,"");
    return nav_encode_segment(out,s);
}

static void nav_arrive(Visit *entry, const char *fragment) {
    copy_text(entry->fragment, fragment);
    if (*fragment) {
        char suffix[CAP];
        join(suffix, "#", fragment);
        join(entry->location, entry->url, suffix);
    } else
        copy_text(entry->location, entry->url);
}

// A fragment participates in the displayed location but not visit identity.
static void nav_url(Visit *entry, const char *s) {
    int size = 0;
    while (*s && (unsigned char)*s <= 32)
        ++s;
    while (s[size] && size < CAP)
        ++size;
    if (size == CAP) {
        overflow = 1;
        return;
    }
    while (size && (unsigned char)s[size - 1] <= 32)
        --size;
    int n = 0, frag = 0;
    bool query = false, hash = false;
    char fragment[CAP] = {0};
    if (*s != '/' && *s != '\\') n = nav_write(entry->url, n, '/');
    for (int i = 0; i < size; ++i) {
        unsigned char c = s[i];
        if (c == '\t' || c == '\r' || c == '\n') continue;
        if (!hash && c == '#') {
            hash = true;
            continue;
        }
        if (!hash && c == '?') query = true;
        if (!hash && !query && c == '\\') c = '/';
        bool encode = c <= 32 || c >= 127 || c == '"' || c == '<' || c == '>' ||
                      (c == 96 && (!query || hash)) || (c == 39 && query && !hash);
#if defined(__wasm__) && defined(EX_QUERY_ROUTES)
        // web/src/route-codec.js canonicalizes typed query pairs with
        // decodeURIComponent before searchParam reads them as form values.
        if (!hash && query && c=='+') encode=true;
#endif
        if (hash)
            frag = encode ? nav_encode(fragment, frag, c) : nav_write(fragment, frag, c);
        else
            n = encode ? nav_encode(entry->url, n, c) : nav_write(entry->url, n, c);
    }
    nav_arrive(entry, fragment);
}

static int nav_segment(const char *p) {
    int n = 0;
    while (p[n] && p[n] != '/' && p[n] != '?')
        ++n;
    return n;
}
static bool nav_equals(const char *a, int n, const char *b, int m) {
    if (n != m) return false;
    for (int i = 0; i < n; ++i)
        if (a[i] != b[i]) return false;
    return true;
}
static int nav_hex(unsigned char c);
// A uint capture is canonical decimal after URL decoding and must survive
// the web host's binary64 numeric representation without rounding.
static double nav_uint(const char *s,int n) {
    if (!n) return -1;
    double value=0;
    for (int i=0;i<n;++i) {
        int c=s[i];
        if (c=='%' && i+2<n) {
            int a=nav_hex(s[i+1]),b=nav_hex(s[i+2]);
            if (a<0 || b<0) return -1;
            c=16*a+b;
            i+=2;
        }
        if (c<'0' || c>'9' || (i+1<n && !value && c=='0')) return -1;
        value=value*10+(c-'0');
        if (value>9007199254740991.) return -1;
    }
    return value;
}
#ifdef EX_TYPED_ROUTES
static bool nav_accepts(const Route *route, const char *url);
#endif
static int nav_match(RouteTable table, const char *url) {
    int fallback = -1;
    for (int i = 0; i < table.count; ++i) {
        const char *p = table.routes[i].pattern, *s = url;
        if (!*p) {
            fallback = i;
            continue;
        }
        while (*p == '/' && *s == '/') {
            ++p;
            ++s;
            int a = nav_segment(p), b = nav_segment(s);
            if (*p == ':' ? !b : !nav_equals(p, a, s, b)) break;
            p += a;
            s += b;
            if (!*p && (!*s || *s == '?')) {
#ifdef EX_TYPED_ROUTES
                if (!nav_accepts(&table.routes[i],url)) break;
#endif
                return i;
            }
        }
    }
    return fallback;
}

static int nav_hex(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
// Decoded path captures and query values are UTF-8 byte spans. Keep the
// length through direct text projections, including zeroes in either part.
typedef struct { const char *bytes; int size; bool zero; } NavText;
static const char *nav_string(NavText text) {
    if (text.zero) {
        overflow=1;
        return "";
    }
    return text.bytes;
}
static NavText nav_decode(char *dest, const char *s, int n, bool form) {
    int at=0, size=0;
    bool zero=false;
    unsigned char raw[CAP];
    dest[0]=0;
    if (n<0 || n>=CAP) { overflow=1; return (NavText){.bytes=""}; }
    for (int i=0;i<n;++i) {
        unsigned char c=s[i];
        if (form && c=='+') c=' ';
        else if (c=='%' && i+2<n && nav_hex(s[i+1])>=0 && nav_hex(s[i+2])>=0) {
            c=(unsigned char)(nav_hex(s[i+1])*16+nav_hex(s[i+2]));
            i+=2;
        }
        raw[size++]=c;
    }
    // Match UTF-8 lossy decoding. A malformed prefix is replaced once,
    // then its first invalid continuation is decoded as a new character.
    for (int i=0;i<size && !overflow;) {
        int start=i;
        unsigned c=raw[i++];
        if (c<128) {
            if (!c) zero=true;
            at=nav_write(dest,at,c);
            continue;
        }
        int need=c<194 || c>=245 ? -1 : c<224 ? 1 : c<240 ? 2 : 3;
        int lo=c==224 ? 160 : c==240 ? 144 : 128;
        int hi=c==237 ? 159 : c==244 ? 143 : 191;
        while (need>0 && i<size && raw[i]>=lo && raw[i]<=hi) {
            ++i; --need;
            lo=128; hi=191;
        }
        if (!need) while (start<i) at=nav_write(dest,at,raw[start++]);
        else {
            at=nav_write(dest,at,0xef);
            at=nav_write(dest,at,0xbf);
            at=nav_write(dest,at,0xbd);
        }
    }
    return (NavText){dest,at,zero};
}
static NavText nav_parameter(char *dst, const Visit *e, const char *name, bool decode) {
    const char *p = e->pattern, *s = e->url;
    int len = 0;
    while (name[len])
        ++len;
    while (p && *p == '/' && *s == '/') {
        ++p;
        ++s;
        int a = nav_segment(p), b = nav_segment(s);
        int key=1;
        while (key<a && p[key]!=':') ++key;
        if (*p == ':' && nav_equals(p + 1, key - 1, name, len)) {
            if (decode) return nav_decode(dst, s, b, false);
            for (int i = 0; i < b; ++i)
                dst[i] = s[i];
            dst[b] = 0;
            return (NavText){.bytes=dst,.size=b};
        }
        p += a;
        s += b;
    }
    return (NavText){.bytes=""};
}
static const char *nav_param(char *dst, const Visit *e, const char *name, bool decode) {
    return nav_string(nav_parameter(dst,e,name,decode));
}
[[maybe_unused]] static double nav_id_param(const Visit *visit,const char *key) {
    char buf[CAP];
    NavText raw=nav_parameter(buf,visit,key,false);
    return raw.size ? nav_uint(raw.bytes,raw.size) : 0;
}
static void nav_ancestor(Visit *out, const Route *r, const Visit *leaf) {
    int at = 0;
    for (const char *p = r->pattern; *p;) {
        if (*p == ':' && p > r->pattern && p[-1] == '/') {
            char key[CAP], value[CAP];
            int k = 0;
            ++p;
            while (*p && *p != '/')
                k = nav_write(key, k, *p++);
            key[k] = 0;
            for (int i=0;i<k;++i) if (key[i]==':') {key[i]=0;break;}
            const char *s = nav_param(value, leaf, key, false);
            while (*s)
                at = nav_write(out->url, at, *s++);
        } else
            at = nav_write(out->url, at, *p++);
    }
    out->name = r->name;
    out->pattern = r->pattern;
    out->tab = leaf->tab;
    nav_arrive(out, "");
}

static int nav_id(Navigation *nav) {
    if (nav->next == 2147483647) {
        overflow = 1;
        return 0;
    }
    return nav->next++;
}
[[maybe_unused]] static void nav_initial(RouteTable table, Navigation *nav, NavStack *tabs) {
    for (int i = 0; i < table.tabs; ++i) {
        const Route *r = &table.routes[table.roots[i]];
        NavStack *s = &tabs[i];
        s->name = r->name;
        s->count = 1;
        Visit *e = &s->entries[0];
        e->id = nav_id(nav);
        e->name = e->tab = r->name;
        e->pattern = r->pattern;
        nav_url(e, r->pattern);
        if (equal(e->url, "/")) nav->selected = i;
    }
}

static int nav_open(RouteTable table, Navigation *nav, NavStack *tabs, int index, Visit *leaf) {
    int chain[EX_ROWS], count = 0, tab = table.routes[index].tab;
    for (int pos = index; pos >= 0; pos = table.routes[pos].parent) {
        if (count == EX_ROWS) {
            overflow = 1;
            return 0;
        }
        chain[count++] = pos;
    }
    if (table.tabbed && chain[count - 1] != table.roots[tab]) {
        if (count == EX_ROWS) {
            overflow = 1;
            return 0;
        }
        chain[count++] = table.roots[tab];
    }
    nav->selected = tab;
    NavStack *s = &tabs[tab];
    leaf->tab = s->name;
    for (int i = 0; i < count; ++i) {
        Visit page = {0};
        if (i == count - 1)
            page = *leaf;
        else
            nav_ancestor(&page, &table.routes[chain[count - 1 - i]], leaf);
        Visit *old = &s->entries[i];
        if (i < s->count && equal(old->url, page.url)) {
            page.id = old->id;
            if (i < count - 1) nav_arrive(&page, old->fragment);
        } else
            page.id = nav_id(nav);
        *old = page;
    }
    s->count = count;
    return 1;
}

[[maybe_unused]] static NavText nav_query(char *out, const Visit *entry, const char *key) {
    int length=0;
    while (key[length]) ++length;
    const char *s=entry->url;
    while (*s && *s!='?') ++s;
    while (*s) {
        const char *start=++s;
        while (*s && *s!='&' && *s!='=') ++s;
        char name[CAP]={0};
        if (s==start && *s!='=') continue;
        NavText decoded=nav_decode(name,start,(int)(s-start),true);
        if (*s=='=') ++s;
        start=s;
        while (*s && *s!='&') ++s;
        if (nav_equals(decoded.bytes,decoded.size,key,length))
            return nav_decode(out,start,(int)(s-start),true);
    }
    return (NavText){.bytes=""};
}
// The URL has already been decoded once. Never treat a decoded percent
// sign as a second escape when validating an integer or reading a prop.
static double nav_magnitude(NavText value, bool negative) {
    int sign=negative && value.size && value.bytes[0]=='-';
    for (int i=sign;i<value.size;++i) if (value.bytes[i]=='%') return -1;
    double n=nav_uint(value.bytes+sign,value.size-sign);
    return sign && n==0 ? -1 : n;
}
[[maybe_unused]] static double nav_integer(NavText value) {
    double n=nav_magnitude(value,true);
    return n<0 ? 0 : value.bytes[0]=='-' ? -n : n;
}
#ifdef EX_TYPED_ROUTES
static bool nav_accepts(const Route *route,const char *url) {
    if (!route->rules) return true;
    Visit entry={.pattern=route->pattern};
    copy_text(entry.url,url);
    for (const RouteRule *r=route->rules; r->key; ++r) {
        char buf[CAP];
        NavText value=r->query ? nav_query(buf,&entry,r->key) : nav_parameter(buf,&entry,r->key,true);
        if (r->query && value.bytes!=buf) continue;
        if (value.zero) return false;
        if (r->integer) {
            if (nav_magnitude(value,r->negative)<0) return false;
        } else if (r->choices) {
            const char *const *choice=r->choices;
            while (*choice && !equal(value.bytes,*choice)) ++choice;
            if (!*choice) return false;
        } else if (!equal(value.bytes,"true") && !equal(value.bytes,"false")) return false;
    }
    return true;
}
#endif
[[maybe_unused]] static NavText nav_default(NavText value, const char *fallback) {
    if (value.size) return value;
    int size=0;
    while (fallback[size]) ++size;
    return (NavText){.bytes=fallback,.size=size};
}
[[maybe_unused]] static const char *nav_search(char *out, const Visit *entry, const char *key) {
    return nav_string(nav_query(out,entry,key));
}

// In the Web shell a missing identity query compares as its default.
// Native routing compares raw search_param_url values (route/src/router.rs).
static bool nav_same_entity(const Route *route, const Visit *a,const Visit *b) {
    if (!equal(a->name,b->name)) return false;
    for (const char *const *key=route->identity;key && *key;key+=2) {
        char l[CAP],r[CAP];
        NavText x=nav_query(l,a,*key),y=nav_query(r,b,*key);
#ifdef __wasm__
        // A present but empty value is distinct from a missing key.
        if (x.bytes!=l) x=nav_default(x,key[1]);
        if (y.bytes!=r) y=nav_default(y,key[1]);
#endif
        if (!nav_equals(x.bytes,x.size,y.bytes,y.size)) return false;
    }
    const char *p=a->pattern,*left=a->url,*right=b->url;
    while (*p=='/') {
        int n=nav_segment(++p),x=nav_segment(++left),y=nav_segment(++right);
        if (*p==':') {
            char l[CAP],r[CAP];
            NavText a=nav_decode(l,left,x,false), b=nav_decode(r,right,y,false);
            if (!nav_equals(a.bytes,a.size,b.bytes,b.size)) return false;
        }
        p+=n;
        left+=x;
        right+=y;
    }
    return true;
}

// Restored URLs must already be canonical (LLP 1212.000 D4). A round
// trip through nav_url also checks escaping, but leaves dot segments and
// an empty query unchanged.
static bool nav_history_path(const char *path) {
    while (*path == '/') {
        int n = nav_segment(++path);
        int dots = 0;
        bool only_dots = true;
        for (int i = 0; i < n; ++i) {
            char c = path[i];
            if (c == '^' || c == '{' || c == '}' || c == '|') return false;
            if (c == '.') ++dots;
            else if (c == '%' && i + 2 < n && path[i + 1] == '2' && nav_hex(path[i + 2]) == 14) {
                ++dots;
                i += 2;
            } else only_dots = false;
        }
        if (only_dots && (dots == 1 || dots == 2)) return false;
        path += n;
    }
    return *path != '?' || path[1];
}

// The host checked the prefix. A live visit may regain a different
// fragment or ordinary query, but its identity still belongs to that entity.
[[maybe_unused]] static bool nav_restore_visit(RouteTable table, Navigation *nav, NavStack *tabs,
                                               const char *path, int tab, int depth, int id) {
    if (tab < 0 || tab >= table.tabs || depth < 1 || depth > EX_ROWS || id < 0 || id >= nav->next)
        return false;
    NavStack *stack = &tabs[tab];
    if (depth > stack->count + 1) return false;
    if (depth < stack->count && stack->entries[depth - 1].id != id) return false;
    Visit page = {.id=id, .tab=stack->name};
    nav_url(&page, path);
    if (overflow || !equal(page.location, path) || !nav_history_path(page.url)) return false;
    int index = nav_match(table, page.url);
    if (index < 0 || (table.tabbed && depth == 1 && index != table.roots[tab])) return false;
    const Route *route = &table.routes[index];
    page.name = route->name;
    page.pattern = route->pattern;
    for (int i = 0; i < table.tabs; ++i) {
        for (int j = 0; j < tabs[i].count; ++j) {
            const Visit *live = &tabs[i].entries[j];
            if (live->id != id) continue;
            if (i != tab || j != depth - 1 || !nav_same_entity(route, live, &page)) return false;
        }
    }
    if (overflow) return false;
    nav->selected = tab;
    stack->entries[depth - 1] = page;
    stack->count = depth;
    return true;
}

#ifdef EX_ROUTE_REDIRECTS
#include "route-path.h"
static void nav_redirect(RouteTable table,Visit *page) {
    char key[CAP];
    if (!route_path_key(key,page->url,false)) return;
    for (int i=0;i<EX_ROUTE_REDIRECTS;++i) {
        const RouteRedirect *rule=&route_redirects[i];
        RouteTable source={.routes=&rule->source,.count=1};
        if (nav_match(source,key)<0) continue;
        copy_text(page->url,key);
        page->pattern=rule->source.pattern;
        Visit dest={0};
        nav_ancestor(&dest,&table.routes[rule->target],page);
        const char *query=page->url;
        while (*query && *query!='?') ++query;
        join(dest.url,dest.url,query);
        nav_arrive(&dest,page->fragment);
        *page=dest;
        return;
    }
}
#endif

[[maybe_unused]] static int nav_apply(RouteTable table, Navigation *nav, NavStack *tabs, int op,
                                      const char *arg) {
    NavStack *s = &tabs[nav->selected];
    if (op == NAV_SELECT) {
        for (int i = 0; i < table.tabs; ++i)
            if (equal(tabs[i].name, arg)) {
                if (nav->selected == i) s->count = 1;
                nav->selected = i;
                return 1;
            }
        return 0;
    }
    if (op == NAV_BACK) {
        if (s->count == 1) return 0;
        --s->count;
        return 1;
    }
    Visit page = {0};
    nav_url(&page, arg);
#ifdef EX_ROUTE_REDIRECTS
    if (!overflow) nav_redirect(table,&page);
#endif
    int index = nav_match(table, page.url);
    if (index < 0 || overflow) return 0;
    page.name = table.routes[index].name;
    page.pattern = table.routes[index].pattern;
    page.tab = s->name;
#if defined(EX_ROUTE_GUARD) || defined(EX_ROUTE_RESET)
    if (op == NAV_RESET) {
        // The previous session owns even the inactive visits. Rebuild
        // each tab without rewinding the id counter after a reset.
        if (table.tabbed) nav_initial(table,nav,tabs);
        else s->count=0;
        return nav_open(table,nav,tabs,index,&page);
    }
#endif
    if (op == NAV_OPEN) return nav_open(table, nav, tabs, index, &page);
    Visit *top = nav_last(s);
    if (op == NAV_REPLACE || equal(top->url, page.url)) {
        if (s->count==1 && !equal(page.name,top->name)) return 0;
        page.id = nav_same_entity(&table.routes[index],top,&page) ? top->id : nav_id(nav);
        *top = page;
        return 1;
    }
    if (op == NAV_GO) {
        for (int i = s->count - 2; i >= 0; --i) {
            Visit *e = &s->entries[i];
            if (!equal(e->url, page.url)) continue;
            s->count = i + 1;
            if (*page.fragment) nav_arrive(e, page.fragment);
            return 1;
        }
        for (int i = 0; i < table.tabs; ++i) {
            Visit *e = nav_last(&tabs[i]);
            if (!equal(e->url, page.url)) continue;
            nav->selected = i;
            if (*page.fragment) nav_arrive(e, page.fragment);
            return 1;
        }
    }
    if (s->count == EX_ROWS) {
        overflow = 1;
        return 0;
    }
    page.id = nav_id(nav);
    s->entries[s->count++] = page;
    return 1;
}

[[maybe_unused]] static const Visit *nav_previous(const NavStack *stack,int id){
    for(int j=1;j<stack->count;++j)
        if(stack->entries[j].id==id)return &stack->entries[j-1];
    return NULL;
}
[[maybe_unused]] static const List *nav_params(List *out,const NavStack *s,const char *key) {
    out->count=0;
    for (int i=0;i<s->count;++i) {
        char value[CAP];
        const char *text=nav_param(value,&s->entries[i],key,true);
        if (!*text) continue;
        list_push(out,text);
    }
    return out;
}

[[maybe_unused]] static const char *nav_path(char *out,RouteTable table,const char *name,
                                              const char *const *params, const char *const *query) {
    for (int i=0;i<table.count;++i) if (equal(table.routes[i].name,name)) {
        int n=0;
        const char *p=table.routes[i].pattern;
        if (!*p) break;
        while (*p) {
            if (*p!=':') { n=nav_write(out,n,*p++);continue; }
            if (!*params) { overflow=1;return ""; }
            while (*p && *p!='/') ++p;
            char encoded[CAP];
            const char *s=nav_encode_segment(encoded,*params++);
            while (*s && !overflow) n=nav_write(out,n,*s++);
        }
        if (*params) break;
        // Named arguments retain source order. Unlike path segments,
        // an empty string or dot is a valid query value.
        for (int j=0;query && query[j] && !overflow;j+=2) {
            n=nav_write(out,n,j ? '&' : '?');
            for (const char *k=query[j];*k;++k) n=nav_write(out,n,*k);
            n=nav_write(out,n,'=');
            char encoded[CAP];
            const char *s=encode_uri_component(encoded,query[j+1]);
            while (*s && !overflow) n=nav_write(out,n,*s++);
        }
        out[n]=0;
        return out;
    }
    overflow=1;
    return "";
}

// An outlet can project links even when its visit has not been mounted.
// Leave them empty until the owner supplies the inherited path parameters.
[[maybe_unused]] static const char *nav_relative(const Visit *visit,const char *owner,
        char *out,RouteTable table,const char *name,const char *const *params,const char *const *query) {
    return equal(visit->name,owner) ? nav_path(out,table,name,params,query) : "";
}

[[maybe_unused]] static bool nav_has_id(const NavStack *stack, double id) {
    for (int i=0; i<stack->count; ++i)
        if (stack->entries[i].id==id) return true;
    return false;
}
