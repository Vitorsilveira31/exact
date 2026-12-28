// Test-only, synchronous data source. Keep the wire spelling and draw order
// in sync with semantics/difftest/src/{lib,observe,oracle,rng}.rs.
typedef struct OracleType OracleType;
struct OracleType {
    int kind, count;
    const char *key;
    const OracleType *fields;
    const char *const *members;
};
enum { O_OPTION = J_ARRAY + 1, O_INPUT, O_OPEN };
// The Json array also carries compound inputs. Keep their declared
// field order and optional types alongside each value until it is read.
typedef struct {
    Json value;
    const OracleType *type;
} OracleInput;
[[maybe_unused]] static Json oracle_input(const Json *v, const OracleType *type, OracleInput *out) {
    *out = (OracleInput){v ? *v : (Json){0}, type};
    return (Json){.kind=O_INPUT, .first=&out->value};
}
typedef struct {
    uint64_t key;
    bool current, dirty;
    int used;
    Json values[JSON_VALUES];
} Oracle;
static Oracle oracle[EX_ORACLE_SOURCES];
static uint64_t oracle_seed;
#define ORACLE_OFFSET UINT64_C(0xcbf29ce484222325)
#define ORACLE_STEP UINT64_C(0x9e3779b97f4a7c15)

static uint64_t oracle_byte(uint64_t h, unsigned char b) {
    return (h ^ b) * UINT64_C(0x100000001b3);
}
static uint64_t oracle_bytes(uint64_t h, const char *s) {
    while (*s) h=oracle_byte(h,*s++);
    return h;
}
[[maybe_unused]] static void oracle_begin(const char *name) {
    oracle_seed=oracle_bytes(ORACLE_OFFSET,name);
    for (int i=0;i<EX_ORACLE_SOURCES;++i) oracle[i].current=false;
}
static uint64_t oracle_hex(uint64_t h, uint64_t bits, int digits) {
    while (digits) h=oracle_byte(h,"0123456789abcdef"[(bits >> (4 * --digits)) & 15]);
    return h;
}
static uint64_t oracle_arg(uint64_t, const Json *);
static uint64_t oracle_typed_arg(uint64_t h, const Json *v, const OracleType *type) {
    if (type->kind == O_OPTION) {
        if (!v || v->kind == J_NULL) return oracle_bytes(h, "none");
        h = oracle_typed_arg(oracle_bytes(h, "some("), v, type->fields);
        return oracle_byte(h, ')');
    }
    if (!v || (v->kind != type->kind && type->kind != O_OPEN)) {
        overflow = 1;
        return h;
    }
    if (type->kind == J_OBJECT) {
        h = oracle_byte(h, '{');
        for (int i = 0; i < type->count; ++i) {
            if (i) h = oracle_byte(h, ',');
            const OracleType *field = &type->fields[i];
            h = oracle_typed_arg(h, json_member(v, field->key), field);
        }
        return oracle_byte(h, '}');
    }
    if (type->kind == J_ARRAY) {
        h = oracle_byte(h, '[');
        for (const Json *c = v->first; c; c = c->next) {
            if (c != v->first) h = oracle_byte(h, ',');
            h = oracle_typed_arg(h, c, type->fields);
        }
        return oracle_byte(h, ']');
    }
    if (v->kind == J_NUMBER) slot_number(v->number);
    return oracle_arg(h, v);
}
static uint64_t oracle_arg(uint64_t h, const Json *arg) {
    if (arg->kind == O_INPUT) {
        const OracleInput *input = (const OracleInput *)arg->first;
        return oracle_typed_arg(h, &input->value, input->type);
    }
    if (arg->kind == J_BOOL) return oracle_bytes(h,arg->number ? "true" : "false");
    if (arg->kind == J_NUMBER) {
        double n=arg->number;
        uint64_t bits=n!=n ? UINT64_C(0x7ff8000000000000) : (Binary64){.value=n}.bits;
        return oracle_hex(oracle_byte(h,'n'),bits,16);
    }
    if (arg->kind != J_STRING) { overflow=1; return h; }
    h=oracle_byte(h,'"');
    for (const unsigned char *s=(const unsigned char *)arg->text; *s; ++s) {
        if (*s=='"' || *s=='\\') h=oracle_byte(oracle_byte(h,'\\'),*s);
        else if (*s=='\n') h=oracle_bytes(h,"\\n");
        else if (*s=='\r') h=oracle_bytes(h,"\\r");
        else if (*s=='\t') h=oracle_bytes(h,"\\t");
        else if (*s<32) h=oracle_hex(oracle_bytes(h,"\\u00"),*s,2);
        else h=oracle_byte(h,*s);
    }
    return oracle_byte(h,'"');
}
static uint64_t oracle_key(const char *name, const Json *args) {
    uint64_t h=oracle_bytes(ORACLE_OFFSET ^ oracle_seed * ORACLE_STEP,name);
    h=oracle_byte(h,'(');
    for (const Json *a=args;a->kind;++a) {
        if (a!=args) h=oracle_byte(h,',');
        h=oracle_arg(h,a);
    }
    return oracle_byte(h,')');
}
// SplitMix64 and the high half of the product by a 32-bit bound.
static unsigned oracle_below(uint64_t *state, unsigned n) {
    if (!n) return 0;
    uint64_t x=(*state+=ORACLE_STEP);
    x=(x^(x>>30))*UINT64_C(0xbf58476d1ce4e5b9);
    x=(x^(x>>27))*UINT64_C(0x94d049bb133111eb);
    x^=x>>31;
    return ((x>>32)*n + (((uint32_t)x*(uint64_t)n)>>32))>>32;
}
// A closed gate requests the type's zero without consulting a source.
static Json *oracle_generate(Oracle *o, const OracleType *t, uint64_t *rng, int depth) {
    static const double nums[]={0.,-0.,1.,-1.,2.,3.,7.,10.,42.,100.,.1,.5,1.5,-2.5,
                                1e21,1e-7,123.456,9007199254740992.,1e300,0x1p-1074};
    static const char *const strings[]={"","a","b","ab","Hello"," padded ","x y","ü",
                                        "日本","😀","a,b","\"q\"","0","-"};
    if (o->used==JSON_VALUES || depth>=JSON_DEPTH) {overflow=1;return NULL;}
    if (t->kind==O_OPTION && rng && depth<4 && oracle_below(rng,3)<2)
        return oracle_generate(o,t->fields,rng,depth+1);
    Json *v=&o->values[o->used++];
    *v=(Json){.kind=t->kind};
    if (t->kind==O_OPTION) v->kind=J_NULL;
    else if (t->kind==J_NUMBER && rng)
        v->number=oracle_below(rng,2) ? nums[oracle_below(rng,sizeof nums/sizeof *nums)] : oracle_below(rng,20);
    else if (t->kind==J_BOOL) v->number=rng && !oracle_below(rng,2);
    else if (t->kind==J_STRING)
        v->text=!rng ? "" : t->count ? t->members[oracle_below(rng,t->count)] :
                             strings[oracle_below(rng,sizeof strings/sizeof *strings)];
    else if (t->kind==J_ARRAY || t->kind==J_OBJECT) {
        bool list=t->kind==J_ARRAY;
        v->count=list ? (rng && depth<4 ? (int)oracle_below(rng,5) : 0) : t->count;
        Json **next=&v->first;
        for (int i=0;i<v->count;++i) {
            const OracleType *field=t->fields+(list ? 0 : i);
            Json *child=oracle_generate(o,field,rng,depth+1);
            if (!child) return NULL;
            child->key=field->key;
            *next=child;
            next=&child->next;
        }
    }
    return v;
}
#ifdef EX_TEST_REPLY
// Native runner tests may provide a fixed, nullary source before boot.
// It uses the normal key and must still match the declared result shape.
static uint64_t reply_key;
static const Json *test_reply;
int ex_test_reply(const char *source, const char *body) {
    static Document doc;
    int length=0;
    while (length<JSON_BYTES && body[length]) ++length;
    test_reply=json_read(&doc,body,length);
    reply_key=oracle_key(source,(const Json[]){{0}});
    return test_reply!=NULL;
}
#endif
static const Json *oracle_answer(int slot, uint64_t key, const OracleType *type) {
#ifdef EX_TEST_REPLY
    if (test_reply && key==reply_key) {
        oracle_typed_arg(ORACLE_OFFSET,test_reply,type);
        return overflow ? NULL : test_reply;
    }
#endif
    Oracle *o=&oracle[slot];
    if (o->dirty || !o->current || o->key!=key) {
        o->key=key;
        o->used=0;
        o->current=oracle_generate(o,type,&key,0)!=NULL;
        o->dirty=false;
    }
    return o->current && o->values->kind!=J_NULL ? o->values : NULL;
}
[[maybe_unused]] static const Json *oracle_read(int slot, const char *name, const OracleType *type, const Json *args) {
    if (args) return oracle_answer(slot,oracle_key(name,args),type);
    Oracle *o=&oracle[slot];
    o->current=false;
    o->used=0;
    Json *v=oracle_generate(o,type,NULL,0);
    return v && v->kind!=J_NULL ? v : NULL;
}

// Retain each distinct key in its own source slot. Match survivors before
// assigning new slots so prepending or reordering cannot evict a live answer.
typedef struct {char keys[EX_ROWS][CAP];} OracleFamily;
[[maybe_unused]] static void oracle_family(int base,OracleFamily *held,int n,char keys[][CAP],
                                           const uint64_t *hashes,const OracleType *type) {
    if (n<0 || n>EX_ROWS) {overflow=1;return;}
    Oracle *family=&oracle[base], *slots=family+1;
    if (family->dirty) for (int j=0;j<EX_ROWS;++j) slots[j].dirty=true;
    bool used[EX_ROWS]={0};
    int order[EX_ROWS];
    for (int i=0;i<n;++i) {
        order[i]=-1;
        for (int j=0;j<EX_ROWS;++j) if (slots[j].current && equal(held->keys[j],keys[i])) {
            order[i]=j;
            used[j]=true;
            break;
        }
    }
    Json *list=family->values;
    *list=(Json){.kind=J_ARRAY,.count=n,.first=n?list+1:NULL};
    family->current=true;
    for (int i=0;i<n;++i) {
        int j=order[i];
        if (j<0) {
            for (int k=0;k<i;++k) if (equal(keys[k],keys[i])) {j=order[k];break;}
            if (j<0) {
                j=0;
                while (j<EX_ROWS && used[j]) ++j;
                if (j==EX_ROWS) {overflow=1;return;}
                used[j]=true;
                slots[j].current=false;
                copy_text(held->keys[j],keys[i]);
            }
            order[i]=j;
        }
        const Json *item=oracle_answer(base+1+j,hashes[i],type);
        if (!item) {family->current=false;overflow=1;return;}
        list[i+1]=*item;
        list[i+1].next=i+1<n ? list+i+2 : NULL;
    }
    family->dirty=false;
    for (int j=0;j<EX_ROWS;++j) if (!used[j]) slots[j].current=false;
}

// A typed source may produce a record outside the domain of route readers.
// Validate at the call (engine/core-route/src/lib.rs::entry), not at receipt.
static bool oracle_visit_id(const Json *id) {
    double n=json_num(id);
    return id && id->kind==J_NUMBER && n>=0 && n<=9007199254740991. && (double)(uint64_t)n==n;
}
static void oracle_refuse_route(void) {
    if (booting) boot_refused=true;
    overflow=1;
}
[[maybe_unused]] static const char *oracle_entry_text(const Json *entry,const char *key) {
    if (!oracle_visit_id(json_member(entry,"id"))) oracle_refuse_route();
    return json_text(json_member(entry,key));
}
[[maybe_unused]] static const char *oracle_search(char *out,const Json *entry,const char *key) {
    Visit visit={0};
    copy_text(visit.url,oracle_entry_text(entry,"url"));
    return nav_search(out,&visit,key);
}
[[maybe_unused]] static const Json *oracle_shared(const Json *entry,const char *key) {
    // The headless source runner receives no file shares on launch.
    (void)key;
    if (!oracle_visit_id(json_member(entry,"id"))) oracle_refuse_route();
    static Json record, fields[]={{.key="files",.kind=J_ARRAY},
                                 {.key="dropped",.kind=J_NUMBER},{.key="pending",.kind=J_NUMBER}};
    record=provider_object(fields,3);
    return &record;
}

// Check an untrusted Router before exposing a stack or installing a value.
// This runtime stores the declared tabs in fixed order and uses signed int
// visit counters. Reject values outside that capacity before converting them.
static bool oracle_route_decode(RouteTable table,const Json *router,Navigation *dest,NavStack *tabs) {
    const Json *next=json_member(router,"next"), *raw=json_member(router,"tabs");
    const char *selected=json_text(json_member(router,"tab"));
    if (!raw || raw->kind!=J_ARRAY || !oracle_visit_id(next) || next->number>2147483647. || json_count(raw)!=table.tabs)
        return false;
    int ids[EX_ROWS*EX_ROWS],count=0;
    bool seen[EX_ROWS]={0};
    dest->next=(int)next->number;
    dest->selected=-1;
    for (const Json *t=raw->first;t;t=t->next) {
        const char *name=json_text(json_member(t,"name"));
        int pos=0;
        while (pos<table.tabs && !equal(table.routes[table.roots[pos]].name,name)) ++pos;
        if (pos==table.tabs || seen[pos]) return false;
        seen[pos]=true;
        if (equal(name,selected)) dest->selected=pos;
        NavStack *out=tabs+pos;
        out->name=table.routes[table.roots[pos]].name;
        const Json *entries=json_member(t,"stack");
        out->count=json_count(entries);
        if (out->count<=0 || out->count>EX_ROWS) return false;
        for (int j=0;j<out->count;++j) {
            const Json *e=json_item(entries,j), *id=json_member(e,"id"), *params=json_member(e,"params");
            if (!oracle_visit_id(id) || id->number>=next->number ||
                !equal(json_text(json_member(e,"tab")),name) || !params) return false;
            for (int k=0;k<count;++k) if (ids[k]==id->number) return false;
            ids[count++]=(int)id->number;
            const char *url=json_text(json_member(e,"url"));
            int route=nav_match(table,url);
            if (route<0 || table.routes[route].tab!=pos || (!j && !equal(table.routes[route].name,name)) ||
                !equal(table.routes[route].name,json_text(json_member(e,"name")))) return false;
            Visit *visit=out->entries+j;
            *visit=(Visit){.id=(int)id->number,.name=table.routes[route].name,
                           .tab=out->name,.pattern=table.routes[route].pattern};
            nav_url(visit,url);
            if (!equal(url,visit->url)) return false;
            for (const Json *v=params->first;v;v=v->next) {
                char value[CAP];
                if (!equal(nav_param(value,visit,v->key,true),json_text(v))) return false;
            }
            nav_arrive(visit,json_text(json_member(e,"fragment")));
            if (overflow) return false;
        }
    }
    return dest->selected>=0;
}
[[maybe_unused]] static const NavStack *oracle_route(RouteTable table,const Json *value,
                                                      Navigation *nav,NavStack *tabs) {
    static NavStack checked[EX_ROWS];
    Navigation selection;
    if (!oracle_route_decode(table,value,&selection,checked)) {
        oracle_refuse_route();
        // Keep immediate reads (top, depth) safe until the turn rolls back.
        static const NavStack refused={.name="",.count=1,.entries={{.name="",.tab="",.pattern=""}}};
        return &refused;
    }
    if (nav) {
        *nav=selection;
        for (int j=0;j<table.tabs;++j) tabs[j]=checked[j];
    }
    return checked+selection.selected;
}
