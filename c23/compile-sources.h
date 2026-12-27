// Declarations for projections of JSON sources. Record types are numbered in
// declaration order. Optional and array modifiers retain their element type.
enum { MAX_SHAPES = 128, MAX_FIELDS = 96, MAX_REQUESTS = 32 };
typedef struct {
    const char *owner;
    Type vocabulary;
    char *name, *fields[MAX_FIELDS];
    Type types[MAX_FIELDS];
    int bounds[MAX_FIELDS];
    bool flags[MAX_FIELDS];
    bool numeric_id[MAX_FIELDS], default_false[MAX_FIELDS];
    int count, rows, period;
} Shape;
typedef struct {
    char *name, *url, *pointer, *params[MAX_ARGS];
    const char *url_literal;
    Type types[MAX_ARGS], result;
    bool post, json, patch, compound;
    int count;
} SourceDecl;
typedef struct {
    char *name, *prepare;
    SourceDecl *source;
    int completion, after;
    unsigned refresh;
} ResourceDecl;
static char *remote_name, *remote_section, *remote_active;
static bool fieldbook, files_app;
// Fixed "data" literals can specialize a view that selects one icon by ID.
static struct {char *list,*ids[EX_ROWS];int count;} fixed_ids[64];
static int data_count;
static bool remote_mutations, local_chat, chat_history, player;
static int array_sites, selections;
static Shape shapes[MAX_SHAPES];
static SourceDecl sources[MAX_REQUESTS];
static ResourceDecl resources[MAX_REQUESTS];
static int shape_count, source_count, resource_count;

static Type record_type(void) {
    LocalName ref = resolve_local(name());
    for (int i = 0; i < shape_count; ++i)
        if ((!shapes[i].owner || shapes[i].owner == ref.owner) && eq(shapes[i].name, ref.name))
            return shapes[i].vocabulary ? shapes[i].vocabulary : (Type)(RECORD + i);
    fail("unknown shape '%s'", ref.name);
}
static void shape_decl(bool object) {
    if (shape_count == MAX_SHAPES) fail("too many shapes");
    Shape *s = &shapes[shape_count];
    s->owner = path;
    s->name = name();
    check_local(s->name);
    if (eq(s->name,"Entry")) entry_shape=true;
    for (int i = 0; i < shape_count; ++i)
        if ((!shapes[i].owner || shapes[i].owner == path) && eq(s->name, shapes[i].name)) fail("duplicate shape");
    if (object) {need("=");need("{");}
    bool inline_type = object && !end();
    if (object && !inline_type) {
        next();
        if(!indent && take("}")) {next();++shape_count;return;}
        if(indent<=0)fail("expected a member");
    }
    int level = object ? indent : block(0);
    while (indent == level && !(object && *p=='}')) {
        if (s->count == MAX_FIELDS) fail("too many shape members");
        char *key = name();
        for (int i = 0; i < s->count; ++i)
            if (eq(key, s->fields[i])) fail("duplicate member '%s'", key);
        s->fields[s->count] = key;
        need(":");
        space();
        if (!strncmp(p,"Id<",3)) {
            char *number=strstr(p,", number>");
            s->numeric_id[s->count]=number && !memchr(p,'>',(size_t)(number-p));
        }
        s->types[s->count] = type();
        s->bounds[s->count] = declared_limit;
        s->flags[s->count++] = declared_flags;
        if (object) {
            if (s->types[s->count-1]==BOOL && take("=")) {
                need("false");
                s->default_false[s->count-1]=true;
            }
            if(take("?")) s->types[s->count-1]|=OPTIONAL;
            if(!take(",") && inline_type)break;
        }
        if (!inline_type)next();
        else space();
    }
    if (object) {need("}");next();}
    ++shape_count;
}
static char *list_buffer(void);
static Expr project(Type t, char *code) {
    if (t == NUMBERS) code=format("number_array(%s)",code);
    if (t == LIST) code = format("json_list(%s,%s)", list_buffer(), code);
    if (string_type(t)) code = format("json_text(%s)", code);
    if (t == NUMBER) code = format("json_num(%s)", code);
    if (t == BOOL) code = format("(json_num(%s)!=0)", code);
    return (Expr){t, code};
}
static Expr record_member(Expr obj) {
    if (obj.type < RECORD || obj.type >= ARRAY) fail("expected a known record type");
    char *key = name();
    if(duo && eq(key,"arrangementAvailable"))return (Expr){BOOL,"0"};
    Shape *s = &shapes[obj.type - RECORD];
    if (eq(key,"id") && !strncmp(obj.code,"json_item(d",11)) {
        int slot,row,n=0;
        if (sscanf(obj.code,"json_item(d%d,%d)%n",&slot,&row,&n)==2 && n && !obj.code[n]) {
            for(int j=0;j<data_count;++j) {
                if (slot!=atoi(fixed_ids[j].list+1) || row<0 || row>=fixed_ids[j].count) continue;
                if(fixed_ids[j].ids[row]) return (Expr){STRING,fixed_ids[j].ids[row]};
            }
        }
    }
    for (int i=0;i<s->count;++i)
        if (s->numeric_id[i] && eq(key,s->fields[i]))
            return (Expr){STRING,format("decimal(%s,json_num(json_member(%s,\"%s\")))",buffer(),obj.code,key)};
    for (int i = 0; i < s->count; ++i)
        if (duo && eq(key,s->fields[i]) && eq(obj.code,"NULL") && (s->types[i]&OPTIONAL))
            return (Expr){s->types[i],"NULL"};
        else if (eq(key, s->fields[i]))
            return project(s->types[i], format("json_member(%s,\"%s\")", obj.code, key));
    fail("unknown member %s.%s", s->name, key);
}
#include "compile-variant.h"
static void source_decl(void) {
    if (source_count == MAX_REQUESTS) fail("too many sources");
    SourceDecl *s = &sources[source_count++];
    s->name = name();
    need("(");
    if (!take(")")) {
        do {
            if (s->count == MAX_ARGS) fail("too many source arguments");
            int i = s->count++;
            s->params[i] = name();
            need(":");
            s->types[i] = type();
            if (s->types[i] != STRING && s->types[i] != NUMBER) {
                if (s->types[i]!=BOOL && !(s->types[i]&ARRAY)) fail("expected a URL or JSON value");
                s->compound=true;
            }
        } while (take(","));
        need(")");
    }
    if (!take("->")) {
        need("as");
        if (take("remote")) {
            need("X3RS");
            if (s->count!=1 || s->types[0]!=STRING || remote_name)
                fail("expected one X3RS showcase source");
            remote_name=s->name;
            block(0); need("url");
            need("\"https://sdui-demo.example/api/screen?section={section}\"");
            next(); --source_count;
            return;
        }
        need("shape");
    }
    s->result = type();
    if (take("?")) s->result |= OPTIONAL;
    if ((s->result & ~(ARRAY | OPTIONAL))<RECORD) fail("expected a record result");
    int level = block(0);
    need("url");
    space();
    bool loopback=!strncmp(p,"\"http://127.0.0.1:",sizeof "\"http://127.0.0.1:"-1);
    if (loopback) {
        const char *port=p+sizeof "\"http://127.0.0.1:"-1;
        if (!digit(*port) || port[strspn(port,"0123456789")]!='/')
            fail("expected a numeric loopback port and local path");
    } else if (strncmp(p, "\"https://", 9)) fail("only HTTPS or loopback sources supported");
    const char *authority = p + (loopback?8:9);
    int len = strcspn(authority, "/?\"");
    if (!len || strcspn(authority, "{}@\\ \t") < (size_t)len) fail("expected a literal HTTPS host");
    if (eq(p,"\"http://127.0.0.1:11434/api/chat\"")) local_chat=true;
    s->url_literal = p;
    s->url = string();
    s->pointer = "\"\"";
    next();
    if (indent == level && take("pointer")) {
        s->pointer = string();
        next();
    }
    if (indent == level && take("method")) {
        if (take("\"PATCH\"")) s->patch = true;
        else need("\"POST\"");
        s->post=true;
        next();
    }
    if (indent == level && take("body")) {
        if (!s->post) fail("expected POST before body");
        need("json");
        s->json=true;
        next();
    }
    if (s->compound && !s->json) fail("structured parameters require JSON");
    if (indent > 0) fail("unsupported source directive");
}
static int resource_index(char *id) {
    for (int i = 0; i < resource_count; ++i)
        if (eq(id, resources[i].name)) return i;
    fail("unknown resource '%s'", id);
}
static Expr resource_status(char *key) {
    int i = resource_index(name());
    need(")");
    if(eq(key,"pending"))return (Expr){BOOL,format("(resources[%d].changed || resources[%d].token)",i,i)};
    return (Expr){BOOL, eq(key, "current") ? format("(source_value(&resources[%d])!=NULL)", i)
                                             : format("source_failed(&resources[%d])", i)};
}
#include "compile-providers.h"
static void resource_decl(void) {
    if (resource_count == MAX_REQUESTS) fail("too many resources");
    int i = resource_count++;
    ResourceDecl *r = &resources[i];
    r->name = name();
    need("=");
    char *id = name();
    for (int j = 0; j < source_count; ++j)
        if (eq(sources[j].name, id)) r->source = &sources[j];
    SourceDecl *s = r->source;
    if (!s && eq(id,"readHost")) {
        static SourceDecl identity={.name="readHost",.result=STRING,.pointer="\"\"",
                                    .url="\"local:processIdentity\""};
        s=r->source=&identity;
    }
    if (!s && remote_name && eq(remote_name,id)) {
        need("(");remote_section=as(expression(0),STRING);need(")");
        need("when");remote_active=as(expression(0),BOOL);
        need("as");need("remote");need("X3RS");
        need("else");need("empty");need("(");need(")");need("keep");
        next();--resource_count;
        return;
    }
    if (!s) {
        --resource_count;
        provider_decl(r->name, id);
        return;
    }
    if (s->post) fail("POST requires send");
    need("(");
    char *args = "";
    for (int k = 0; k < s->count; ++k) {
        if (k) need(",");
        char *value = as(expression(0), s->types[k]);
        if (s->types[k] == NUMBER) value = format("decimal(%s,%s)", buffer(), value);
        args = format("%s{\"%s\",%s},", args, s->params[k], value);
    }
    need(")");
    char *active = take("when") ? as(expression(0), BOOL) : "1";
    need("as");
    need("shape");
    Type result = type();
    if (take("?")) result |= OPTIONAL;
    if (result != s->result) fail("incorrect response type for '%s'", id);
    if (take("else")) { need("empty"); need("("); need(")"); }
    take("keep");
    r->prepare = format("source_prepare(&resources[%d],(%s)?%s:\"\",(const SourceArg[]){%s{0}},model.refresh[%d]);",
                        i, active, s->url, args, i);
    bind(r->name,project(s->result,format("source_value(&resources[%d])",i)),false);
    next();
}

// Only opt in for these exact examples and their original declarations.
// Changing an endpoint or compiling another app retains the normal transport.
static bool sample_app(const char *name) {
    const char *file = format("%s/app.contract",name);
    size_t n = strlen(path), tail = strlen(file);
    return n >= tail && (n == tail || path[n-tail-1] == '/') && eq(path+n-tail,file);
}

static bool sample_source(int index, const char *name, const char *url, bool patch) {
    SourceDecl *s = &sources[index];
    return eq(s->name,name) && s->post == patch && s->patch == patch &&
           s->url_literal && eq(s->url_literal,format("\"%s\"",url));
}

static int read_bundle_file(char *, int, const char *);
static void sample_json(const char *symbol, const char *name) {
    static char bytes[65536];
    int n = read_bundle_file(bytes,sizeof bytes,format("data/%s.json",name));
    printf("static const char %s[] = \"",symbol);
    for (int i=0; i<n; ++i) {
        if (i && i%32 == 0) puts("\""), putchar('"');
        printf("\\%03o",(unsigned char)bytes[i]);
    }
    puts("\";");
}

static bool emit_samples(void) {
    const char *flag = getenv("SAMPLE_DATA");
    if (!flag || !eq(flag,"1")) return false;
    if (sample_app("notes") && source_count == 3 && resource_count == 3 &&
        sample_source(0,"allNotes","https://notes.example/notes",false) &&
        sample_source(1,"oneNote","https://notes.example/notes/{id}",false) &&
        sample_source(2,"rename","https://notes.example/notes/{id}",true)) {
        puts("#define EX_SAMPLE_NOTES 1");
        sample_json("sample_notes","notes");
        sample_json("sample_first","note-1");
        sample_json("sample_second","note-2");
    } else if (sample_app("apple-list") && source_count == 2 && resource_count == 3 &&
               sample_source(0,"page","https://list.example/rows/{n}",false) &&
               sample_source(1,"search","https://list.example/search/{text}",false)) {
        puts("#define EX_SAMPLE_LIST 1");
        for (int i=1; i<=4; ++i) sample_json(format("sample_page%d",i),format("page-%d",i));
        sample_json("sample_search","search");
    } else if (sample_app("apple-tabs") && source_count == 1 && resource_count == 1 &&
               sample_source(0,"products","https://products.example/items",false)) {
        // The /items response in host/linux/trials/gtk/desktop_test.py, connected().
        puts("#define EX_SAMPLE_TABS 1");
    } else return false;
    puts("#define EX_SAMPLE_DATA 1");
    return true;
}

static void emit_sources(void) {
    if (!resource_count) return;
    bool remote=false;
    for(int i=0;i<resource_count;++i)
        if(resources[i].source->result!=STRING)remote=true;
    if (remote_mutations) {
        puts("#define EX_REMOTE_MUTATIONS 1");
        printf("static const unsigned char posts[%d]={",resource_count);
        for(int i=0;i<resource_count;++i)printf("%d,",resources[i].source->patch ? 2 : resources[i].source->post);
        puts("};");
        printf("static const unsigned invalidate[%d]={",resource_count);
        for(int i=0;i<resource_count;++i)printf("%uu,",resources[i].refresh);
        puts("};");
        printf("static const int completion[%d]={", resource_count);
        for (int i=0; i<resource_count; ++i) printf("%d,",resources[i].completion);
        puts("};");
        if (http_sends) {
            printf("static const int queue_ids[%d]={", resource_count);
            for (int i = 0; i < resource_count; ++i) {
                int m = resources[i].completion;
                printf("%d,", m ? mutations[m - 1].http_id - 1 : -1);
            }
            puts("};");
        }
    }
    if (source_problems) printf("static Result request_failures[%d];\n", resource_count);
    if (source_problems || http_sends) {
        puts("static const char *const request_names[]={");
        for (int i = 0; i < resource_count; ++i) printf("\"%s\",", resources[i].source->name);
        puts("};");
    }
    if (emit_samples()) remote = false;
    puts(remote?"#define EX_HTTP_SOURCES 1":"#define EX_LOCAL_ONLY 1");
    printf("#define EX_SOURCES %d\nstatic Resource resources[EX_SOURCES];\nstatic int sequence;\n", resource_count);
    for (int i = 0; i < shape_count; ++i) {
        Shape *s = &shapes[i];
        printf("[[maybe_unused]] static const Schema shape%d[]={\n", i);
        for (int j = 0; j < s->count; ++j) {
            Type t = s->numeric_id[j] ? NUMBER : s->types[j];
            int base = t & ~(ARRAY | OPTIONAL);
            const char *kind = string_type((Type)base) || base == LIST ? "J_STRING" :
                               base == NUMBER ? "J_NUMBER" : base == BOOL ? "J_BOOL" : "J_OBJECT";
            printf("{\"%s\",%s,%d,%d,%s},\n", s->fields[j], kind, !!(t & OPTIONAL) || s->default_false[j],
                   base == LIST || (t & ARRAY), base >= RECORD ? format("shape%d", base - RECORD) : "NULL");
        }
        puts("{0}};");
    }
    puts("static const Source sources[EX_SOURCES]={");
    for (int i = 0; i < resource_count; ++i) {
        SourceDecl *s = resources[i].source;
        if(s->result==STRING){puts("{\"\",NULL,0},");continue;}
        printf("{%s,shape%d,%d},\n", s->pointer, (s->result & ~(ARRAY | OPTIONAL)) - RECORD, !!(s->result & ARRAY));
    }
    puts("};");
}
