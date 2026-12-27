// Ahead-of-time compiler for the C23 subset of Contract.
// See contract/syntax and docs/contract-grammar.md for the full language.
#include "exact.h"
#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CAP = 1024, MAX_LINES = 8192, MAX_NODES = 1800, MAX_DEPTH = 64, MAX_ARGS = 8 };
static const char *path;
static int line, indent;
static bool modern;
static char *p;
static int buffers, lists;
static char pool[8 << 20];
static size_t used;

[[noreturn]] static void fail(const char *fmt, ...) {
    fprintf(stderr, "%s:%d: ", path, line);
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
    exit(1);
}

static char *format(const char *fmt, ...) {
    char *s = pool + used;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(s, sizeof pool - used, fmt, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof pool - used) fail("compiler storage exhausted");
    used += n + 1;
    return s;
}

static bool eq(const char *s, const char *t) { return strcmp(s, t) == 0; }
static void space(void) {
    while (*p == ' ' || *p == '\t')
        ++p;
}
static bool end(void) {
    space();
    const char *tail=p;
    if (*tail == ':') {
        ++tail;
        while (*tail==' ' || *tail=='\t')++tail;
    }
    return !*tail || !strncmp(tail, "//", 2);
}
static bool alpha(char c) { return isalpha((unsigned char)c) || c == '_'; }
static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool part(const char *q) { return alpha(*q) || digit(*q) || (*q == '-' && alpha(q[1])); }
static bool take(const char *s) {
    space();
    size_t n = strlen(s);
    if (strncmp(p, s, n) || (alpha(*s) && part(p + n))) return false;
    p += n;
    return true;
}
static void need(const char *s) {
    if (!take(s)) fail("expected '%s' near %.40s", s, p);
}
static char *name(void) {
    space();
    if (!alpha(*p)) fail("expected a name near %.40s", p);
    char *start = p++;
    while (part(p))
        ++p;
    return format("%.*s", (int)(p - start), start);
}
static int integer(void) {
    space();
    if (!digit(*p)) fail("expected a nonnegative integer");
    int n = 0;
    while (digit(*p)) {
        int d = *p++ - '0';
        if (n > (INT_MAX - d) / 10) fail("number exceeds C23 subset range");
        n = n * 10 + d;
    }
    return n;
}
static char source[1 << 20];
static char *cursor, *limit;
static void next(void) {
    if (p && !end()) fail("unexpected syntax near %.40s", p);
    do {
        if (cursor >= limit) {
            indent = -1;
            p = limit;
            return;
        }
        if (++line > MAX_LINES) fail("too many lines");
        p = cursor;
        cursor += strlen(cursor) + 1;
        indent = 0;
        while (*p == ' ') {
            ++p;
            ++indent;
        }
        if (*p == '\t') fail("use spaces for indentation");
    } while (end());
}
static int block(int parent) {
    next();
    if (indent <= parent) fail("expected an indented block");
    return indent;
}

typedef enum { NUMBER, BOOL, STRING, LIST, ENTRY, TAB, STACK, TABS, POINTER, KEYBOARD, RANGE, WORDS, INDICES, CALLBACK, VISIT_IDS, NUMBERS,
               RECORD = 16, ARRAY = 256, OPTIONAL = 512 } Type;
typedef struct {
    Type type;
    char *code;
} Expr;
static const char *types[] = {"double", "int", "const char *", "const List *",
                              "const Visit *", "const NavStack *", "const NavStack *", "const NavStack *",
                              "const DeviceEvent *","const DeviceEvent *","double","const Words *","const Json *",NULL,"const NavStack *","Numbers"};
static const char *ctype_name(Type t) { return t >= RECORD ? "const Json *" : types[t]; }
static Type record_type(void);
static int number_limit;
static bool terminal_surface;
static Type type(void) {
    if (take("option")) {
        need("<");
        if (take("option")) fail("nested optional types are unsupported");
        Type v = type();
        need(">");
        return (Type)(OPTIONAL | v);
    }
    if (take("Id")) {
        need("<"); name(); need(",");
        if (!take("number")) need("string");
        need(">");
        return STRING;
    }
    if (take("action")) return CALLBACK;
    if(take("Entry")) {need("[");need("]");return STACK;}
    if (take("number")) {
        if (!take("[")) return NUMBER;
        int limit=*p==']' ? EX_ROWS : integer();
        if (limit<1 || limit>EX_ROWS) fail("unsupported number list capacity");
        if (limit>number_limit) number_limit=limit;
        need("]");
        return NUMBERS;
    }
    if (take("string")) {
        if (take("[")) {
            need("]");
            return LIST;
        }
        return STRING;
    }
    if (take("bool")) return BOOL;
    if (take("PointerEvent")) return POINTER;
    if (take("KeyboardEvent")) return KEYBOARD;
    Type t = record_type();
    if (take("[")) { need("]"); t = (Type)(ARRAY | t); }
    return t;
}
static char *as(Expr e, Type t) {
    if (e.type != t)
        fail("type mismatch (expected %s)", t == NUMBER ? "number"
                                            : t == BOOL ? "bool"
                                            : t == LIST ? "string[]"
                                                        : "string");
    return e.code;
}
typedef struct {
    char *name;
    Expr value;
    bool writable;
} Binding;
static Binding bindings[MAX_LINES];
static int bound, scope = -1;
static Binding *lookup(const char *id) {
    for (int i = bound - 1; i >= 0 && i >= scope; --i)
        if (eq(bindings[i].name, id)) return &bindings[i];
    return NULL;
}
static void bind(char *id, Expr value, bool writable) {
    if (bound == MAX_LINES) fail("too many names");
    if (lookup(id)) fail("duplicate name '%s'", id);
    bindings[bound++] = (Binding){id, value, writable};
}
static Binding *resolve(char *id);
static Expr expression(int prec);
static Expr atom(void);
static int depth;
static void enter(void) {
    if (++depth > MAX_DEPTH) fail("nesting too deep");
}

static char *buffer(void) {
    if (buffers >= 4096) fail("too many string operations");
    return format("buf[%d]", buffers++);
}

static int unicode_escape(unsigned char out[4]) {
    bool braces = *p == '{';
    if (braces) ++p;
    unsigned u = 0;
    int digits = 0;
    while (isxdigit((unsigned char)*p) && digits < (braces ? 6 : 4)) {
        u = u * 16 + (digit(*p) ? *p - '0' : tolower(*p) - 'a' + 10);
        ++p;
        ++digits;
    }
    if (!digits || (braces ? *p != '}' : digits != 4) || !u || u > 0x10ffff ||
        (u >= 0xd800 && u <= 0xdfff))
        fail("invalid or unsupported Unicode escape");
    if (braces) ++p;
    if (u < 128) {
        out[0] = u;
        return 1;
    }
    int n = u < 0x800 ? 2 : u < 0x10000 ? 3 : 4;
    for (int i = n - 1; i > 0; --i) {
        out[i] = 0x80 | (u & 63);
        u >>= 6;
    }
    out[0] = (n == 2 ? 0xc0 : n == 3 ? 0xe0 : 0xf0) | u;
    return n;
}

// Never emit user identifiers or unescaped bytes as C tokens.
static char *literal(char delimiter) {
    char str[4 * CAP + 2];
    int n = 0, bytes = 0;
    str[n++] = '"';
    while (*p && *p != delimiter && !(delimiter == '`' && !strncmp(p, "${", 2))) {
        unsigned char c = *p++;
        if (c == '\\') {
            if (!*p) fail("unfinished escape");
            c = *p++;
            if (c == 'u') {
                unsigned char seq[4];
                int len = unicode_escape(seq);
                if ((bytes += len) >= CAP) fail("string too long");
                for (int j = 0; j < len; ++j)
                    n += sprintf(str + n, "\\%03o", (unsigned)seq[j]);
                continue;
            }
            if (c == 'n')
                c = '\n';
            else if (c == 't')
                c = '\t';
            else if (!strchr("\\\"`$", c))
                fail("unsupported escape");
        }
        if (++bytes >= CAP) fail("string too long");
        n += sprintf(str + n, "\\%03o", (unsigned)c);
    }
    if (!*p) fail("unfinished string");
    str[n++] = '"';
    str[n] = 0;
    return format("%s", str);
}
static char *string(void) {
    need("\"");
    char *q = literal('"');
    ++p;
    return q;
}
static char *concat(char *a, char *b) { return format("join(%s,%s,%s)", buffer(), a, b); }
static Expr template_string(void) {
    char *s = literal('`');
    while (*p != '`') {
        need("${");
        Expr x = expression(0);
        need("}");
        if (x.type >= LIST) fail("cannot interpolate a collection or record");
        char *v = x.code;
        if (x.type == NUMBER) v = format("decimal(%s,%s)", buffer(), v);
        if (x.type == BOOL) v = format("(%s?\"true\":\"false\")", v);
        s = concat(s, v);
        char *tail = literal('`');
        if (!eq(tail, "\"\"")) s = concat(s, tail);
    }
    ++p;
    return (Expr){STRING, s};
}
typedef struct {
    char *name, *params[MAX_ARGS], *rhs, *locals[32];
    int local_count;
    Type types[MAX_ARGS], result;
    int count, line;
    bool active;
} Function;
static Function functions[256];
static int function_count;

#include "compile-sources.h"
#include "compile-platform.h"
#include "compile-forma.h"
#include "compile-animation.h"
static void function(void) {
    if (function_count == 256) fail("too many functions");
    Function *f = &functions[function_count];
    f->name = name();
    for (int i = 0; i < function_count; ++i)
        if (eq(f->name, functions[i].name)) fail("duplicate function");
    ++function_count;
    need("(");
    if (!take(")")) {
        do {
            if (f->count == MAX_ARGS) fail("too many parameters");
            f->params[f->count] = name();
            need(":");
            f->types[f->count++] = type();
        } while (take(","));
        need(")");
    }
    if (!take("->")) need(":");
    f->result = type();
    if (take(":")) {
        next();
        if (indent <= 0) fail("missing function body");
        while (take("let")) {
            if (f->local_count == 32) fail("too many local bindings");
            f->locals[f->local_count++] = p;
            p += strlen(p);
            next();
            if (indent <= 0) fail("expected final function expression");
        }
    } else need("=");
    f->line = line;
    f->rhs = p;
    p += strlen(p);
    next();
    // Indented expression continuations and the closing brace of a match.
    while (indent > 0 || (indent == 0 && *p == '}')) {
        if (strstr(p, "//")) fail("unsupported inline comment in multiline expression");
        f->rhs = format("%s %s", f->rhs, p);
        p += strlen(p);
        next();
    }
}

#include "compile-routes.h"
static void emit(char *);
static int loop_counter;
static Expr transform(Expr list,bool sort) {
    if (!(list.type&ARRAY)) fail("expected record array");
    int n=loop_counter++,saved=bound;
    need("(");char *item=name();need(",");char *index=name();need(")");need("=>");
    char *row=format("maprow%d",n);
    char *j=format("mapidx%d",n);
    bind(item,(Expr){list.type&~ARRAY,row},false);
    bind(index,(Expr){NUMBER,j},false);
    char *value=as(expression(0),sort?NUMBER:BOOL);
    bound=saved;
    need(")");
    char *input=format("input%d",n);
    char *output=format("output%d",n);
    emit(format("const Json *%s=%s;",input,list.code));
    if (sort) emit(format("static double %s[JSON_VALUES];",output));
    else emit(format("int %s=1;",output));
    emit(format("int %s=0;for(const Json *%s=%s?%s->first:NULL;%s;%s=%s->next,++%s){",
                j,row,input,input,row,row,row,j));
    if (sort) {
        if (array_sites>=64) fail("too many projections");
        emit(format("if (%s>=JSON_VALUES){overflow=1;break;}%s[%s]=%s;}",j,output,j,value));
        return (Expr){list.type,format("sorted_rows(&joins[%d],%s,%s)",array_sites++,input,output)};
    }
    emit(format("if (!(%s)){%s=0;break;}}",value,output));
    return (Expr){BOOL,output};
}
static Expr call(char *id) {
    if (eq(id,"sortBy")) {
        Expr list=expression(0);
        if (list.type&ARRAY) {
            need(",");
            return transform(list,true);
        }
        char *xs=as(list,NUMBERS);
        need(","); char *item=name();need("=>");need(item);need(")");
        return (Expr){NUMBERS,format("sort_numbers(%s)",xs)};
    }
    if (eq(id,"sum")) {
        Expr values=expression(0); need(")");
        as(values,NUMBER);
        return values;
    }
    if (eq(id,"formatId")) {
        char *v=as(expression(0),STRING);
        need(")");
        return (Expr){STRING,v};
    }
    if (eq(id,"searchParam")) {
        char *entry=as(expression(0),ENTRY);
        need(",");
        char *key=as(expression(0),STRING);
        need(")");
        return (Expr){STRING,format("nav_search(%s,%s,%s)",buffer(),entry,key)};
    }
    if (eq(id,"parseNumber")) {
        char *arg = as(expression(0), STRING);
        need(")");
        return (Expr){NUMBER | OPTIONAL,format("parse_numeric(%s)", arg)};
    }
    if (eq(id,"first")) {
        Expr list=expression(0);
        if(!(list.type&ARRAY) || (list.type&OPTIONAL)) fail("first expects a record array");
        need(")");
        return (Expr){(Type)((list.type&~ARRAY)|OPTIONAL),format("json_item(%s,0)",list.code)};
    }
    if(router && eq(id,"params")){
        need(router);need(",");char *route=as(expression(0),STRING);need(")");
        need(".");need("join");need("(");need("\"\"");need(")");
        return (Expr){STRING,format("nav_param(%s,nav_top(%s),%s,1)",buffer(),active_stack,route)};
    }
    if(router && eq(id,"path")) {
        char *route=as(expression(0),STRING);
        char *arg=take(",")?as(expression(0),STRING):"NULL";
        need(")");
        return (Expr){STRING,format("nav_path(%s,route_table,%s,%s)",buffer(),route,arg)};
    }
    if (eq(id,"performanceNow")) {
        need(")");
        return (Expr){NUMBER,"clock_ms"};
    }
    if (eq(id,"ceil") || eq(id,"floor") || eq(id,"range")) {
        char *n=as(expression(0),NUMBER);
        need(")");
        if (eq(id,"range")) return (Expr){RANGE,n};
        return (Expr){NUMBER,format("integral(%s,%d)",n,eq(id,"ceil"))};
    }
    if (eq(id, "round")) {
        char *n = as(expression(0), NUMBER);
        need(")");
        return (Expr){NUMBER, format("nearest(%s)", n)};
    }
    if(live_list && (eq(id,"failed") || eq(id,"current"))) {
        char *saved=p;
        char *target=name();
        for(int j=0;j<provider_count;++j) if(eq(provider_names[j],target) && (j==live_feed || j==live_window)){
            need(")");
            bool ok=eq(id,"current");
            return (Expr){BOOL,j==live_feed?(ok?"(channel.open && !channel.failed)":"channel.failed"):
                              (ok?"(!live_page.failed)":"live_page.failed")};
        }
        p=saved;
    }
    if(eq(id,"failure")) return failure_projection();
    if(eq(id,"failed") || eq(id,"pending")) {
        char *saved=p;
        char *target=name();
        for(int j=0;j<mutation_count;++j) if(eq(target,mutations[j].name)) {
            need(")");
            return (Expr){BOOL,format("model.replies[%d].%s",j,eq(id,"failed")?"failed":"pending")};
        }
        if(eq(id,"failed") && history_site>=0 && eq(target,provider_names[history_site])) {
            need(")");
            return (Expr){BOOL,"transcript.failed"};
        }
        if (eq(id,"failed")) for (int j=0; j<provider_count; ++j)
            if (failed_reads[j] && eq(provider_names[j],target)) {
                need(")");
                return (Expr){BOOL,failed_reads[j]};
            }
        if(eq(id,"pending")) for(int j=0;j<provider_count;++j)
            if(pending_reads[j] && eq(provider_names[j],target)) {
                need(")");
                return (Expr){BOOL,pending_reads[j]};
            }
        p=saved;
    }
    if (eq(id, "current") || eq(id, "failed") || eq(id,"pending")) return resource_status(id);
    if (router && (eq(id, "top") || eq(id, "depth") || eq(id, "stack") || eq(id, "fragment")))
        return route_call(id);
    if (eq(id, "min") || eq(id, "max")) {
        char *a = as(expression(0), NUMBER);
        need(",");
        char *b = as(expression(0), NUMBER);
        need(")");
        return (Expr){NUMBER, format("choose(%s,%s,%d)", a, b, eq(id, "min"))};
    }
    for(int k=0;k<shape_count;++k)
        if(eq(id,shapes[k].name)) return construct_record((Type)(RECORD+k));
    Function *f = NULL;
    for (int i = 0; i < function_count; ++i)
        if (eq(id, functions[i].name)) f = &functions[i];
    if (!f) fail("unknown function '%s'", id);
    if (f->active) fail("recursive call to '%s'", id);
    Expr args[MAX_ARGS];
    for (int i = 0; i < f->count; ++i) {
        if (i) need(",");
        args[i] = expression(0);
        as(args[i], f->types[i]);
    }
    need(")");
    // Expand a pure function with only its parameters in scope.
    char *saved_p = p;
    int saved_line = line, saved_scope = scope;
    scope = bound;
    for (int i = 0; i < f->count; ++i)
        bind(f->params[i], args[i], false);
    f->active = true;
    for (int j=0;j<f->local_count;++j) {
        p=f->locals[j];
        char *key=name();
        need("=");
        Expr value=expression(0);
        if (!end()) fail("unexpected binding suffix %.40s",p);
        bind(key,value,false);
    }
    p = f->rhs;
    line = f->line;
    Expr result = expression(0);
    if (!(f->result==LIST && result.type==WORDS)) as(result, f->result);
    if (!end()) fail("unexpected function body near %.40s", p);
    f->active = false;
    p = saved_p;
    line = saved_line;
    bound = scope;
    scope = saved_scope;
    return result;
}

static char *list_buffer(void) {
    if (lists >= 256) fail("too many list operations");
    return format("&lists[%d]", lists++);
}
static char *single_lists[256];
static int singleton_count;
static Expr primary(void) {
    if (take("match")) return match_option();
    if(take("none")) return (Expr){OPTIONAL,"NULL"};
    if(take("some")){
        need("(");Expr val=expression(0);need(")");
        if((val.type<RECORD && val.type!=STRING) || (val.type&OPTIONAL)) fail("expected a record option");
        return (Expr){val.type|OPTIONAL,val.code};
    }
    if (take("[")) {
        int n = 0;
        char *args = "";
        Type item=STRING;
        if (!take("]")) {
            do {
                if (++n > EX_ROWS) fail("too many list elements");
                Expr element=expression(0);
                if(n==1) item=element.type;
                if(item!=STRING && item!=NUMBER && (item<RECORD || item>=ARRAY)) fail("expected strings or records");
                args = format("%s%s,", args, as(element,item));
            } while (take(","));
            need("]");
        }
        if (item==NUMBER)
            return (Expr){NUMBERS,format("((Numbers){.count=%d,.items={%s}})",n,args)};
        if(item>=RECORD){
            if(builder_count==256) fail("too many literals");
            return (Expr){item|ARRAY,format("record_list(&objects[%d],(const Json *[]){%sNULL},%d)",builder_count++,args,n)};
        }
        char *list=format("literal_list(%s,(const char *[]){%s0})", list_buffer(), args);
        if (n==1) single_lists[singleton_count++]=list;
        return (Expr){LIST,list};
    }
    if (take("(")) {
        Expr x = expression(0);
        need(")");
        return x;
    }
    if (take("true")) return (Expr){BOOL, "1"};
    if (take("false")) return (Expr){BOOL, "0"};
    if (take("not") || take("!")) return (Expr){BOOL, format("(!%s)", as(atom(), BOOL))};
    if (take("-")) return (Expr){NUMBER, format("number(-(double)%s)", as(atom(), NUMBER))};
    if (take("`")) return template_string();
    if (*p == '"') return (Expr){STRING, string()};
    if (digit(*p)) {
        int n = integer();
        if (*p == '.' && digit(p[1])) {
            char *start = ++p;
            while (digit(*p)) ++p;
            return (Expr){NUMBER, format("%d.%.*s", n, (int)(p - start), start)};
        }
        return (Expr){NUMBER, format("%d", n)};
    }
    char *id = name();
    if (eq(id,"parseId")) {
        need("<"); name(); need(","); need("string"); need(">"); need("(");
        char *v=as(expression(0),STRING);
        need(")");
        return (Expr){STRING,v};
    }
    if (enum_decl.type && eq(id,enum_decl.name)) return make_variant();
    if (take("(")) return call(id);
    if (router && eq(id, router)) {
        need(".");
        if (take("tab")) return (Expr){STRING, "model.tabs[model.nav.selected].name"};
        need("tabs");
        return (Expr){TABS, "model.tabs"};
    }
    Binding *b = resolve(id);
    if (!b) fail("unknown name '%s'", id);
    return b->value;
}
static Expr atom(void) {
    enter();
    Expr x = primary();
    while (take(".")) {
        if (x.type & OPTIONAL) fail("unwrap this optional value before reading a member");
        if (x.type==POINTER || x.type==KEYBOARD) {
            char *field=name();
            if (x.type==POINTER && (eq(field,"offsetX") || eq(field,"offsetY")))
                x=(Expr){NUMBER,format("(%s)->%s",x.code,field)};
            else if (x.type==KEYBOARD && (eq(field,"shiftKey") || eq(field,"ctrlKey") ||
                                         eq(field,"altKey") || eq(field,"metaKey") || eq(field,"repeat")))
                x=(Expr){BOOL,format("(%s)->%s",x.code,field)};
            else fail("unsupported input field");
        } else if (x.type==RANGE) {
            need("map");
            need("(");
            char *param=name();
            need("=>");
            // A constant body repeats one computed value. The iterator
            // cannot capture an outer variable with the same name.
            if (lookup(param)) fail("shadowed range parameter");
            char *value=as(expression(0),STRING);
            need(")");
            need(".");
            need("join");
            need("(");
            char *separator=as(expression(0),STRING);
            need(")");
            x=(Expr){STRING,format("repeat_join(%s,%s,%s,%s)",buffer(),x.code,value,separator)};
        } else if (x.type==STRING && take("split")) {
            need("(");
            char *sep=as(expression(0),STRING);
            need(")");
            x=(Expr){WORDS,format("split_words(%s,%s,%s)",word_buffer(),x.code,sep)};
        } else if (x.type==STRING && take("toLowerCase")) {
            need("(");need(")");
            x.code=format("lower_text(%s,%s)",buffer(),x.code);
        } else if (x.type==NUMBERS) {
            if (take("includes")) {
                need("(");char *value=as(expression(0),NUMBER);need(")");
                x=(Expr){BOOL,format("has_number(%s,%s)",x.code,value)};
            } else if (chat_history && take("map")) {
                need("(");char *key=name();need("=>");need("messageAt");need("(");
                Expr source=expression(0);
                if (!(source.type&ARRAY)) fail("record list required");
                need(",");need(key);need("-");need("1");need(")");need(")");
                x=(Expr){source.type,format("select_messages(&selected[%d],%s,%s)",selections++,source.code,x.code)};
            } else if (take("concat")) {
                need("(");
                char *rhs=as(expression(0),NUMBERS);
                need(")");
                x.code=format("join_numbers(%s,%s)",x.code,rhs);
            } else if (take("slice")) {
                need("(");
                char *start=as(expression(0),NUMBER);
                need(",");
                char *end=as(expression(0),NUMBER);
                need(")");
                x.code=format("slice_numbers(%s,%s,%s)",x.code,start,end);
            } else if (take("filter")) {
                need("(");
                char *param=name();
                need("=>"); need(param); need("!=");
                char *value=as(expression(0),NUMBER);
                need(")");
                x.code=format("without_number(%s,%s)",x.code,value);
            } else {
                need("length");
                x=(Expr){NUMBER,format("(%s).count",x.code)};
            }
        } else if (x.type==WORDS) {
            x=word_method(x);
        } else if ((x.type & ARRAY) && take("every")) {
            need("(");
            x=transform(x,false);
        } else if ((x.type & ARRAY) && take("some")) {
            need("(");
            char *key=name(); need("=>");
            int saved=bound;
            bind(key,(Expr){x.type&~ARRAY,"row"},false);
            char *test=as(expression(0),BOOL);
            bound=saved;
            need(")");
            if (row_map_count==256) fail("too many maps");
            int n=row_map_count++;
            row_matches[n]=true;
            row_maps[n]=test;
            x=(Expr){BOOL,format("map_contains%d(%s,1)",n,x.code)};
        } else if ((x.type & ARRAY) && take("map")) {
            x=map_join(x);
        } else if (x.type==STRING && take("indexOf")) {
            need("("); char *term=as(expression(0),STRING); need(")");
            x=(Expr){NUMBER,format("text_index(%s,%s)",x.code,term)};
        } else if (x.type==LIST && take("at")) {
            need("(");char *index=as(expression(0),NUMBER);need(")");
            if (builder_count>=256) fail("too many list operations");
            x=(Expr){OPTIONAL|STRING,format("list_at(&objects[%d].root,%s,%s)",builder_count++,x.code,index)};
        } else if (x.type==LIST && take("indexOf")) {
            need("(");
            char *value=as(expression(0),STRING);
            need(")");
            x=(Expr){NUMBER,format("list_index(%s,%s)",x.code,value)};
        } else if (x.type==LIST && take("filter")) {
            need("(");
            char *v=name();
            need("=>"); need(v); need("!=");
            char *value=as(expression(0),STRING);
            need(")");
            x.code=format("except_value(%s,%s,%s)",list_buffer(),x.code,value);
        } else if (x.type==LIST && take("join")) {
            need("(");
            char *sep=as(expression(0),STRING);
            need(")");
            x=(Expr){STRING,format("join_strings(%s,%s,%s)",buffer(),x.code,sep)};
        } else if ((x.type & ARRAY) && take("slice")) {
            need("(");
            char *start=as(expression(0),NUMBER);
            char *end=take(",") ? as(expression(0),NUMBER) : "2147483647";
            need(")");
            if (array_sites>=64) fail("too many array expressions");
            x.code=format("slice_rows(&joins[%d],%s,%s,%s)",array_sites++,x.code,start,end);
        } else if ((x.type & ARRAY) && take("at")) {
            need("(");char *index=as(expression(0),NUMBER);need(")");
            x=(Expr){(x.type&~ARRAY)|OPTIONAL,format("json_at(%s,%s)",x.code,index)};
        } else if ((x.type & ARRAY) && take("concat")) {
            need("(");
            char *rhs=as(expression(0),x.type);
            need(")");
            if (array_sites>=64) fail("too many array expressions");
            x.code=format("join_rows(&joins[%d],%s,%s)",array_sites++,x.code,rhs);
        } else if ((x.type & ARRAY) && take("filter")) {
            x=filter_records(x);
        } else if (x.type & ARRAY) {
            need("length");
            x = (Expr){NUMBER, format("json_count(%s)", x.code)};
        } else if (x.type >= RECORD)
            x = record_member(x);
        else if (x.type == TAB || x.type == ENTRY)
            x = route_member(x);
        else if(x.type==VISIT_IDS && take("includes")) {
            need("(");
            char *visit=as(expression(0),NUMBER);
            need(")");
            x=(Expr){BOOL, format("nav_has_id(%s,%s)",x.code,visit)};
        }
        else if(x.type==STACK && take("slice"))
            x=stack_predecessor(x);
        else if (x.type == STACK && take("map"))
            x = stack_map(x);
        else if (take("length")) {
            x = (Expr){NUMBER, x.type == LIST || x.type == STACK ? format("(%s)->count", x.code)
                                              : format("units(%s)", as(x, STRING))};
        } else if (take("concat")) {
            need("(");
            char *rhs = as(expression(0), LIST);
            need(")");
            x.code = format("concat_list(%s,%s,%s)", list_buffer(), as(x, LIST), rhs);
        } else if (take("slice")) {
            need("(");
            char *a = as(expression(0), NUMBER);
            char *b = take(",") ? as(expression(0), NUMBER) : x.type==STRING ? "CAP" : "EX_ROWS";
            need(")");
            if(x.type==STRING) x.code=format("text_slice(%s,%s,%s,%s)",buffer(),x.code,a,b);
            else x.code = format("slice_list(%s,%s,%s,%s)", list_buffer(), as(x, LIST), a, b);
        } else if (take("toString")) {
            if (x.type >= LIST) fail("cannot convert a collection or record to a string");
            need("(");
            need(")");
            if (x.type == NUMBER) x.code = format("decimal(%s,%s)", buffer(), x.code);
            if (x.type == BOOL) x.code = format("(%s?\"true\":\"false\")", x.code);
            x.type = STRING;
        } else if (take("trim")) {
            need("(");
            need(")");
            x.code = format("trim(%s,%s)", buffer(), as(x, STRING));
        } else if (take("isEmpty")) {
            need("(");
            need(")");
            x = (Expr){BOOL, format("(!*%s)", as(x, STRING))};
        } else {
            char *method = name();
            int mode = eq(method, "includes")     ? 0
                       : eq(method, "startsWith") ? 1
                       : eq(method, "endsWith")   ? 2
                                                  : -1;
            if (mode == -1) fail("unsupported string method '%s'", method);
            need("(");
            // Host strings are validated UTF-8 with no embedded NULs.
            if (!mode && take("\"\\u{0}\"")) {
                need(")");
                as(x, STRING);
                x=(Expr){BOOL,"0"};
                continue;
            }
            char *needle = as(expression(0), STRING);
            need(")");
            x = (Expr){BOOL, format("search(%s,%s,%d)", as(x, STRING), needle, mode)};
        }
    }
    --depth;
    return x;
}
static Expr expression(int prec) {
    static const struct {
        char *token;
        int rank;
    } ops[] = {{"or", 1}, {"and", 2}, {"==", 3}, {"!=", 3}, {"<=", 4}, {">=", 4}, {"<", 4},
               {">", 4},  {"+", 5},   {"-", 5},  {"*", 6},  {"%", 6}, {"/",6}, {"&&",2}, {"||",1}, {NULL, 0}};
    enter();
    Expr x = atom();
    for (;;) {
        int i = 0;
        while (ops[i].token && !(ops[i].rank > prec && !end() && take(ops[i].token)))
            ++i;
        if (!ops[i].token) break;
        char *op = ops[i].token;
        int rank = ops[i].rank;
        Expr y = expression(rank);
        char *a = x.code, *b = as(y, x.type);
        if (x.type >= LIST) fail("unsupported collection or record operator");
        if (rank <= 2) {
            as(x, BOOL);
            x = (Expr){BOOL, format("(%s%s%s)", a, rank == 1 ? "||" : "&&", b)};
        } else if (rank == 3 && x.type == STRING) {
            x = (Expr){BOOL, format("(%sequal(%s,%s))", eq(op,"!=") ? "!" : "", a, b)};
        } else if (rank == 4 && x.type == STRING) {
            x = (Expr){BOOL, format("(compare(%s,%s)%s0)", a, b, op)};
        } else if (rank <= 4) {
            if (rank == 4) as(x, NUMBER);
            x = (Expr){BOOL, format("(%s%s%s)", a, op, b)};
        } else if (eq(op, "+") && x.type == STRING) {
            x.code = concat(a, b);
        } else {
            as(x, NUMBER);
            x.code = eq(op,"/") ? format("quotient(%s,%s)",a,b) : eq(op, "%") ? format("modulo(%s,%s)", a, b)
                                 : format("%s((double)%s%s%s)", (player || time_value || (clock_used && eq(op,"+") && eq(b,"clock_ms")))?"timestamp_value":"number",a,op,b);
        }
    }
    if (!prec && take("??")) {
        if (!(x.type&OPTIONAL)) fail("expected an optional value before ??");
        Type t=x.type&~OPTIONAL;
        Expr fallback=expression(0);
        x=(Expr){t,format("(%s?%s:%s)",x.code,project(t,x.code).code,as(fallback,t))};
    } else if (!prec && take("?")) {
        as(x, BOOL);
        Expr yes = expression(0);
        need(":");
        Expr no = expression(0);
        if (yes.type==LIST && no.type==WORDS)
            yes=(Expr){WORDS,format("words_from_list(%s,%s)",word_buffer(),yes.code)};
        if(no.type==OPTIONAL && yes.type==STRING)no=(Expr){STRING,"\"\""};
        if(no.type==OPTIONAL && (yes.type&OPTIONAL)) no.type=yes.type;
        if(yes.type==OPTIONAL && (no.type&OPTIONAL)) yes.type=no.type;
        x = (Expr){yes.type, format("(%s?%s:%s)", x.code, yes.code, as(no, yes.type))};
    }
    --depth;
    return x;
}

typedef struct {
    char *name, *params[MAX_ARGS];
    Type types[MAX_ARGS];
    int count;
} Action;
static Action actions[MAX_LINES];
static int action_count, first_action;
static Action *find_action(char *id) {
    for (int i = first_action; i < action_count; ++i)
        if (eq(actions[i].name, id)) return &actions[i];
    return NULL;
}
static int local;
static char *statement[MAX_LINES], *init[MAX_LINES], *derive[MAX_LINES], *field[MAX_LINES];
static int statements, states, derives;
static void emit(char *s) {
    if (statements == MAX_LINES) fail("too many statements");
    statement[statements++] = s;
}
static char *assign(char *lhs, Expr rhs) {
    if ((rhs.type & ARRAY) || (enum_decl.type && rhs.type==enum_decl.type))
        return format("%s=save_rows(%s_storage,%s,%s);",lhs,lhs+strlen("pending."),lhs,rhs.code);
    if (rhs.type == LIST) return format("%s=*(%s);", lhs, rhs.code);
    return rhs.type == STRING ? format("copy_text(%s,%s);", lhs, rhs.code)
                              : format("%s=%s;", lhs, rhs.code);
}
static bool targets;
static void collect_video_literal(void);
#include "compile-calls.h"
#include "compile-actions.h"

enum { PRESS, INPUT, CHANGE, RANGE_INPUT };
static char *handler(int event) {
    char *id = name();
    Action *a = find_action(id);
    if (!a) {
        Binding *callback=lookup(id);
        if(callback && callback->value.type==CALLBACK){
            if(!digit(*callback->value.code)){
                if(event!=PRESS) fail("expected a press handler");
                return callback->value.code;
            }
            a=&actions[atoi(callback->value.code)];
        }
    }
    if(!a && (modern || live_list) && event==PRESS) return forward(id,take("("));
    if (!a) fail("unknown action '%s'", id);
    int n = 0;
    char *args = "";
    if (take("(")) {
        if (!take(")")) {
            do {
                if (n == a->count) fail("too many arguments to '%s'", id);
                Expr arg = expression(0);
                args = format("%s%s%s", args, n ? "," : "", as(arg, a->types[n]));
                ++n;
            } while (take(","));
            need(")");
        }
    }
    if (event != PRESS) {
        if (n == a->count || a->types[n] != (event == RANGE_INPUT ? NUMBER : event == CHANGE ? BOOL : STRING))
            fail("expected %s event parameter in '%s'", event == CHANGE ? "bool" : "string", id);
        args = format("%s%s%s", args, n ? "," : "", event==RANGE_INPUT?"range_value(value)":event == CHANGE ? "!nodes[i].checked" : "value");
        ++n;
    }
    if (n != a->count) fail("wrong argument count for '%s'", id);
    return format("act%td(%s);", a - actions, args);
}

#include "compile-media.h"
#include "compile-view.h"

// Compile inline corpus steps only into the headless test binary.
static char *tests[MAX_LINES];
static int steps, cases;
static void test_cases(void) {
    while (indent == 0 && take("test")) {
        string();
        ++cases;
        tests[steps++] = "ex_init(); if (overflow) ++errors;";
        int level = block(0);
        while (indent == level) {
            char *step;
            if (take("tap")) {
                step = format("ex_press(find(%s));", string());
            } else if (take("type")) {
                char *i = format("find(%s)", string());
                step = format("ex_input(%s,%s);", i, string());
            } else {
                need("expect");
                char *check;
                if (take("state"))
                    check = as(expression(0), BOOL);
                else if (take("tree")) {
                    bool has = take("has");
                    if (!has) need("missing");
                    check = format("(%sex_visible(find(%s)))", has ? "" : "!", string());
                } else {
                    need("text");
                    char *i = format("find(%s)", string());
                    need("==");
                    check = format("(ex_visible(%s)&&equal(ex_text(%s),%s))", i, i, string());
                }
                step = format("if (!(%s)) { fprintf(stderr,\"failed at line %d\\n\"); ++errors; }",
                              check, line);
            }
            tests[steps++] = step;
            next();
        }
    }
}
// Parse each derive on its first read, then emit it before its consumers.
// The saved cursor lets the expression parser report the defining line.
typedef struct {
    char *id, *rhs;
    int line;
    bool active;
} Derive;
static Derive decls[MAX_LINES];
static int declared;
static Expr derived_values[MAX_LINES];
static Binding *resolve(char *id) {
    Binding *b = lookup(id);
    if (b || scope >= 0) return b;
    for (int i = 0; i < declared; ++i) {
        Derive *d = &decls[i];
        if (!eq(d->id, id)) continue;
        if (d->active) fail("cycle through derive '%s'", id);
        d->active = true;
        int saved_line = line;
        char *saved_p = p;
        p = d->rhs;
        line = d->line;
        Expr e = expression(0);
        if (!end()) fail("unexpected syntax near %.40s", p);
        char *key = format("d%d", derives);
        derived_values[derives] = (Expr){e.type, key};
        derive[derives++] = format("%s=%s;", key, e.code);
        bind(id, (Expr){e.type, key}, false);
        p = saved_p;
        line = saved_line;
        return lookup(id);
    }
    return NULL;
}
#include "compile-imports.h"
static void parse(void) {
    next();
    if (indent != 0) fail("expected component");
    while (!indent && take("use")) module_import();
    if (take("routes")) parse_routes();
    while (indent == 0) {
        if (take("font")) font_decl();
        else if (!router && take("routes")) parse_routes();
        else if (take("theme")) {
            int level=block(0);
            while(indent==level){
                if(token_count==TOKENS)fail("too many tokens");
                Paint *t=&tokens[token_count++];
                t->key=design_name();
                need("=");
                t->light=t->dark=string();
                next();
            }
        } else if (take("style")) style_decl();
        else if (take("keyframes")) keyframes_decl();
        else if (take("shape")) shape_decl(false);
        else if (take("type")) shape_decl(true);
        else if (take("enum")) variant_decl();
        else if (take("source")) source_decl();
        else if (take("fn")) function();
        else break;
    }
    index_components();
    need("component");
    tour_used=eq(name(),"TypeTour");
    space();
    modern=*p==':';
    int level = block(0);
    while (indent == level) {
        if (take("mutation")) {
            mutation_decl();
            continue;
        }
        if (take("resource")) {
            int old_providers=provider_count, old_resources=resource_count;
            if (!modern) for (int j=0;j<declared;++j) resolve(decls[j].id);
            resource_decl();
            if (provider_count>old_providers) after_derive[old_providers]=derives;
            else if (resource_count>old_resources) resources[resource_count-1].after = derives;
            continue;
        }
        if (take("derive")) {
            char *id = name();
            if (lookup(id)) fail("duplicate name '%s'", id);
            for (int j = 0; j < declared; ++j)
                if (eq(decls[j].id, id)) fail("duplicate name '%s'", id);
            need("=");
            space();
            if (*p && p[strlen(p)-1]=='{') {
                char *body=p;
                int start=line;
                do {
                    p+=strlen(p);next();
                    if(indent<level) fail("unclosed match");
                    body=format("%s %s",body,p);
                } while (*p!='}');
                decls[declared++]=(Derive){id,body,start,false};
            } else if(eq(p,"[")) {
                char *begin=p;
                int start=line;
                do {
                    p+=strlen(p);next();
                    if(indent<level) fail("unclosed list literal");
                    char *stop=strstr(p,"//");
                    if(stop && !strchr(p,'"')) *stop=0;
                }while(*p!=']');
                char *end=p+strlen(p);
                for(char *q=begin;q<end;++q) if(!*q) *q=' ';
                decls[declared++] = (Derive){id,begin,start,false};
            } else decls[declared++] = (Derive){id, p, line, false};
            p += strlen(p);
            next();
            continue;
        }
        if (take("state")) {
            state_decl();
            continue;
        }
        if (declared>derives)
            for (int j = 0; j < declared; ++j)
                resolve(decls[j].id);
        if (take("provide")) { provide(level); continue; }
        if (take("view")) {
            resolve_provided();
            view(-1, block(level), "1");
            if (scheme_used) {
                Node *root=&nodes[0];
                if (root->style_count==64) fail("too many styles");
                root->styles[root->style_count].key="color-scheme";
                root->styles[root->style_count++].value="model.scheme";
            }
            while (!indent && take("component")) {
                skip_line();
                while (indent > 0)
                    skip_line();
            }
            test_cases();
            if (indent != -1) fail("unexpected content after view");
            return;
        }
        if (take("tool")) {
            tool_decl();
            continue;
        }
        if (take("task")) {
            task_decl(level);
            continue;
        }
        if (take("action")) {
            action(level);
            continue;
        }
        fail("unsupported component member near %.40s",p);
    }
    fail("expected view");
}

static char *text_or_empty(char *s) { return s ? s : "\"\""; }
static void generate(void) {
    if(modern) puts("#define EX_MODERN 1");
    if (local_chat) puts("#define EX_LOCAL_CHAT 1");
    if (chat_history) puts("#define EX_CHAT_HISTORY 1");
    if (player) puts("#define EX_PLAYER 1");
    if (remote_section) puts("#define EX_SDUI 1");
    if (terminal_surface) puts("#define EX_TERMINAL 1");
    if (enum_decl.type && eq(enum_decl.name,"Draft")) puts("#define EX_NOTES 1");
    if (input_shape) puts("#define EX_VIEWER 1");
    if (browser_module) puts("#define EX_WEBVIEW 1");
    if (check_page) puts("#define EX_CHECK_PAGE 1");
    if (article_pane) puts("#define EX_ARTICLE 1");
    if(frame_module) puts("#define EX_FRAME 1");
    if(crop_type) puts("#define EX_BADGE 1");
    if(stock_type) puts("#define EX_STOCK 1");
    if(history_site>=0) puts("#define EX_HISTORY 1");
    if (!live_list && (live_fields[0] || live_fields[1] || live_fields[2])) fail("unsupported persistence");
    if(reflow_used)puts("#define EX_REFLOW 1");
    if(canvas_used)puts("#define EX_CANVAS 1");
    if (meter_used) puts("#define EX_METER 1");
    if(album_used)puts("#define EX_SHARED 1");
    live_config();
    puts("#ifndef EX_CONFIG");
    if (show_modal) presentation=true;
    if (presentation) puts("#define EX_PRESENTATION 1");
    if (effects_used) puts("#define EX_EFFECTS 1");
    if (selections) printf("static MessageSelection selected[%d];\n",selections);
    if (word_count) printf("static Words words[%d];\n",word_count);
    emit_pages();
    emit_assets();
    emit_faces();
    if (task_count) printf("#define EX_TIMERS %d\n",task_count);
    emit_frames();
    emit_design();
    emit_routes();
    emit_sources();
    emit_providers();
    emit_services();
    emit_map_config();
    printf("static Node nodes[%d];\n", count);
    if (template_count) {
        printf("#define EX_LISTS %d\nstatic RecordWindow windows[EX_LISTS];\n",template_count);
        printf("static const int template_end[%d]={\n",count);
        for(int i=0;i<count;++i) if(templates[i].sequence) printf("[%d]=%d,\n",i,templates[i].end);
        puts("};");
    }
    if (lists) printf("static List lists[%d];\n", lists);
    if (buffers) printf("static char buf[%d][CAP];\n", buffers);
    puts("#ifdef EX_TEST\n#include <stdio.h>\n#endif");
    if (array_sites) printf("static ArrayJoin joins[%d];\n",array_sites);
    for(int i=0; i<states; ++i)
        if(!strncmp(field[i],"const Json *",12)) printf("static Document s%d_storage[2];\n",i);
    puts("static struct Model { unsigned char reserved;");
    if (terminal_surface) puts("unsigned newest;");
    if (mutation_count) printf("Result replies[%d];\n",mutation_count);
    if (task_count) puts("Timer timers[EX_TIMERS];");
    if (targets) puts("#define EX_TARGETS 1\nconst char *screen_request,*focus_request;");
    if (focus_used) puts("int focus;");
    if(service_count) puts("ServiceCall calls[EX_SERVICES];");
    if (storm_used) puts("Storm storm;");
    if (activities_used) puts("ActivityStore activities;");
    if (clock_used) puts("double epoch;");
    if (fence_import) puts("FenceStore fences;");
    if (fence_import && mutation_count) puts("#define EX_FENCE_REPLY 1");
    if (scheme_used) puts("char scheme[CAP];");
    if (stream_count) puts("Feed feeds[EX_STREAMS];");
    if (viewport_used) puts("Viewport viewport;");
    if (geo_used) puts("GeoData geo;");
    if (listen_used) puts("EchoData listener;");
    if (presentation) puts("int dialog,prevented;");
    if (effects_used) puts("EffectQueue effects;");
    if(canvas_used)puts("Capture capture;");
    if (meter_used) puts("float zoom;");
    if(live_list || service_count) puts("int completed;");
    if (axis_count) puts("const char *modes[EX_AXES];");
    if (resource_count) puts("int refresh[EX_SOURCES];");
    if (remote_mutations) puts("char urls[EX_SOURCES][CAP], bodies[EX_SOURCES][4*CAP];");
    if (router) printf("Navigation nav; NavStack tabs[%d];\n", tab_count);
    for (int i = 0; i < states; ++i)
        puts(field[i]);
    puts("} model, pending, previous;");
    if (player) {
        puts("static int queue_changed(const struct Model *next) {");
        const char *keys[]={"orderVersion","position","moving","mode","stopAtEnd","notice","expanded",NULL};
        for(int j=0;keys[j];++j) {
            Binding *b=lookup(keys[j]);
            if (!b || !b->writable) fail("missing playback state %s",keys[j]);
            const char *v=b->value.code;
            if (b->value.type==STRING) printf("if(!equal(%s,next->%s))return 1;\n",v,v+6);
            else printf("if(%s!=next->%s)return 1;\n",v,v+6);
        }
        puts("return 0;}");
    }
    for (int i = 0; i < derives; ++i) {
        Expr e = derived_values[i];
        printf("static %s %s;\n", ctype_name(e.type), e.code);
    }
    emit_maps();
    emit_filters();
    puts("static void initial(void) {");
    if(album_used)puts("album_init();");
    if (meter_used) puts("model.zoom=1;");
    init_services();
    if (storm_used) puts("storm_init();");
    if (viewport_used) puts("model.viewport=(Viewport){390,844,0,0};");
    if (geo_used) puts("geo_init(&model.geo);");
    if (resource_count)
        puts("for(int i=0;i<EX_SOURCES;++i) { resources[i].url[0]=0; resources[i].token=0;"
             "resources[i].value=NULL; resources[i].failed=0; }");
    if (router) puts("nav_initial(route_table,&model.nav,model.tabs);");
    for (int i = 0; i < states; ++i)
        puts(init[i]);
    puts("}");
    if (local_chat) {
        Action *opened=find_action("opened"), *append=find_action("append");
        Binding *streamed=lookup("streamed"), *gate=lookup("receiving"), *finished=lookup("finished");
        if (!opened || !append || !streamed || !gate || !finished) fail("missing streaming handlers");
        int slot=resource_index("response");
        printf("#define CHAT_SLOT %d\n#define CHAT_STREAMED %s\n#define CHAT_RECEIVING %s\n"
               "#define CHAT_FINISHED %s\n#define chat_open act%td\n#define chat_append act%td\n",
               slot,streamed->value.code,gate->value.code,finished->value.code,opened-actions,append-actions);
    }
    emit_calls();
    for (int i = 0; i < statements; ++i)
        puts(statement[i]);
    if (presentation) {
        puts("static void dialog_listener(int i,int cancel) { (void)cancel;switch(i){");
        for(int i=0;i<count;++i)
            if(nodes[i].on_cancel || nodes[i].on_close)
                printf("case %d:if(cancel){%s}else{%s}break;\n",i,nodes[i].on_cancel ? nodes[i].on_cancel : "",
                       nodes[i].on_close ? nodes[i].on_close : "");
        puts("}}");
    }
    emit_store_bindings();
    emit_media_events();
    emit_gestures();
    emit_releases();
    emit_tools();
    emit_component_events();
    if(fence_import) {
        puts("static void crossing(int inside,const Json *event){(void)event;if(inside){");
        if(fence_enter) puts(fence_enter);
        puts("}else{");
        if(fence_leave) puts(fence_leave);
        puts("}}");
    }
    emit_timer_actions();
    if (template_count) puts("static void render_rows(int first,int last);");
    puts("static void render(void) {");
    for (int j=0; j<service_count; ++j) {
        if (!services[j].when) continue;
        printf("if ((%s) && !model.calls[%d].started) service_start(&model.calls[%d],%s);\n",
            services[j].when,j,j,services[j].args);
    }

    int next_provider=0;
    for (int i=0;i<=derives;++i) {
        for (int j=0; j<resource_count; ++j)
            if (resources[j].after==i) puts(resources[j].prepare);
        while(next_provider<provider_count && after_derive[next_provider]==i) {
            printf("provider%d=%s;\n",next_provider,provider_reads[next_provider]);
            ++next_provider;
        }
        if(i<derives) puts(derive[i]);
    }
    if (remote_section)
        printf("if(%s) demo_section=%s;\n",remote_active,remote_section);
    emit_timer_conditions();
    if(live_list) printf("store_state(%s,%s,%s);\n",live_fields[0],live_fields[1],live_fields[2]);
    if (template_count && resource_count)
        puts("if(!overflow) for(int i=0;i<EX_SOURCES;++i) { source_publish(&resources[i],&sequence);"
             "model.refresh[i]=0; }");
    if(template_count) {
        if (resource_count && !modern) fail("unsupported mixed projection with list templates");
        printf("render_rows(0,%d);\n}\nstatic void render_rows(int first,int last) {\n",count);
    }
    Repeat loop={0};
    for (int i = 0; i < count; ++i) {
        if (template_count && !loop.rows) printf("if (first<=%d && %d<last) {\n",i,i);
        if (repeats[i].rows) {
            loop=repeats[i];
            if(nodes[i].limit_check) printf("if(json_count(%s)>%d) overflow=1;\n",nodes[i].limit_check,loop.rows);
            puts("{ Node *tree=nodes;");
            if(groups[i]) {
                RowGroup *g=groups[i];
                printf("struct Props{%s};static struct Props props[%d];\n",g->fields,g->argc);
                for(int j=0;j<g->argc;++j) printf("props[%d]=(struct Props){%s};\n",j,g->values[j]);
            }
            if (loop.buffers) puts("char (*strings)[CAP]=buf;");
            printf("for(int row=0;row<%d;++row) { Node *nodes=tree+row*%d;\n",loop.rows,loop.size);
            if (loop.buffers) printf("char (*buf)[CAP]=strings+row*%d;\n",loop.buffers);
        }
        Node n = nodes[i];
        printf(
            "nodes[%d]=(Node){.parent=%d,.kind=%d,.padding=%d,.gap=%d,.flex=%d,.heading=%d,.id=%s};\n",
            i, n.parent, n.kind, n.padding, n.gap, n.flex, n.heading, text_or_empty(n.id));
        if (n.inset) printf("nodes[%d].inset=1;\n",i);
        if (n.row_key) printf("nodes[%d].row_key=%s;\n",i,n.row_key);
        if (n.release_mask) printf("nodes[%d].release_mask=%d;\n",i,n.release_mask);
        if (n.mask) printf("nodes[%d].mask=%d;\n",i,n.mask);
        if (n.svg) printf("nodes[%d].svg=1;\n",i);
        if (n.call && n.event==PRESS) printf("nodes[%d].pressable=1;\n",i);
        if (n.asset)
            printf("nodes[%d].asset=image%d;nodes[%d].asset_size=sizeof image%d;\n",i,n.asset,i,n.asset);
        if (loop.rows && n.parent>=loop.first)
            printf("nodes[%d].parent+=row*%d;\n",i,loop.size);
        if (n.style_count) {
            if (loop.rows)
                printf("static Style table%d[%d][%d];Style *styles%d=table%d[row];\n",i,loop.rows,n.style_count,i,i);
            else printf("static Style styles%d[%d];\n", i, n.style_count);
            printf("nodes[%d].styles=styles%d;nodes[%d].style_count=%d;\n", i, i, i, n.style_count);
            for (int j = 0; j < n.style_count; ++j)
                printf("styles%d[%d]=(Style){\"%s\",%s};\n", i, j, n.styles[j].key, n.styles[j].value);
        }
        if (n.layer) printf("nodes[%d].layer=%s;\n",i,n.layer);
        if (n.full_width) printf("nodes[%d].full_width=1;\n", i);
        if (n.rich) printf("nodes[%d].rich=1;\n", i);
        if (n.list_rows) printf("nodes[%d].list_rows=1;\n", i);
        if (n.tabular) printf("nodes[%d].tabular=1;\n", i);
        if (n.font) printf("nodes[%d].font=%s;\n", i, n.font);
        if (n.color) printf("nodes[%d].color=%s;\n", i, n.color);
        printf("nodes[%d].padding_x=%d;\n", i, n.padding_x ? n.padding_x - 1 : n.padding);
        if (n.absolute) printf("nodes[%d].absolute=1;\n", i);
        if (n.relative) printf("nodes[%d].relative=1;\n", i);
        if (n.controls) printf("nodes[%d].controls=%s;\n", i, n.controls);
        if (n.nav_key) printf("nodes[%d].nav_key=%s;\n", i, n.nav_key);
        if (n.nav_back) printf("nodes[%d].nav_back=%s;\n", i, n.nav_back);
        if (n.selected) printf("nodes[%d].selected=%s;\n", i, n.selected);
        if (n.height) printf("nodes[%d].height=%d;\n", i, n.height);
        if (n.full_height) printf("nodes[%d].full_height=1;\n", i);
        if (n.min_zero) printf("nodes[%d].min_zero=%d;\n", i, n.min_zero);
        if (n.font_size) printf("nodes[%d].font_size=%d;\n", i, n.font_size);
        if (n.margin_top) printf("nodes[%d].margin_top=%d;\n", i, n.margin_top);
        if (n.tag) printf("nodes[%d].tag=\"%s\";\n", i, n.tag);
        if (n.dom_id) printf("nodes[%d].dom_id=%s;\n", i, n.dom_id);
        if (n.option) printf("nodes[%d].option=%s;\n", i, n.option);
        printf("nodes[%d].top=%d;\n", i, n.top ? n.top - 1 : n.padding);
        const char *dimension_keys[]={"width","height","font_size","padding","gap"};
        for(int d=0;d<5;++d)
            if (n.dimensions[d]) printf("nodes[%d].%s=pixel_size(%s);\n",i,dimension_keys[d],n.dimensions[d]);
        if (n.dimensions[3]) {
            printf("nodes[%d].padding_x=nodes[%d].padding;\n",i,i);
            if(!n.top) printf("nodes[%d].top=nodes[%d].padding;\n",i,i);
        }
        if (n.dimensions[5]) printf("nodes[%d].top=pixel_size(%s);\n",i,n.dimensions[5]);
        if (n.commit) printf("nodes[%d].commit=1;\n", i);
        if (n.start) printf("nodes[%d].start=1;\n", i);
        if (n.toggle) printf("nodes[%d].toggle=1;\n", i);
        if (n.radio) printf("nodes[%d].radio=1;\n", i);
        if (n.role) printf("nodes[%d].role=%s;\n", i, n.role);
        if (n.name) printf("nodes[%d].name=%s;\n", i, n.name);
        if (n.icon) printf("nodes[%d].icon=%s;\n", i, n.icon);
        if (n.width) printf("nodes[%d].width=%d;\n", i, n.width);
        if (n.button_style) printf("nodes[%d].button_style=%s;\n", i, n.button_style);
        if (n.label_id) printf("nodes[%d].label_id=%s;\n", i, n.label_id);
        printf("if (%s && %s) {\n", n.parent < 0 ? "1" :
               format("%s[%d].visible", loop.rows && n.parent<loop.first ? "tree" : "nodes", n.parent),
               n.visible);
        printf("nodes[%d].visible=1;\n", i);
        if (n.tag && eq(n.tag,"video")) {
            printf("nodes[%d].text=%s;\n",i,n.text);
            attach_video_assets(i);
        } else if (n.tag && eq(n.tag,"image") && !n.asset) {
            printf("nodes[%d].text=%s;\n",i,n.text);
            attach_image_assets(i);
        } else if (n.text) printf("nodes[%d].text=%s;\n", i, n.text);
        if (n.label) printf("nodes[%d].label=%s;\n", i, n.label);
        if (n.placeholder) printf("nodes[%d].placeholder=%s;\n", i, n.placeholder);
        if (n.disabled) printf("nodes[%d].disabled=%s;\n", i, n.disabled);
        if (n.pressed) printf("nodes[%d].pressed=1+!!(%s);\n", i, n.pressed);
        if (n.checked) printf("nodes[%d].checked=%s;\n", i, n.checked);
        puts("}");
        if(n.state_end) {
            printf("if(!nodes[%d].visible) {\n",i);
            for(int state=n.state_first;state<n.state_end;++state) puts(init[state]);
            puts("}");
        }
        Template t=templates[i];
        if(t.sequence)
            printf("reset_window(&windows[%d],%d,%d,nodes[%d].visible?%s:NULL);\n",t.slot,i,t.period,i,t.sequence);
        if (loop.rows && i==loop.first+loop.size-1) {
            puts("}}");
            i+=(loop.rows-1)*loop.size;
            loop=(Repeat){0};
        }
        if(template_count && !loop.rows) puts("}");
    }
    if (presentation) puts("project_layers(nodes,sizeof nodes/sizeof nodes[0],&model.dialog);");
    if (resource_count && !template_count)
        puts("if(!overflow) for(int i=0;i<EX_SOURCES;++i) { source_publish(&resources[i],&sequence);"
             "model.refresh[i]=0; }");
    puts("}");
    puts("static int dispatch(int i,const char *value) {\n(void)value;");
    emit_repeat_calls();
    puts("switch(i) {");
    if (router) {
        printf("case -1: %s return 1;\n", back_call ? back_call :
               "nav_apply(route_table,&pending.nav,pending.tabs,NAV_BACK,\"\");");
        if (navigate_call) printf("case -2: %s return 1;\n", navigate_call);
        else puts("case -2: return nav_apply(route_table,&pending.nav,pending.tabs,NAV_GO,value);");
    }
    for (int i = 0; i < count; ++i) {
        if (repeats[i].rows) {
            i+=repeats[i].size*repeats[i].rows-1;
            continue;
        }
        if (nodes[i].call) printf("case %d: %s return 1;\n", i, nodes[i].call);
    }
    puts("default: return 0;\n}\n}");
    puts("#ifdef EX_TEST\nint find(const char *id);\nint ex_tests(void) {\nint errors=0;");
    for (int i = 0; i < steps; ++i)
        puts(tests[i]);
    printf("printf(\"%d tests, %%d failures\\n\",errors);\n", cases);
    puts("return errors;\n}\n#endif\n#endif");
}

#include "compile-arguments.h"
int main(int argc, char **argv) {
    if (argc != 2) {
        fputs("usage: contract app.contract > app.h\n", stderr);
        return 2;
    }
    path = argv[1];
    read_design();
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return 1;
    }
    size_t n = fread(source, 1, sizeof source, f);
    if (ferror(f) || n == sizeof source || memchr(source, 0, n)) fail("invalid or oversized source");
    fclose(f);
    // Split once. Replaying a for body must see the same line boundaries.
    view_arguments(source,n);
    limit = source + n;
    for (char *q = source; q < limit; ++q) {
        if (*q == '\r' && q[1] == '\n')
            *q = ' ';
        else if (*q == '\r' || *q == '\n')
            *q = 0;
    }
    cursor = source;
    if (!strncmp(cursor, "\xef\xbb\xbf", 3)) cursor += 3;
    parse();
    generate();
    return fflush(stdout) || ferror(stdout) ? 1 : 0;
}
