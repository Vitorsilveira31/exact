// Declarations for projections of JSON sources. Record types are numbered in
// declaration order. Optional and array modifiers retain their element type.
enum { MAX_SHAPES = 128, MAX_FIELDS = 96, MAX_REQUESTS = 32 };
typedef struct {
    const char *owner;
    Type vocabulary;
    char *name, *fields[MAX_FIELDS];
    Type types[MAX_FIELDS];
    int bounds[MAX_FIELDS];
    bool flags[MAX_FIELDS], open_numbers[MAX_FIELDS], editor[MAX_FIELDS];
    bool default_false[MAX_FIELDS];
    int count, rows, period, declaration_line;
} Shape;
typedef struct {
    char *name, *url, *pointer, *params[MAX_ARGS];
    const char *url_literal;
    bool in_address[MAX_ARGS], in_header[MAX_ARGS], templated;
    Type types[MAX_ARGS], result;
    bool post, json, patch, compound, payload, local, serving, accept_json, live, has_timeout;
    bool explicit_json;
    unsigned timeout;
    char *graphql;
    char *headers[8], *values[8], *normalized[8];
    int header_count;
    int stream_parameter;
    int count;
} SourceDecl;
static SourceDecl product_source;
typedef struct {
    char *name, *prepare;
    SourceDecl *source;
    int completion, after, pages;
    const struct Json *events;
    unsigned refresh;
    bool family, conditional;
} ResourceDecl;
static bool http_members, http_payload, linux_local_resource;
static int post_reads, template_headers;
static char *remote_name, *remote_section, *remote_active;
static bool fieldbook, files_app;
// Fixed "data" literals can specialize a view that selects one icon by ID.
static struct {char *list,*ids[EX_ROWS];int count;} fixed_ids[64];
static int data_count;
static bool remote_mutations, chat_history, player;
static SourceDecl *local_chat;
static int array_sites, selections;
static Shape shapes[MAX_SHAPES];
static SourceDecl sources[MAX_REQUESTS];
static ResourceDecl resources[MAX_REQUESTS];
static int shape_count, source_count, resource_count;
static bool numeric_response;
static bool graphql_used;
static Type geometry_type, focus_event_type, wheel_event_type, pointer_event_type, snap_event_type, pan_event_type, tap_event_type;
static Type intersection_event_type,scroll_event_type;
static Type input_event_type,composition_event_type,toggle_event_type;
static bool read_frame, read_measure;
static Type geometry_shape(void) {
    if (!geometry_type) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="Geometry",.count=6,
            .fields={"x","y","width","height","provisional","unavailable"},
            .types={NUMBER,NUMBER,NUMBER,NUMBER,BOOL,BOOL}};
        geometry_type=(Type)(RECORD+shape_count++);
    }
    return geometry_type;
}
static bool focus_events;
static Type atom_event_type;
static Type atom_shape(void) {
    if (!atom_event_type) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        // web/src/atom-press.js passes the source range in UTF-16 units.
        shapes[shape_count]=(Shape){.name="AtomEvent",.count=9,
            .fields={"kind","source","href","start","end","shiftKey","ctrlKey","altKey","metaKey"},
            .types={STRING,STRING,STRING,NUMBER,NUMBER,BOOL,BOOL,BOOL,BOOL}};
        atom_event_type=(Type)(RECORD+shape_count++);
    }
    return atom_event_type;
}

// The model stores projected IDs in canonical string form. Use the
// same binary64 spelling for numeric IDs constructed in expressions.
static Expr parse_id(void) {
    Type t=read_id();
    Type carrier=numeric_id(t) ? NUMBER : STRING;
    need("(");
    char *value=as(expression(0),carrier);
    need(")");
    return (Expr){t,carrier==NUMBER ? format("decimal(%s,%s)",buffer(),value) : value};
}
static char *optional_id(char *field);
static Type function_type(void) {
    Type t=type();
    if ((t & ~OPTIONAL) == NUMBERS && declared_flags) t = BOOLS | (t & OPTIONAL);
    return take("?") ? t|OPTIONAL : t;
}

static Type declared_record(LocalName ref) {
    for (int i = 0; i < shape_count; ++i)
        if ((!shapes[i].owner || shapes[i].owner == ref.owner) && eq(shapes[i].name, ref.name))
            return shapes[i].vocabulary ? shapes[i].vocabulary : (Type)(RECORD + i);
    return 0;
}

// An explicit import can bind Entry to a record with a different name.
static bool take_stack_entry(void) {
    char *start = p;
    if (!take("Entry")) return false;
    if (declared_record(resolve_local("Entry"))) {
        p = start;
        return false;
    }
    for (int i = 0; i < shape_count; ++i)
        if (eq(shapes[i].name, "Entry")) fail("[contract-use-missing] import the record 'Entry' explicitly");
    return true;
}

static Type record_type(void) {
    LocalName ref = resolve_local(name());
    Type declared = declared_record(ref);
    if (declared) return declared;
    if (web_target && eq(ref.name,"AtomEvent")) return atom_shape();
    if ((web_target || native_model_target) && eq(ref.name,"Geometry")) return geometry_shape();
    if (eq(ref.name,"InputEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="InputEvent",.count=9,
            .fields={"value","checked","selectionStart","selectionEnd","selectionDirection",
                     "inputType","data","cancelable","isComposing"},
            .types={STRING,BOOL,NUMBER,NUMBER,STRING,STRING,OPTIONAL|STRING,BOOL,BOOL}};
        input_event_type=(Type)(RECORD+shape_count++);
        return input_event_type;
    }
    if (web_target && eq(ref.name,"CompositionEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="CompositionEvent",.count=1,.fields={"data"},.types={STRING}};
        composition_event_type=(Type)(RECORD+shape_count++);
        return composition_event_type;
    }
    if (web_target && eq(ref.name,"ToggleEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="ToggleEvent",.count=2,.fields={"oldState","newState"},.types={STRING,STRING}};
        toggle_event_type=(Type)(RECORD+shape_count++);
        return toggle_event_type;
    }
    if (web_target && eq(ref.name,"IntersectionObserverEntry")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="IntersectionObserverEntry",.count=2,
            .fields={"isIntersecting","intersectionRatio"},.types={BOOL,NUMBER}};
        intersection_event_type=(Type)(RECORD+shape_count++);
        return intersection_event_type;
    }
    if ((web_target || shop_app) && eq(ref.name,"ScrollEvent")) {
        if (scroll_event_type) return scroll_event_type;
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="ScrollEvent",.count=8,
            .fields={"scrollLeft","scrollTop","scrollWidth","scrollHeight","clientWidth","clientHeight",
                     "firstVisibleKey","firstVisibleOffset"},
            .types={NUMBER,NUMBER,NUMBER,NUMBER,NUMBER,NUMBER,STRING|OPTIONAL,NUMBER}};
        scroll_event_type=(Type)(RECORD+shape_count++);
        return scroll_event_type;
    }
    if (web_target && eq(ref.name,"SnapEvent")) {
        if (shape_count>MAX_SHAPES-2) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="SnapTarget",.count=2,.fields={"id","key"},
            .types={STRING,STRING|OPTIONAL}};
        Type target=(Type)((RECORD+shape_count++)|OPTIONAL);
        shapes[shape_count]=(Shape){.name="SnapEvent",.count=2,
            .fields={"snapTargetBlock","snapTargetInline"},.types={target,target}};
        snap_event_type=(Type)(RECORD+shape_count++);
        return snap_event_type;
    }
    if (eq(ref.name,"TapEvent")) {
        if (!web_target && !(target && eq(target,"android")))
            fail("positioned double tap gestures require Android or Web");
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="TapEvent",.count=2,
            .fields={"offsetX","offsetY"},.types={NUMBER,NUMBER}};
        tap_event_type=(Type)(RECORD+shape_count++);
        return tap_event_type;
    }
    if (web_target && eq(ref.name,"PanEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="PanEvent",.count=3,
            .fields={"dx","dy","clause"},.types={NUMBER,NUMBER,NUMBER}};
        pan_event_type=(Type)(RECORD+shape_count++);
        return pan_event_type;
    }
    if (web_target && eq(ref.name,"PointerEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        // See web/src/pointer-payload.js. Text selection ranges need a separate record.
        shapes[shape_count]=(Shape){.name="PointerEvent",.count=14,
            .fields={"offsetX","offsetY","button","buttons","pressure","pointerType","pointerId",
                     "clientX","clientY","shiftKey","ctrlKey","altKey","metaKey","isPrimary"},
            .types={NUMBER,NUMBER,NUMBER,NUMBER,NUMBER,STRING,NUMBER,NUMBER,NUMBER,BOOL,BOOL,BOOL,BOOL,BOOL}};
        pointer_event_type=(Type)(RECORD+shape_count++);
        return pointer_event_type;
    }
    if (web_target && eq(ref.name,"WheelEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        // Field order is the wire format returned by web/src/wheel.js.
        shapes[shape_count]=(Shape){.name="WheelEvent",.count=11,
            .fields={"offsetX","offsetY","deltaX","deltaY","deltaMode",
                     "shiftKey","ctrlKey","altKey","metaKey","phase","momentum"},
            .types={NUMBER,NUMBER,NUMBER,NUMBER,NUMBER,BOOL,BOOL,BOOL,BOOL,STRING,BOOL}};
        wheel_event_type=(Type)(RECORD+shape_count++);
        return wheel_event_type;
    }
    if ((web_target || native_model_target) && eq(ref.name,"FocusEvent")) {
        if (shape_count==MAX_SHAPES) fail("too many shapes");
        shapes[shape_count]=(Shape){.name="FocusEvent",.count=3,
            .fields={"target","relatedTarget","within"},.types={STRING,OPTIONAL|STRING,BOOL}};
        focus_event_type=(Type)(RECORD+shape_count++);
        return focus_event_type;
    }
    fail("unknown shape '%s'", ref.name);
}
static void check_function_name(char *id) {
    check_binding_name(id);
    check_local(id);
    for (int i=0;i<function_count;++i)
        if (functions[i].owner==path && eq(id,functions[i].name)) fail("duplicate function");
    // Constructors provided by contract/types/src/records.rs.
    const char *names[]={"MediaMetadata","TextDecorations","TextDecorationSpan",
                         "AtomFace","DOMRect","Picked","ToggleEvent",NULL};
    for (int i=0;names[i];++i)
        if (eq(id,names[i])) fail("type-fn-shape-name: '%s' names a record constructor",id);
}

static char *function_parameter(const Function *f) {
    char *id=name();
    check_binding_name(id);
    for (int i=0;i<f->count;++i)
        if (eq(id,f->params[i])) fail("syntax-duplicate-declaration: duplicate parameter '%s'",id);
    return id;
}

// Check after parsing so the relative order of fn, routes and type makes
// no difference. Compiler-created records have no source declaration.
static void check_record_names(const char *routed_file) {
    for (int i=0;i<shape_count;++i) {
        const Shape *s=&shapes[i];
        if (!s->declaration_line) continue;
        const char *code=NULL;
        if (eq(s->name,"Geometry") || eq(s->name,"Failure")) code="type-duplicate-shape";
        if (s->owner==routed_file && (eq(s->name,"Router") || eq(s->name,"Tab") ||
            eq(s->name,"Entry") || eq(s->name,"Params") || eq(s->name,"SharedFiles")))
            code="type-shape-reserved";
        for (int j=0;j<function_count && !code;++j)
            if (functions[j].owner==s->owner && eq(functions[j].name,s->name)) code="type-fn-shape-name";
        if (code) {
            path=s->owner;
            line=s->declaration_line;
            fail("%s: record '%s' conflicts with a declaration in this file",code,s->name);
        }
    }
}

static void shape_decl(bool object) {
    if (shape_count == MAX_SHAPES) fail("too many shapes");
    Shape *s = &shapes[shape_count];
    s->owner = path;
    s->declaration_line = line;
    s->name = name();
    check_local(s->name);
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
        s->types[s->count] = type();
        s->open_numbers[s->count]=(s->types[s->count]&~OPTIONAL)==NUMBERS && open_number_list;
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
static int builder_count;
static Expr project(Type t, char *code) {
    if (t == NUMBERS || t == BOOLS) code=format("number_array(%s)",code);
    if (numeric_id_list(t)) code=format("record_ids(%s,%s)",list_buffer(),code);
    else if (text_list(t)) code = format("json_list(%s,%s)", list_buffer(), code);
    if (stored_text(t)) code = format("json_text(%s)", code);
    if (t == NUMBER) code = format("json_num(%s)", code);
    if (t == BOOL) code = format("(json_num(%s)!=0)", code);
    return (Expr){t, code};
}
enum { EDITOR_ROWS=512 };
static const char *editor_list;
static bool *editor_field;
static bool reads_density;
static void catalog_projection(const char *, const char *, const char *);
static Type member_type(const Shape *shape, int i) {
    Type t = shape->types[i];
    if (shape->flags[i] && (t & ~OPTIONAL) == NUMBERS) return BOOLS | (t & OPTIONAL);
    return t;
}
static Expr record_member(Expr obj) {
    if (obj.type < RECORD || obj.type >= ARRAY) fail("expected a known record type");
    char *key = name();
    if (eq(key,"devicePixelRatio")) reads_density=true;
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
    for (int i = 0; i < s->count; ++i)
        if (duo && eq(key,s->fields[i]) && eq(obj.code,"NULL") && (s->types[i]&OPTIONAL))
            return (Expr){s->types[i],"NULL"};
        else if (eq(key, s->fields[i])) {
            char *field=format("json_member(%s,\"%s\")",obj.code,key);
            if (numeric_id(s->types[i])) {
                if (s->types[i]&OPTIONAL) return (Expr){s->types[i],optional_id(field)};
                return (Expr){s->types[i],format("record_id(%s,%s)",buffer(),field)};
            }
            // A nested row can ask for a sibling list length without copying its strings.
            char *start=p;
            if (text_list(s->types[i]) && take(".") && take("length"))
                return (Expr){NUMBER,format("json_count(%s)",field)};
            p=start;
            Expr member=project(member_type(s,i),field);
            if (shop_app && (text_list(member.type) || (member.type & ARRAY)))
                catalog_projection(s->fields[i], obj.code, member.code);
            if (web_target && s->open_numbers[i] && !strncmp(obj.code,"source_value(&resources[",24)) {
                editor_list=member.code;
                editor_field=&s->editor[i];
            }
            return member;
        }
    fail("unknown member %s.%s", s->name, key);
}
static void check_match_choices(const char *, const char *, const char *);
#include "compile-variant.h"
// string() emits an octal escape for each byte. Read that value rather
// than looking for braces in source text, which may use Unicode escapes.
static bool decoded_bytes(const char *code,char *out) {
    if (!code || *code++!='"') return false;
    int left=CAP-1;
    while (*code=='\\') {
        if (!left--) return false;
        unsigned value=0;
        ++code;
        for (int i=0;i<3;++i) {
            if (*code<'0' || *code>'7') return false;
            value=8*value+(*code++-'0');
        }
        *out++=(char)value;
    }
    *out=0;
    return eq(code,"\"");
}
// A source can interpolate text, numbers and booleans in X-* values.
// Keep the existing transport restrictions and reject malformed placeholders
// before constructing any request. Secret references are not supported.
static void check_header_value(SourceDecl *s,const char *v) {
    while (*v && *v!='"') {
        if (*v=='{' && web_target) {
            const char *key=++v;
            while (*v && *v!='}' && *v!='"') ++v;
            if (*v!='}' || v==key) fail("invalid header parameter");
            int k=0;
            while (k<s->count && (strlen(s->params[k])!=(size_t)(v-key) || strncmp(key,s->params[k],v-key))) ++k;
            if (k==s->count || (s->types[k]!=STRING && !id_type(s->types[k]) && s->types[k]!=NUMBER && s->types[k]!=BOOL))
                fail("expected a scalar header parameter");
            s->in_header[k]=s->templated=true;
        } else if (*v<' ' || *v>'~' || *v=='\\' || *v=='{' || *v=='}') fail("expected a printable HTTP header");
        ++v;
    }
}
#include "compile-timeouts.h"
static bool source_option(SourceDecl *s,const char *api) {
    if (!api && !s->post && take("method")) {
        if (take("\"PATCH\"")) s->patch=true;
        else need("\"POST\"");
        s->post=true;
        return true;
    }
    return request_setting(s);
}
static bool account_header(SourceDecl *s);
static void check_target_request(const SourceDecl *s, const char *reader);
// desktop/gtk-http.h already sends Content-Type for JSON bodies. Consume
// the equivalent explicit declaration once, never forward a second copy.
static bool json_content_type(bool *seen) {
    space();
    if (*p!='"' || (p[1]!='C' && p[1]!='c' && p[1]!='\\'))
        return false;
    char *start=p, key[CAP], value[CAP];
    if (!decoded_bytes(string(),key)) fail("expected HTTP header name");
    for (char *q=key; *q; ++q) *q=(char)tolower((unsigned char)*q);
    if (!eq(key,"content-type")) {
        p=start;
        return false;
    }
    if (*seen || !decoded_bytes(string(),value) || !eq(value,"application/json"))
        fail("expected one Content-Type: application/json");
    *seen=true;
    return true;
}
static void source_parameters(SourceDecl *s) {
    need("(");
    if (!take(")")) {
        do {
            if (s->count == MAX_ARGS) fail("too many source arguments");
            int i = s->count++;
            s->params[i] = name();
            need(":");
            s->types[i] = type();
            if (web_target && take("?")) s->types[i]|=OPTIONAL;
            Type t=s->types[i];
            if (web_target && (t&OPTIONAL)) {
                s->payload=s->compound=true;
                continue;
            }
            if (t!=STRING && !id_type(t) && t!=NUMBER) {
                if (text_list(t) || t==NUMBERS || (t>=RECORD && t<ARRAY)) s->payload=true;
                else if (t!=BOOL && !(t&ARRAY)) fail("expected a URL or JSON value");
                s->compound=true;
            }
        } while (take(","));
        need(")");
    }
}
static void bind_post_stream(SourceDecl *s,const char *url,bool loopback);
static void source_at(int parent,const char *api,const char *origin) {
    if (source_count == MAX_REQUESTS) fail("too many sources");
    SourceDecl *s = &sources[source_count++];
    s->name = name();
    if (api) {
        s->name=format("%s.%s",api,s->name);
        for (int j=0;j<source_count-1;++j)
            if (eq(sources[j].name,s->name)) fail("duplicate API source '%s'",s->name);
    }
    source_parameters(s);
    if (!take("->")) {
        need("as");
        if (take("remote")) {
            need("X3RS");
            if (s->count!=1 || s->types[0]!=STRING || remote_name)
                fail("expected one X3RS showcase source");
            remote_name=s->name;
            block(0); need("url");
            need(format("\"https://sdui-demo.example/api/screen?section={%s}\"",s->params[0]));
            next(); --source_count;
            return;
        }
        need("shape");
    }
    s->result = type();
    if (take("?")) s->result |= OPTIONAL;
    Type base=s->result & ~(ARRAY | OPTIONAL);
    bool numeric_list=web_target && s->result==NUMBERS && open_number_list;
    if (base<RECORD && base!=NUMBER && base!=BOOL && base!=STRING && !id_type(base) && !id_list(base) && !numeric_list)
        fail("expected a scalar or record result");
    int level = block(parent);
    while (indent==level && source_option(s,api)) next();
    if (indent!=level) fail("expected source address");
    if (api) {
        if (take("post")) s->post=true;
        else need("get");
        space();
        if (p[0]!='"' || p[1]!='/' || p[2]=='/') fail("expected an absolute API path");
        p=format("\"%s%s",origin,p+1);
    } else {
        if (web_target && take("origin")) {
            need("serving");
            s->serving=true;
            next();
            if (indent!=level) fail("expected a serving origin URL");
        }
        need("url");
    }
    space();
    bool loopback=!strncmp(p,"\"http://127.0.0.1:",sizeof "\"http://127.0.0.1:"-1);
    if (s->serving) {
        if (p[0]!='"' || p[1]!='/' || p[2]=='/' || strchr(p,'\\') || strchr(p,'#'))
            fail("expected an absolute path within the serving origin");
    } else if (loopback) {
        const char *port=p+sizeof "\"http://127.0.0.1:"-1;
        if (!digit(*port) || port[strspn(port,"0123456789")]!='/')
            fail("expected a numeric loopback port and local path");
    } else if (web_target && !strncmp(p,"\"http://127.0.0.1/",sizeof "\"http://127.0.0.1/"-1)) loopback=true;
    else if (strncmp(p, "\"https://", 9)) fail("only HTTPS or loopback sources supported");
    if (!s->serving) {
        const char *authority = p + (loopback?8:9);
        int len = strcspn(authority, "/?\"");
        if (!len || strcspn(authority, "{}@\\ \t") < (size_t)len) fail("expected a literal HTTPS host");
    }
    s->url_literal = p;
    s->url = string();
    char url[CAP];
    if (!decoded_bytes(s->url,url)) fail("expected a literal source address");
    for (int k=0;k<s->count;++k) {
        s->in_address[k]=strstr(url,format("{%s}",s->params[k]))!=NULL;
        Type t=s->types[k];
        if (web_target && s->in_address[k] && t!=STRING && !id_type(t) && t!=NUMBER && t!=BOOL)
            fail("expected a scalar URL parameter");
    }
    s->pointer = "\"\"";
    next();
    bool pointer=false, accept=false, content_type=false;
    while (indent==level) {
        if (source_option(s,api)) {
            next();
            continue;
        }
        if (take("header")) {
            if (account_header(s)) {
                // The Linux account host supplies this header at dispatch only.
            } else if (target && eq(target,"linux") && json_content_type(&content_type)) {
                // The body directive can follow its header.
                s->explicit_json=true;
            } else if (!accept && take("\"Accept\"")) {
                need("\"application/json\"");
                s->accept_json=true;
                accept=true;
            } else {
                // Permit printable X-* metadata, never transport overrides.
                space();
                int k=s->header_count;
                if (k==8 || (strncmp(p,"\"X-",3) && strncmp(p,"\"x-",3))) fail("unsupported HTTP header");
                int n=strspn(p+3,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-");
                if (!n || p[3+n]!='"') fail("invalid HTTP header name");
                char *key=format("%.*s",n,p+3);
                for (int j=0;j<n;++j) key[j]=(char)tolower((unsigned char)key[j]);
                if (!strncmp(key,"http-",5) || !strncmp(key,"method-",7) || !strncmp(key,"forwarded",9) ||
                    !strncmp(key,"original-",9) || !strncmp(key,"rewrite-",8))
                    fail("unsupported transport header");
                for (int j=0;j<k;++j)
                    if (eq(s->normalized[j],key)) fail("duplicate HTTP header");
                s->normalized[k]=key;
                s->headers[k]=string();
                space();
                if (*p!='"') fail("expected a literal header value");
                check_header_value(s,p+1);
                s->values[k]=string();
                ++s->header_count;
            }
        } else if (!pointer && take("pointer")) {
            s->pointer=string();
            pointer=true;
        } else if (web_target && !s->post && !s->json && take("graphql")) {
            s->graphql=string();
            graphql_used=s->post=s->json=s->payload=true;
        } else if (!s->json && take("body")) {
            need("json");
            s->json=true;
        } else fail("duplicate or unsupported source directive");
        next();
    }
    if (s->serving && (s->post || s->header_count)) fail("serving streams require an uncredentialed GET");
    if (content_type && (!s->post || !s->json)) fail("Content-Type requires a JSON POST or PATCH");
    if (s->json && !s->post) fail("expected POST for body");
    // Numeric IDs are stored as canonical text in the model. Keep them
    // out of the raw scalar writer: request_fields validates their carrier.
    if (s->json)
        for (int k=0;k<s->count;++k) if (numeric_id(s->types[k])) s->payload=true;
    if (s->templated) {
        if (!s->json) fail("header arguments require a JSON body");
        s->payload=true;
    }
    if (s->compound && !s->json)
        for (int k=0;k<s->count;++k)
            if (s->payload || s->post || s->types[k]&ARRAY) fail("structured parameters require JSON");
    if (indent > parent) fail("unsupported source directive");
    bind_post_stream(s,url,loopback);
}
static void source_decl(void) {
    source_at(0,NULL,NULL);
}
static bool bind_catalog(char *id, const SourceDecl *ops, int count);
static void post_api(char *id, int member, SourceDecl api) {
    api.post = api.json = true;
    char url[CAP];
    if (!decoded_bytes(api.url, url) || strncmp(url, "https://", 8) ||
        strpbrk(url, " {}#\\\t\n\r")) fail("expected a fixed HTTPS endpoint");
    const char *host = url + 8;
    size_t length = strcspn(host, "/?");
    if (!length || memchr(host, '@', length)) fail("expected a literal HTTPS host");
    need("header");
    if (!json_content_type(&api.explicit_json)) fail("expected a JSON content type");
    next();
    need("body"); need("json"); next();
    SourceDecl ops[MAX_REQUESTS];
    int count = 0;
    while (indent == member && take("source")) {
        if (count == MAX_REQUESTS) fail("too many API sources");
        SourceDecl s = api;
        s.name = format("%s.%s", id, name());
        for (int j = 0; j < count; ++j)
            if (eq(ops[j].name, s.name)) fail("duplicate API source '%s'", s.name);
        source_parameters(&s);
        need("->");
        s.result = type();
        block(member);
        need("pointer");
        s.pointer = string();
        next();
        for (int k = 0; k < s.count; ++k)
            if (numeric_id(s.types[k])) s.payload = true;
        ops[count++] = s;
    }
    if (indent > 0 || !count) fail("expected API sources");
    if (bind_catalog(id, ops, count)) return;
    if (!web_target) fail("unsupported shared POST endpoint for this target");
    for (int i = 0; i < count; ++i) {
        if (source_count == MAX_REQUESTS) fail("too many sources");
        for (int j = 0; j < source_count; ++j)
            if (eq(sources[j].name, ops[i].name)) fail("duplicate API source '%s'", ops[i].name);
        sources[source_count++] = ops[i];
    }
}
static void api_decl(void) {
    char *api=name(), origin[CAP];
    int member=block(0);
    unsigned timeout=0;
    if (take("timeout")) {
        timeout=timeout_ms(true);
        next();
        if (indent!=member) fail("expected API origin");
    }
    need("url");
    space();
    SourceDecl endpoint = {.url_literal=p};
    endpoint.url = string();
    next();
    if (indent == member && take("method")) {
        need("\"POST\"");
        endpoint.timeout = timeout;
        next();
        post_api(api, member, endpoint);
        return;
    }
    if (!web_target) fail("unsupported API for this target");
    if (!decoded_bytes(endpoint.url,origin) || strncmp(origin,"https://",8) || !origin[8] ||
        origin[8+strspn(origin+8,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.:-")])
        fail("expected a literal HTTPS origin");
    int first=source_count;
    while (indent==member) {
        if (take("timeout")) {
            if (timeout) fail("duplicate API timeout");
            timeout=timeout_ms(true);
            next();
            continue;
        }
        need("source");
        source_at(member,api,origin);
    }
    if (first==source_count) fail("expected API sources");
    for (int i=first;i<source_count;++i)
        if (!sources[i].has_timeout) sources[i].timeout=timeout;
}
static SourceDecl *shop_home_source;
static char *source_name(void) {
    char *id=name();
    if ((web_target || (shop_api && eq(id,shop_api))) && take(".")) return format("%s.%s",id,name());
    return id;
}
static int resource_index(char *id) {
    // Siblings may both declare "detail". Resolve the binding in scope.
    Binding *local=lookup(id);
    if (local) for (int i=0;i<resource_count;++i)
        if (resources[i].name==local->name) return i;
    for (int i = 0; i < resource_count; ++i)
        if (eq(id, resources[i].name)) return i;
    fail("unknown resource '%s'", id);
}
static bool catalog_status(const char *id, const char *status, Expr *value);
static Expr read_resource_status(char *id, char *key) {
    Expr local;
    if (shop_app && catalog_status(id, key, &local)) return local;
    int i = resource_index(id);
    if (resources[i].pages) return (Expr){BOOL,format("pages%d.%s",i,key)};
    if (eq(key,"pendingMore") || eq(key,"failedMore") || eq(key,"hasMore") || eq(key,"capped"))
        fail("%s requires a paginated resource",key);
    if (resources[i].family) {
        if (eq(key,"failed")) return (Expr){BOOL,format("(family%d.failed>=0)",i)};
        return (Expr){BOOL,format("family%d.%s",i,key)};
    }
    if (resources[i].events) {
        if (eq(key,"pending")) return (Expr){BOOL,format("(resources[%d].changed || (resources[%d].token && !resources[%d].received))",i,i,i)};
        if (eq(key,"current")) return (Expr){BOOL,format("(source_value(&resources[%d])!=NULL)",i)};
    }
    if(eq(key,"pending") && resources[i].source->live)
        return (Expr){BOOL,format("(resources[%d].changed || (resources[%d].token && !resources[%d].quiet))",i,i,i)};
    if (eq(key,"pending")) return (Expr){BOOL,format("source_pending(&resources[%d])",i)};
    return (Expr){BOOL, eq(key, "current") ? format("source_answer_current(&resources[%d])", i)
                                             : format("source_failed(&resources[%d])", i)};
}
static Expr look_expression(int *out, bool full);
static int address_reads;
static Expr resource_status(char *key) {
    char *id = name();
    need(")");
    return read_resource_status(id, key);
}
static Expr source_argument(SourceDecl *source,int index);
static char *request_field(SourceDecl *s,int k) {
    if (s!=local_chat || k!=s->stream_parameter) return field_init(s->params[k],s->types[k]);
    // Capture the submitted flag even if the expression reads state changed later in the action.
    return format("{.key=\"%s\",.kind=J_BOOL,.number=(pending.streaming=%s)},",
                  s->params[k],as(source_argument(s,k),BOOL));
}
// Evaluate each argument once. The URL and canonical JSON body share the same values.
static char *request_fields(SourceDecl *s,const char *headers) {
    http_payload=true;
    char *fields="";
    for (int k=0;k<s->count;++k) {
        space();
        if (*p==')') fail("%s: argument %d is missing",s->name,k+1);
        if (k) need(",");
        // The credential-in-address check must also see POST arguments.
        if (numeric_id_list(s->types[k])) {
            char *arg=as(source_argument(s,k),s->types[k]);
            if (builder_count>=256) fail("too many request arrays");
            fields=format("%sid_number_list(\"%s\",&objects[%d],%s),",fields,s->params[k],builder_count++,arg);
        } else if (numeric_id(s->types[k])) {
            char *arg=as(source_argument(s,k),s->types[k]);
            const char *make=(s->types[k]&OPTIONAL) ? "id_option_field" : "id_number_field";
            fields=format("%s%s(\"%s\",%s),",fields,make,s->params[k],arg);
        } else if (web_target && s->in_address[k] && (s->types[k]==STRING || id_type(s->types[k]))) {
            const char *value=as(source_argument(s,k),s->types[k]);
            fields=format("%s{.key=\"%s\",.kind=J_STRING,.text=%s},",fields,s->params[k],value);
        } else fields=format("%s%s",fields,request_field(s,k));
    }
    char *options="";
    if (s->templated) {
        if (template_headers<s->header_count) template_headers=s->header_count;
        unsigned omit=0;
        for (int k=0;k<s->count;++k)
            if (!s->graphql && s->in_header[k] && !s->in_address[k]) omit|=1u<<k;
        char *patterns="";
        for (int j=0;j<s->header_count;++j) patterns=format("%s%s,",patterns,s->values[j]);
        options=format(",.headers=%s,.patterns=(const char *[]){%sNULL},.omit=%u",headers,patterns,omit);
    }
    if (s->graphql) options=format("%s,.query=%s",options,s->graphql);
    return format("(RequestFields){.values=%s%s}",object_call(fields,s->count),options);
}
static Expr source_input(SourceDecl *source,int index,int *reads) {
    if (source->local) {
        space();
        if (alpha(*p)) {
            char *at=p, *key=name();
            space();
            if (*p=='=' && p[1]!='=') {
                ++p;
                if (!eq(key,source->params[index])) fail("expected argument '%s'",source->params[index]);
            } else p=at;
        }
    }
    return reads ? look_expression(reads,true) : expression(0);
}
static Expr source_argument(SourceDecl *source,int index) {
    return source_input(source,index,web_target && source->in_address[index] ? &address_reads : NULL);
}
static void add_address_reads(int head);
static bool launch_dependency(int head);
#include "compile-providers.h"
static void bind_post_stream(SourceDecl *s,const char *url,bool loopback) {
    const Json *posts=json_member(manifest,"ndjson_posts");
    const Json *row=json_member(posts,s->name);
    if (!row) return;
    if (local_chat || posts->count!=1 || row->kind!=J_OBJECT || row->count!=5)
        fail("ndjson_posts requires one source with five options");
    if (!loopback || !s->post || !s->json || s->patch || s->graphql ||
        s->result<RECORD || s->result>=ARRAY)
        fail("ndjson_posts requires a loopback JSON POST returning a record");
    const char *authority=url+strlen("http://");
    const char *grant=format("net.fetch http://%.*s",(int)strcspn(authority,"/"),authority);
    const Json *grants=json_member(manifest,"grants");
    const Json *g=grants && grants->kind==J_ARRAY ? grants->first : NULL;
    while (g && !eq(json_text(g),grant)) g=g->next;
    if (!g) fail("ndjson_posts requires the grant '%s'",grant);
    const Json *idle=json_member(row,"idle_ms");
    if (!idle || !idle->u32 || idle->number<100 || idle->number>3600000)
        fail("ndjson_posts needs idle_ms from 100 to 3600000");
    const char *flag=json_text(json_member(row,"when_body"));
    for (int k=0;k<s->count;++k)
        if (eq(s->params[k],flag) && s->types[k]==BOOL && !s->in_address[k] && !s->in_header[k]) {
            s->stream_parameter=k;
            local_chat=s;
            return;
        }
    fail("ndjson_posts needs a boolean when_body parameter in the request body");
}
static void checked_provider(char *binding,char *id);
// read(id) for id in ids: reserve one host slot per distinct, live key.
// The family is prepared at its last slot, after any derives read by ids.
static void member_resource(int i, SourceDecl *s, char *item) {
    ResourceDecl *r=&resources[i];
    need(item); need("in");
    Expr ids=source_argument(s,0);
    Type keys=s->types[0];
    if ((keys==STRING && ids.type!=LIST) || (keys==NUMBER && ids.type!=NUMBERS) ||
        (keys==BOOL && ids.type!=BOOLS)) fail("incorrect item resource key type");
    if (!s->in_address[0])
        fail("an item resource URL must use its key");
    need("as"); need("shape");
    Type t=type();
    if (t!=s->result || (t&(ARRAY|OPTIONAL))) fail("expected a scalar or record member");
    if (i+EX_ROWS>MAX_REQUESTS) fail("too many item resource slots");
    http_members=true;
    for (int j=0;j<EX_ROWS;++j)
        r[j]=(ResourceDecl){.name=r->name,.source=s,.prepare="",.family=true};
    resource_count=i+EX_ROWS;
    char *setup="", *list=ids.code;
    if (keys!=STRING) {
        setup=format("Numbers xs=%s; List ids={0}; if(xs.count>EX_ROWS)overflow=1;"
                     "else for(int j=0;j<xs.count;++j) list_push(&ids,%s);",
                     ids.code,keys==BOOL?"xs.items[j]?\"true\":\"false\"":"decimal(number_key,slot_number(xs.items[j]))");
        if (keys==NUMBER) setup=format("char number_key[64];%s",setup);
        list="&ids";
    }
    r[EX_ROWS-1].prepare=format("{%s source_family(&family%d,resources+%d,%s,%s,\"%s\",model.refresh[%d]);}",
                                setup,i,i,list,s->url,s->params[0],i);
    Type result=t==STRING ? LIST : t==NUMBER ? NUMBERS : t==BOOL ? BOOLS : t|ARRAY;
    char *value=format("&family%d.value",i);
    bind(r->name,project(result,value),false);
    next();
}
#include "compile-pagination.h"
static void resource_decl(void) {
    if (resource_count == MAX_REQUESTS) fail("too many resources");
    int i = resource_count++;
    ResourceDecl *r = &resources[i];
    r->name = name();
    need("=");
    char *id = source_name();
    for (int j = 0; j < source_count; ++j)
        if (eq(sources[j].name, id)) r->source = &sources[j];
    SourceDecl *s = r->source;
    if (!s && eq(id,"readHost") && manifest_package("local/diagnostics")) {
        if (check_only) app_worker_use(id);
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
    if (!s || s==account_profile) {
        --resource_count;
        checked_provider(r->name, id);
        return;
    }
    if (check_only) check_target_request(s,r->name);
    if (s->post && (!s->json || s->patch)) fail("expected a JSON POST query");
    if (web_target) r->events=json_member(json_member(manifest,"event_streams"),r->name);
    if (r->events && (s->timeout || s->live)) fail("event streams require timeout none and no live");
    if (s->serving && !r->events) fail("expected event_streams for a serving source");
    if (r->events && (s->post || s->local || s->accept_json || s->header_count || !s->url_literal))
        fail("event streams require an uncredentialed GET");
    need("(");
    space();
    if (!s->post && s->count==1 && alpha(*p)) {
        char *saved=p, *item=name();
        if (take(")") && take("for")) {
            if (s->live) fail("live sources require a resource with one answer");
            if (r->events) fail("event stream families are unsupported");
            member_resource(i,s,item);
            return;
        }
        p=saved;
    }
    if (web_target && page_block_ahead()) {
        paged_resource(i,s);
        return;
    }
    char *args = s->post ? request_fields(s,format("&query_bodies[%d].staged_headers",post_reads)) : "";
    char *context=NULL;
    int inputs[MAX_ARGS]={0}, gate_reads=0;
    for (int k = 0; !s->post && k < s->count; ++k) {
        bool with=web_target && k==s->count-1 && take(")");
        if (with) {
            need("with");
            if (r->events || s->in_address[k] || s->in_header[k] ||
                (s->types[k]!=NUMBER && s->types[k]!=BOOL && s->types[k]!=STRING))
                fail("expected a scalar context outside the request address");
        } else if (k) need(",");
        char *value = as(source_input(s,k,&inputs[k]), s->types[k]);
        if (s->types[k] == NUMBER) value = format("decimal(%s,%s)", buffer(), value);
        if (s->types[k] == BOOL) value = format("(%s?\"true\":\"false\")", value);
        if (with) context=context_read(i,value);
        else args = format("%s{\"%s\",%s},", args, s->params[k], value);
    }
    if (!context) need(")");
    r->conditional=take("when");
    char *active = r->conditional ? as(look_expression(&gate_reads,true), BOOL) : "1";
    if (take("as")) {
        need("shape");
        Type result = type();
        if (take("?")) result |= OPTIONAL;
        if (result != s->result) fail("incorrect response type for '%s'", id);
        if (result==NUMBERS && !open_number_list) fail("expected number[] response");
    } else if (!web_target && s != shop_home_source) fail("expected resource shape");
    char *value=format("source_value(&resources[%d])",i);
    if (take("else")) {
        need("empty"); need("(");
        if (!take(")")) {
            if (!web_target || s->result<RECORD || s->result>=ARRAY) fail("expected record defaults");
            char *fallback=construct_record(s->result).code;
            value=format("(%s?%s:%s)",value,value,fallback);
        }
    }
    if (take("keep")) {
        if (r->events) fail("event streams cannot use keep");
        if (launch_dependency(gate_reads))
            fail("[lower-resource-keep-identity] %s gate depends on runtime state",r->name);
        for (int k=0;k<s->count;++k)
            if (launch_dependency(inputs[k]))
                fail("[lower-resource-keep-identity] %s argument %d depends on runtime state",r->name,k);
    }
    if (web_target) for (int k=0;k<s->count;++k)
        if (s->in_address[k]) add_address_reads(inputs[k]);
    char *refresh=format("model.refresh[%d]",i);
    if (!r->events) refresh=format("source_refresh(&resources[%d],%s)",i,refresh);
    if (s->post)
        r->prepare=format("source_post(&resources[%d],&query_bodies[%d],(%s)?%s:\"\",%s,%s);",
                          i,post_reads++,active,s->url,args,refresh);
    else r->prepare = format("source_prepare(&resources[%d],(%s)?%s:\"\",(const SourceArg[]){%s{0}},%s);",
                        i, active, s->url, args, refresh);
    if (context || s->live || s->timeout) {
        http_members=true;
        r->prepare=format("resources[%d].member=true;%s%s",i,r->prepare,context ? context : "");
    }
    Expr answer=project(s->result,value);
    if (numeric_id(s->result)) answer.code=(s->result&OPTIONAL) ? optional_id(value)
        : format("record_id(%s,%s)",buffer(),value);
    bind(r->name,answer,false);
    if (s->result==NUMBERS) {
        numeric_response=true;
        bindings[bound-1].number_extent=EX_KEYED_ROWS;
    }
    next();
}

// sample_reply serves one set of requests by URL. Bind the complete set
// before replacing the host transport, including the wire types of each reply.
enum {
    SAMPLE_NOTES = 1, SAMPLE_NOTE = 2, SAMPLE_RENAME = 4,
    SAMPLE_PAGE = 8, SAMPLE_SEARCH = 16, SAMPLE_PRODUCTS = 32,
};

static bool sample_note(Type type) {
    const Shape *record = worker_record(type);
    const Type *id = worker_field(record, "id");
    if (!id || (*id != NUMBER && (!numeric_id(*id) || (*id & OPTIONAL)))) return false;
    if (!provider_has_field(type, "title", STRING)) return false;
    if (record->count == 2) return true;
    if (record->count != 3) return false;
    for (int j = 0; j < record->count; ++j)
        if (eq(record->fields[j], "pinned")) return record->types[j] == BOOL && record->default_false[j];
    return false;
}

static unsigned sample_source(const SourceDecl *s) {
    char url[CAP];
    if (!s->url_literal || !decoded_bytes(s->url, url) || s == account_profile ||
        s->header_count || s->accept_json || s->explicit_json || s->live || s->has_timeout ||
        s->post != s->patch || s->json != s->patch || !eq(s->pointer, "\"\"")) return 0;
    Type result = s->result;
    if (!s->count && !s->patch && (result & ARRAY)) {
        Type row = result & ~ARRAY;
        if (eq(url, "https://notes.example/notes") && sample_note(row)) return SAMPLE_NOTES;
        if (eq(url, "https://products.example/items") &&
            RETURNS_FIELDS(row, {"id", NUMBER}, {"title", STRING})) return SAMPLE_PRODUCTS;
    }
    if (s->count != (s->patch ? 2 : 1) || !s->in_address[0]) return 0;
    if (eq(url, "https://notes.example/notes/{id}") && stored_text(s->types[0]) &&
        !numeric_id(s->types[0]) && sample_note(result)) {
        if (!s->patch) return SAMPLE_NOTE;
        if (eq(s->params[1], "title") && s->types[1] == STRING) return SAMPLE_RENAME;
    }
    if (s->patch) return 0;
    bool page = s->types[0] == NUMBER && eq(url, format("https://list.example/rows/{%s}", s->params[0]));
    bool search = s->types[0] == STRING && eq(url, format("https://list.example/search/{%s}", s->params[0]));
    if (!page && !search) return 0;
    Type row = provider_row(result, "rows", page ? 2 : 1, 2);
    if (!RETURNS_FIELDS(row, {"id", STRING}, {"title", STRING})) return 0;
    if (page && !provider_has_field(result, "last", BOOL)) return 0;
    return page ? SAMPLE_PAGE : SAMPLE_SEARCH;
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
    unsigned requests = 0;
    for (int i = 0; i < resource_count; ++i) {
        const ResourceDecl *r = &resources[i];
        if (r->events || r->family || r->pages) return false;
        unsigned operation = sample_source(r->source);
        if (!operation) return false;
        requests |= operation;
    }
    if (requests == (SAMPLE_NOTES | SAMPLE_NOTE | SAMPLE_RENAME)) {
        puts("#define EX_SAMPLE_NOTES 1");
        sample_json("sample_notes","notes");
        sample_json("sample_first","note-1");
        sample_json("sample_second","note-2");
    } else if (requests == (SAMPLE_PAGE | SAMPLE_SEARCH)) {
        puts("#define EX_SAMPLE_LIST 1");
        for (int i=1; i<=4; ++i) sample_json(format("sample_page%d",i),format("page-%d",i));
        sample_json("sample_search","search");
    } else if (requests == SAMPLE_PRODUCTS) {
        // The /items response in host/linux/trials/gtk/desktop_test.py, connected().
        puts("#define EX_SAMPLE_TABS 1");
    } else return false;
    puts("#define EX_SAMPLE_DATA 1");
    return true;
}

static void emit_schemas(void) {
    for (int i = 0; i < shape_count; ++i) {
        Shape *s = &shapes[i];
        printf("[[maybe_unused]] static const Schema shape%d[]={\n", i);
        for (int j = 0; j < s->count; ++j) {
            Type t = numeric_id(s->types[j]) ? NUMBER | (s->types[j]&OPTIONAL) : s->types[j];
            int base = t & ~(ARRAY | OPTIONAL);
            if (base==MATRIX || base==NUMBER_OPTIONS || base==NUMBERS || base==BOOLS) {
                printf("{\"%s\",%s,%d,%d,NULL},\n",s->fields[j],base==BOOLS?"J_BOOL":"J_NUMBER",
                       !!(t&OPTIONAL),s->editor[j] ? EDITOR_ROWS : base==MATRIX ? 2 : base==NUMBER_OPTIONS ? -1 : 1);
                continue;
            }
            const char *kind = numeric_id_list(base) ? "J_NUMBER" :
                               stored_text((Type)base) || text_list(base) ? "J_STRING" :
                               base == NUMBER ? "J_NUMBER" : base == BOOL ? "J_BOOL" : "J_OBJECT";
            printf("{\"%s\",%s,%d,%d,%s},\n", s->fields[j], kind, !!(t & OPTIONAL) || s->default_false[j],
                   text_list(base) || (t & ARRAY), base >= RECORD ? format("shape%d", base - RECORD) : "NULL");
        }
        puts("{0}};");
    }
}
static void emit_sources(void) {
    if (!resource_count) {
        if (surface_projections || worker_slots || worker_sends) emit_schemas();
        return;
    }
    bool remote=false;
    for(int i=0;i<resource_count;++i)
        if(resources[i].source->url_literal)remote=true;
    if (remote_mutations) {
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
    if (source_problems || remote_mutations) {
        puts("static const char *const request_names[]={");
        for (int i = 0; i < resource_count; ++i) printf("\"%s\",", resources[i].source->name);
        puts("};");
    }
    int headers=0;
    for (int i=0;i<resource_count;++i)
        if (resources[i].source->header_count>headers) headers=resources[i].source->header_count;
    if (headers) {
        printf("#define EX_HTTP_HEADERS %d\n",headers);
        printf("static const char *const request_headers[%d][%d][2]={\n",resource_count,headers);
        for (int i=0;i<resource_count;++i) {
            SourceDecl *s=resources[i].source;
            puts("{");
            for (int k=0;k<s->header_count;++k)
                printf("{%s,%s},\n",s->headers[k],s->templated ? "NULL" : s->values[k]);
            puts("},");
        }
        puts("};");
    }
    if (!linux_local_resource && emit_samples()) remote = false;
    puts(remote?"#define EX_HTTP_SOURCES 1":"#define EX_LOCAL_ONLY 1");
    printf("#define EX_SOURCES %d\nstatic Resource resources[EX_SOURCES];\nstatic int sequence;\n", resource_count);
    emit_pagination();
    emit_request_policy();
    emit_schemas();
    puts("static const Source sources[EX_SOURCES]={");
    for (int i = 0; i < resource_count; ++i) {
        SourceDecl *s = resources[i].source;
        Type base=numeric_id(s->result) ? NUMBER : s->result & ~(ARRAY|OPTIONAL);
        bool array=base==NUMBERS || id_list(base) || (s->result&ARRAY);
        if (id_list(base)) base=numeric_id_list(base) ? NUMBER : STRING;
        char *kind=stored_text(base) ? "J_STRING" : base==NUMBER || base==NUMBERS ? "J_NUMBER" : base==BOOL ? "J_BOOL" : "J_OBJECT";
        char *shape=base>=RECORD ? format("shape%d",base-RECORD) : "NULL";
        printf("{%s,%s,%d,%s,%d,%d},\n",s->pointer,shape,array,
               kind,!!(s->result&OPTIONAL),s->graphql!=NULL);
    }
    puts("};");
    for (int i=0;i<resource_count;++i) if (resources[i].family) {
        printf("static SourceFamily family%d;\n",i);
        i+=EX_ROWS-1;
    }
}
