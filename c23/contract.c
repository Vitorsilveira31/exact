// Ahead-of-time compiler for the C23 subset of Contract.
// See contract/syntax and docs/contract-grammar.md for the full language.
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "exact.h"
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CAP = 1024, MAX_LINES = 8192, MAX_NODES = 8192, MAX_DEPTH = 64, MAX_ARGS = 8 };
static const char *path, *target, *property_path;
static int line, indent;
static bool modern, shop_app, duo, web_target, performance_used;
static bool native_model_target, native_input_events, check_only;
static void view_arguments(char *,size_t);
static void split_lines(char *,char *);
static char *p;
static int buffers, lists;
static char pool[16 << 20];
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
// Scan the same decimal forms as Contract. Restricting the token before
// strtod preserves a following member access and excludes C literal syntax.
// Emit non-integers and large values as exact binary64 hexadecimal literals.
static char *number_literal(void) {
    const char *start = p;
    if (*p == '0' && digit(p[1])) fail("leading zero in numeric literal");
    while (digit(*p)) ++p;
    const char *whole = p;
    if (*p == '.' && digit(p[1])) {
        ++p;
        while (digit(*p)) ++p;
    }
    if (*p == 'e' || *p == 'E') {
        ++p;
        if (*p == '+' || *p == '-') ++p;
        if (!digit(*p)) fail("expected an exponent");
        while (digit(*p)) ++p;
    }
    char *text = format("%.*s", (int)(p - start), start);
    if (p == whole && p - start <= 9) return text;
    char *end;
    double value = strtod(text, &end);
    if (*end || !(value <= DBL_MAX)) fail("invalid or oversized numeric literal");
    return format("%a", value);
}
// Integer minor units allow up to 20 places. Measurements and styled
// decimal/percent values accept up to 100.
static int decimal_places(int maximum) {
    space();
    if (!digit(*p)) fail("expected decimal places as a number literal");
    double value = strtod(number_literal(), NULL);
    if (value > maximum || (int)value != value) fail("expected 0 to %d decimal places",maximum);
    return (int)value;
}
static char source[1 << 20];
static size_t read_contract(char *text) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(1);
    }
    size_t n = fread(text, 1, sizeof source, f);
    if (ferror(f) || n == sizeof source || memchr(text, 0, n)) fail("invalid or oversized source");
    fclose(f);
    return n;
}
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

typedef enum {
    NUMBER, BOOL, STRING, LIST, ENTRY, TAB, STACK, TABS, POINTER, KEYBOARD, RANGE,
    WORDS, INDICES, CALLBACK, VISIT_IDS, NUMBERS, BOOLS, MOUSE, VOCAB,
    ID_BASE=128, ID_LIST=2048, RECORD=2*ID_LIST, ARRAY=2*RECORD, OPTIONAL=2*ARRAY,
    OPEN_VALUE=2*OPTIONAL, OPEN_OPTION=OPEN_VALUE | OPTIONAL,
    MATRIX=2*OPEN_VALUE, TEXT_ROWS, NUMBER_CUBE, NUMBER_OPTIONS
} Type;
typedef struct {
    Type type;
    char *code;
} Expr;
static const char *types[] = {"double", "int", "const char *", "const List *",
                              "const Visit *", "const NavStack *", "const NavStack *", "const NavStack *",
                              "const DeviceEvent *", "const DeviceEvent *", "double", "const Words *",
                              "const Json *", NULL, "const NavStack *", "Numbers", "Numbers", "const DeviceEvent *"};
static bool vocabulary(Type t) { return t >= VOCAB && t < ID_BASE; }
static bool string_type(Type t) { return t == STRING || vocabulary(t); }
static int number_limit, declared_limit;
#include "compile-ids.h"
static const char *ctype_name(Type t) {
    return t>=RECORD ? "const Json *" : types[stored_text(t) ? STRING : id_list(t) ? LIST : t];
}
static Type inline_vocabulary(void);
static bool accepts_literal(Type, Expr);
static Type record_type(void);
static bool open_number_list;
static bool declared_flags;
static bool terminal_surface, entry_shape, sheet_app, caltrain;
static char *string(void);
static Type type(void) {
    declared_limit = 0;
    declared_flags = false;
    if (caltrain && take("enum")) {
        need("<"); do {string();}while(take(",")); need(">"); return STRING;
    }
    if (take("enum")) return inline_vocabulary();
    if (take("option")) {
        need("<");
        if (take("option")) fail("nested optional types are unsupported");
        Type v = type();
        need(">");
        if (v==NUMBER && take("[]")) return NUMBER_OPTIONS;
        return (Type)(OPTIONAL | v);
    }
    if (take("Id")) return read_text_type(read_id());
    if (take("action")) return CALLBACK;
    if(!entry_shape && take("Entry")) {need("[");need("]");return STACK;}
    if (take("number")) {
        if (!take("[")) return NUMBER;
        open_number_list=*p==']';
        int limit=open_number_list ? EX_ROWS : integer();
        if (limit<1 || limit>(web_target ? 2048 : 1024)) fail("unsupported number list capacity");
        declared_limit=limit;
        declared_flags=false;
        if (limit>number_limit) number_limit=limit;
        need("]");
        return take("[]") ? MATRIX : NUMBERS;
    }
    if (take("string")) return read_text_type(STRING);
    if (take("bool")) {
        if (take("[")) {
            declared_limit=*p==']' ? EX_ROWS : integer();
            if (declared_limit<1 || declared_limit>EX_ROWS) fail("unsupported boolean list capacity");
            declared_flags=true;
            need("]");
            return NUMBERS;
        }
        return BOOL;
    }
    if (shop_app && take("ScrollEvent"))return POINTER;
    if (!web_target && take("PointerEvent")) return POINTER;
    if (take("MouseEvent")) return MOUSE;
    if (take("KeyboardEvent")) return KEYBOARD;
    Type t = record_type();
    if (take("[")) {
        if (vocabulary(t)) fail("unsupported list of string enums");
        declared_limit = digit(*p) ? integer() : -1;
        if (!declared_limit) fail("expected a positive record list capacity");
        need("]"); t = (Type)(ARRAY | t);
    }
    return t;
}
static Expr project(Type, char *);
static void constrain_option(Expr value, Type type);
static char *as(Expr e, Type t) {
    if ((t & OPTIONAL) && e.type == OPTIONAL && eq(e.code, "NULL")) return e.code;
    if (id_value(t) || id_value(e.type)) {
        if (empty_for(e,t)) return e.code;
        check_id(e.type,t);
        return e.code;
    }
    if (t == STRING && vocabulary(e.type)) return e.code;
    if (vocabulary(t) && accepts_literal(t, e)) return e.code;
    if (e.type != t)
        fail("type mismatch (expected %s)", t == NUMBER ? "number"
                                            : t == BOOL ? "bool"
                                            : t == LIST ? "string[]"
                                                        : "string");
    return e.code;
}
// Convert a range where the receiving parameter requires a concrete list.
// Keep the code at its use site so hidden branches remain lazy.
static bool lazy_ranges, length_expression, optional_style;
static Expr typed_argument(Expr e, Type t) {
    if (e.type == RANGE && t == NUMBERS) {
        lazy_ranges = true;
        return (Expr){NUMBERS, format("number_range(%s)", e.code)};
    }
    if (e.type == OPEN_VALUE || e.type == OPEN_OPTION) {
        if ((e.type == OPEN_OPTION) != !!(t & OPTIONAL)) fail("expected matching optionality");
        constrain_option(e, t | OPTIONAL);
        return project(t, e.code);
    }
    as(e, t);
    if (vocabulary(t) || id_value(t) || (t & OPTIONAL)) e.type = t;
    return e;
}
typedef struct {
    char *name;
    Expr value;
    bool writable;
    int number_extent;
} Binding;
// A mapped range may feed more than one filter or conditional derive.
// Carry its largest literal input through those reads, independently of
// the runtime length of the result and of unrelated small list bindings.
static int number_extent;
static void note_number_extent(int n) {
    if (n>number_extent && n<=1024) number_extent=n;
}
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
    bindings[bound++] = (Binding){id, value, writable, 0};
}
static Binding *resolve(char *id);
static Expr expression(int prec);
static Expr atom(void);
static int depth;
static void enter(void) {
    if (++depth > MAX_DEPTH) fail("nesting too deep");
}

static char *buffer(void) {
    if (buffers >= (duo?16384:4096)) fail("too many string operations");
    return format("buf[%d]", buffers++);
}

static int unicode_escape(unsigned char out[4],bool allow_zero) {
    bool braces = *p == '{';
    if (braces) ++p;
    unsigned u = 0;
    int digits = 0;
    while (isxdigit((unsigned char)*p) && digits < (braces ? 6 : 4)) {
        u = u * 16 + (digit(*p) ? *p - '0' : tolower(*p) - 'a' + 10);
        ++p;
        ++digits;
    }
    if (!digits || (braces ? *p != '}' : digits != 4) || (!u && !allow_zero) || u > 0x10ffff ||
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
static bool large_literal;
static char *literal_bytes(char delimiter,bool allow_zero,int limit,char *str) {
    int n = 0, bytes = 0;
    str[n++] = '"';
    while (*p && *p != delimiter && !(delimiter == '`' && !strncmp(p, "${", 2))) {
        unsigned char c = *p++;
        if (c == '\\') {
            if (!*p) fail("unfinished escape");
            c = *p++;
            if (c == 'u') {
                unsigned char seq[4];
                int len = unicode_escape(seq,allow_zero);
                if ((bytes += len) >= limit) fail("string too long");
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
        if (++bytes >= limit) fail("string too long");
        n += sprintf(str + n, "\\%03o", (unsigned)c);
    }
    if (!*p) fail("unfinished string");
    str[n++] = '"';
    str[n] = 0;
    if (limit==CAP && !allow_zero && bytes>=CAP/2) large_literal=true;
    return format("%s", str);
}
static char *read_literal(char delimiter,bool allow_zero) {
    char str[4 * CAP + 2];
    return literal_bytes(delimiter,allow_zero,CAP,str);
}
static char *literal(char delimiter) { return read_literal(delimiter,false); }
static char *string(void) {
    need("\"");
    char *q = literal('"');
    ++p;
    return q;
}
static char *concat(char *a, char *b) { return format("join(%s,%s,%s)", buffer(), a, b); }
#include "compile-template.h"
#include "compile-symbols.h"
typedef struct {
    const char *owner;
    char *name, *params[MAX_ARGS], *rhs, *locals[32];
    int local_count;
    Type types[MAX_ARGS], result;
    int count, line;
    bool active, emitted;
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
    f->owner = path;
    f->name = name();
    check_local(f->name);
    for (int i = 0; i < function_count; ++i)
        if (functions[i].owner == path && eq(f->name, functions[i].name)) fail("duplicate function");
    ++function_count;
    need("(");
    if (!take(")")) {
        do {
            if (f->count == MAX_ARGS) fail("too many parameters");
            f->params[f->count] = name();
            need(":");
            f->types[f->count++] = function_type();
        } while (take(","));
        need(")");
    }
    if (!take("->")) need(":");
    f->result = function_type();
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
#include "compile-languages.h"
#include "compile-disabled-look.h"
static void check_action_read(const Binding *b);
#include "compile-list-state.h"
#include "compile-functions.h"
static char *list_buffer(void) {
    if (lists >= 256) fail("too many list operations");
    return format("&lists[%d]", lists++);
}
static Expr nested_literal(Expr *items,int n,Type item) {
    Type type=item==LIST ? TEXT_ROWS : item==NUMBERS ? MATRIX :
              item==MATRIX ? NUMBER_CUBE : NUMBER_OPTIONS;
    char *args="";
    for (int i=0;i<n;++i) {
        Expr e=items[i];
        char *entry;
        if (type==NUMBER_OPTIONS) entry=format("nested_object(NULL,%s)",as(e,OPTIONAL|NUMBER));
        else if (empty_literal(e)) entry="(Json){.kind=J_ARRAY}";
        else if (e.type!=item) fail("incompatible nested list elements");
        else entry=item==MATRIX ? format("nested_object(NULL,%s)",e.code) : row_field(e);
        args=format("%s%s,",args,entry);
    }
    if (builder_count>=256) fail("too many array literals");
    return (Expr){type,format("nested_rows(&objects[%d],(Json[]){%s},%d)",builder_count++,args,n)};
}
static int literal_rows[ARRAY], max_literal_rows;
static Expr primary(void) {
    if (take("match")) return match_expression();
    if(take("none")) return (Expr){OPTIONAL,"NULL"};
    if(take("some")){
        need("(");Expr val=expression(0);need(")");
        if(duo && val.type==NUMBER){
            if(builder_count==256)fail("too many optional values");
            return (Expr){OPTIONAL|NUMBER,format("duo_number(&objects[%d].root,%s)",builder_count++,val.code)};
        }
        if (val.type & OPTIONAL) fail("nested optional values are unsupported");
        if (caltrain && val.type == STRING) {
            if (builder_count == 256) fail("too many options");
            val.code = format("train_option(&objects[%d].root,%s)", builder_count++, val.code);
        } else if (text_list(val.type)) {
            bool empty=empty_literal(val);
            char *field=row_field(val);
            val.code=format("((objects[%d].root=%s),&objects[%d].root)",builder_count-1,field,builder_count-1);
            if (empty) track_list(val,NULL,0,true);
        } else if (val.type < RECORD) {
            if (builder_count == 256) fail("too many options");
            const char *tag = stored_text(val.type) ? "J_STRING,.text" :
                              val.type == NUMBER ? "J_NUMBER,.number" :
                              val.type == BOOL ? "J_BOOL,.number" : NULL;
            if (!tag) fail("expected a scalar or record option");
            int site = builder_count++;
            val.code = format("(objects[%d].root=(Json){.kind=%s=%s},&objects[%d].root)",
                              site, tag, val.code, site);
        }
        return (Expr){val.type|OPTIONAL,val.code};
    }
    if (take("[")) {
        int n = 0;
        char *args = "";
        Type item=STRING;
        Expr items[256];
        if (end()) next();
        while (!take("]")) {
            if (n==256) fail("too many list elements");
            Expr element=expression(0);
            items[n++]=element;
            if (n==1 || !empty_literal(element)) item=joined_id(element.type,item);
            bool more=take(",");
            if (end()) next();
            if (!more) {
                need("]");
                break;
            }
        }
        if (n>EX_ROWS && (item<RECORD || item>=ARRAY)) fail("too many list elements");
        if (nested_row(item) || item==MATRIX || item==(NUMBER|OPTIONAL))
            return nested_literal(items,n,item);
        if (item>STRING && !id_type(item) && (item<RECORD || item>=ARRAY)) fail("expected scalar values or records");
        // Append in place. Rebuilding every prefix exhausts the compiler
        // pool on long record literals with more than a few fields.
        if (n) args=pool+used;
        for (int i=0;i<n;++i) {
            if (i) --used; // overwrite the previous terminator
            format("%s,",as(items[i],item));
        }
        if (item == NUMBER || item == BOOL)
            return (Expr){item == BOOL ? BOOLS : NUMBERS, format("((Numbers){.count=%d,.items={%s}})",n,args)};
        if(item>=RECORD){
            if (n>EX_ROWS) {
                if (n>max_literal_rows) max_literal_rows=n;
                if (n>literal_rows[item]) literal_rows[item]=n;
                int slot=numeric_count;
                add_numeric_helper(format("static Json literal%d[%d];",slot,n+1));
                return (Expr){item|ARRAY,format("record_cells(literal%d,literal%d+1,(const Json *[]){%sNULL},%d)",
                                               slot,slot,args,n)};
            }
            if(builder_count==256) fail("too many literals");
            return (Expr){item|ARRAY,format("record_list(&objects[%d],(const Json *[]){%sNULL},%d)",builder_count++,args,n)};
        }
        char *list=format("literal_list(%s,(const char *[]){%s0})", list_buffer(), args);
        if (n>0) {
            if (singleton_count==256) fail("too many list literals");
            literal_lengths[singleton_count]=n;
            single_lists[singleton_count++]=list;
        }
        Expr result={text_list_of(item),list};
        if (!n) track_list(result,NULL,0,true);
        return result;
    }
    if (take("(")) {
        Expr x = expression(0);
        need(")");
        return x;
    }
    if (take("true")) return (Expr){BOOL, "1"};
    if (take("false")) return (Expr){BOOL, "0"};
    if (take("not") || take("!")) return (Expr){BOOL, format("(!%s)", as(atom(), BOOL))};
    if (take("-")) return (Expr){NUMBER, format("(-(double)%s)", as(atom(), NUMBER))};
    if (take("`")) return template_string();
    if (*p == '"') {
        char *value=string();
        if (reading_image) image_symbol(value);
        return (Expr){STRING,value};
    }
    if (digit(*p)) return (Expr){NUMBER, number_literal()};
    char *id = name();
    if (eq(id,"parseId")) return parse_id();
    Type tagged = enum_type(id);
    if (tagged) return make_variant(tagged);
    if (take("(")) {
        // Status projections consume their resource's name directly.
        if (record_look && (eq(id,"failed") || eq(id,"pending") || eq(id,"current") || eq(id,"failure"))) {
            char *saved = p;
            read_look(lookup(name()));
            p = saved;
        }
        return call(id);
    }
    if (router && eq(id, router)) {
        need(".");
        if (take("tab")) return (Expr){STRING, "model.tabs[model.nav.selected].name"};
        need("tabs");
        return (Expr){TABS, "model.tabs"};
    }
    Binding *b = resolve(id);
    if (origin.name) origin_read(id,b);
    if (!b && eq(id,"Array")) return scalar_length();
    if (!b) fail("unknown name '%s'", id);
    check_action_read(b);
    read_look(b);
    note_number_extent(b->number_extent);
    return captured_value(numeric_map, b);
}
static Expr atom(void) {
    enter();
    Expr x = primary();
    for (;;) {
        if ((x.type & OPTIONAL) && take("?.")) {
            Type base = (Type)(x.type & ~OPTIONAL);
            if (base < RECORD || base >= ARRAY) fail("optional member requires a record");
            Shape *s = &shapes[base - RECORD];
            char *key = name();
            int j = 0;
            while (j < s->count && !eq(key, s->fields[j])) ++j;
            if (j == s->count) fail("unknown member %s.%s", s->name, key);
            x = (Expr){s->types[j] | OPTIONAL, format("json_member(%s,\"%s\")", x.code, key)};
            if (numeric_id(x.type)) x.code=optional_id(x.code);
            continue;
        }
        // Keyed visit filters bind against each live entry in the view.
        if (x.type==STACK && !strncmp(p,".filter",7)) break;
        if (!take(".")) break;
        if (id_type(x.type)) fail("type-id-op: format the ID before using string methods");
        if (vocabulary(x.type)) x.type = STRING;
        if (x.type & OPTIONAL) {
            bool some=take("isSome");
            if (!some && !take("isNone")) fail("unwrap this optional value before reading a member");
            need("(");need(")");
            x=(Expr){BOOL,format("(%s%sNULL)",x.code,some?"!=":"==")};
            continue;
        }
        if (x.type == RANGE) {
            if (take("length")) {
                x=(Expr){NUMBER,format("range_count(%s)",x.code)};
                continue;
            }
            if (component_derive && take("filter")) {
                x=project_items(x,true);
                continue;
            }
            if (take("map")) {
                x = map_numbers(x);
                continue;
            }
            x = (Expr){NUMBERS, format("number_range(%s)", x.code)};
        }
        if (scalar_method(&x)) continue;
        if ((matrix_type(x.type) || x.type==NUMBER_CUBE || x.type==NUMBER_OPTIONS) && take("length")) {
            x=(Expr){NUMBER,format("json_count(%s)",x.code)};
        } else if (matrix_type(x.type) && take("map")) {
            x=project_items(x,false);
        } else if (matrix_type(x.type) && take("concat")) {
            need("("); char *rhs=as(expression(0),x.type); need(")");
            if (array_sites>=64) fail("too many array expressions");
            x.code=format("join_rows(&joins[%d],%s,%s)",array_sites++,x.code,rhs);
        } else if (x.type==NUMBER_CUBE && take("flat")) {
            need("(");need(")");
            if (array_sites>=64) fail("too many array expressions");
            x=(Expr){MATRIX,format("flat_rows(&joins[%d],%s)",array_sites++,x.code)};
        } else if (x.type==TEXT_ROWS && take("flat")) {
            need("(");need(")");
            x=(Expr){LIST,format("flat_text(%s,%s)",list_buffer(),x.code)};
        } else if ((text_list(x.type) || x.type==NUMBERS) && take("flat")) {
            if (id_list(x.type)) fail("type-argument: flat expects nested lists");
            need("(");need(")");
        } else if (x.type==MATRIX && take("flat")) {
            need("(");need(")");
            x=(Expr){NUMBERS,format("flat_numbers(%s)",x.code)};
        } else if (x.type==POINTER || x.type==KEYBOARD || x.type==MOUSE) {
            char *field=name();
            if ((x.type==POINTER && (eq(field,"offsetX") || eq(field,"offsetY"))) ||
                (x.type==MOUSE && eq(field,"detail")))
                x=(Expr){NUMBER,format("(%s)->%s",x.code,field)};
            else if (x.type!=POINTER && (eq(field,"shiftKey") || eq(field,"ctrlKey") ||
                     eq(field,"altKey") || eq(field,"metaKey") || (x.type==KEYBOARD && eq(field,"repeat"))))
                x=(Expr){BOOL,format("(%s)->%s",x.code,field)};
            else fail("unsupported input field");
        } else if (x.type == NUMBERS && !chat_history && take("map")) {
            x = map_numbers(x);
        } else if (x.type == STRING && take("replaceAll")) {
            need("(");
            char *pattern = as(expression(0), STRING);
            need(",");
            char *replacement = as(expression(0), STRING);
            need(")");
            x.code = format("replace_text(%s,%s,%s,%s)", buffer(), x.code, pattern, replacement);
        } else if (x.type==STRING && take("split")) {
            need("(");
            char *sep=as(expression(0),STRING);
            need(")");
            x=(Expr){WORDS,format("split_words(%s,%s,%s)",word_buffer(),x.code,sep)};
        } else if (x.type==STRING && take("normalize")) {
            x.code=normalize_method(x.code);
        } else if (x.type==STRING && take("toUpperCase")) {
            need("(");need(")");
            x.code=format("upper_text(%s,%s)",buffer(),x.code);
        } else if (x.type==STRING && take("toLowerCase")) {
            need("(");need(")");
            x.code=format("lower_text(%s,%s)",buffer(),x.code);
        } else if (x.type == NUMBERS || x.type == BOOLS) {
            Type item = x.type == BOOLS ? BOOL : NUMBER;
            bool includes = take("includes");
            if (includes || take("indexOf")) {
                need("(");
                char *value = as(expression(0), item);
                need(")");
                bool direct=includes && numeric_map && x.code==numeric_map->first_capture &&
                            value==numeric_map->item && item==NUMBER;
                char *index = format("number_index(%s,%s,%d)", x.code, value, includes);
                x = includes ? (Expr){BOOL, format("(%s>=0)", index)} : (Expr){NUMBER, index};
                if (direct) numeric_map->direct_lookup=x.code;
            } else if (take("at")) {
                need("(");char *index=as(expression(0),NUMBER);need(")");
                if (builder_count==256) fail("too many array projections");
                x = (Expr){OPTIONAL | item, format("number_at(&objects[%d].root,%s,%s,%d)",
                                                  builder_count++, x.code, index, item == BOOL)};
            } else if (take("join")) {
                need("(");
                char *sep = as(expression(0), STRING);
                need(")");
                x = (Expr){STRING, format("numeric_join(%s,%s,%s,%d)", buffer(), x.code, sep, item == BOOL)};
            } else if (take("isEmpty")) {
                need("(");need(")");
                x=(Expr){BOOL,format("((%s).count==0)",x.code)};
            } else if (chat_history && item == NUMBER && take("map")) {
                need("(");char *key=name();need("=>");need("messageAt");need("(");
                Expr source=expression(0);
                if (!(source.type&ARRAY)) fail("record list required");
                need(",");need(key);need("-");need("1");need(")");need(")");
                x=(Expr){source.type,format("select_messages(&selected[%d],%s,%s)",selections++,source.code,x.code)};
            } else if (take("concat")) {
                need("(");
                char *rhs=as(expression(0),x.type);
                need(")");
                x.code=format("join_numbers(%s,%s)",x.code,rhs);
            } else if (take("slice")) {
                need("(");
                char *start=as(expression(0),NUMBER);
                char *end = take(",") ? as(expression(0),NUMBER) : "2147483647";
                need(")");
                x.code=format("slice_numbers(%s,%s,%s)",x.code,start,end);
            } else if (take("filter")) {
                x=project_items(x,true);
            } else {
                need("length");
                x=(Expr){NUMBER,numeric_length(x)};
            }
        } else if (sheet_app && (x.type==WORDS || (x.type&ARRAY)) && take("every")) {
            x=sequence_op(x,false,true);
        } else if (sheet_app && (x.type==WORDS || (x.type&ARRAY)) && take("some")) {
            x=sequence_op(x,false,false);
        } else if (sheet_app && x.type==LIST && take("map")) {
            x=sequence_op(x,true,false);
        } else if (text_list(x.type) && take("map")) {
            x=project_items(x,false);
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
            if(sheet_app && strstr(p,"=> filledAt("))x=sequence_op(x,true,false);
            else if (sheet_app || chat_history || files_app || player) x=map_join(x);
            else x=project_items(x,false);
        } else if (x.type==STRING && take("indexOf")) {
            need("("); char *term=as(expression(0),STRING); need(")");
            x=(Expr){NUMBER,format("text_index(%s,%s)",x.code,term)};
        } else if (text_list(x.type) && take("at")) {
            need("(");char *index=as(expression(0),NUMBER);need(")");
            if (builder_count>=256) fail("too many list operations");
            x=(Expr){OPTIONAL|list_item(x.type),format("list_at(&objects[%d].root,%s,%s)",builder_count++,x.code,index)};
        } else if (text_list(x.type) && take("isEmpty")) {
            need("(");need(")");
            x=(Expr){BOOL,format("((%s)->count==0)",x.code)};
        } else if (text_list(x.type) && take("includes")) {
            need("(");char *value=lookup_item(expression(0),list_item(x.type));need(")");
            x=(Expr){BOOL,format("(list_index(%s,%s)>=0)",x.code,value)};
        } else if (text_list(x.type) && take("indexOf")) {
            need("(");
            char *value=lookup_item(expression(0),list_item(x.type));
            need(")");
            x=(Expr){NUMBER,format("list_index(%s,%s)",x.code,value)};
        } else if (text_list(x.type) && take("filter")) {
            x=project_items(x,true);
        } else if (text_list(x.type) && take("join")) {
            if (id_list(x.type)) fail("type-argument: map formatId over IDs before joining");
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
            x=(Expr){(x.type&~ARRAY)|OPTIONAL,format("json_at(%s,list_position(%s))",x.code,index)};
        } else if ((x.type & ARRAY) && take("concat")) {
            need("(");
            char *rhs=as(expression(0),x.type);
            need(")");
            if (array_sites>=64) fail("too many array expressions");
            x.code=format("join_rows(&joins[%d],%s,%s)",array_sites++,x.code,rhs);
        } else if ((x.type & ARRAY) && take("find")) {
            x=filter_records(x);
            if (!take("?.")) {
                x=(Expr){(x.type&~ARRAY)|OPTIONAL,format("json_item(%s,0)",x.code)};
                continue;
            }
            char *key=name();
            Shape *s=&shapes[(x.type&~ARRAY)-RECORD];
            int j=0;
            while(j<s->count && !eq(key,s->fields[j]))++j;
            if (j==s->count)fail("unknown field");
            x=(Expr){s->types[j]|OPTIONAL,format("json_member(json_item(%s,0),\"%s\")",x.code,key)};
        } else if ((x.type & ARRAY) && take("filter")) {
            x=scope>=0 && !modern && !album_used ? project_items(x,true) : filter_records(x);
        } else if ((x.type&ARRAY) && take("isEmpty")) {
            need("(");need(")");x=(Expr){BOOL,format("(json_count(%s)==0)",x.code)};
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
            x = (Expr){NUMBER, text_list(x.type) || x.type == STACK ? format("(%s)->count", x.code)
                                              : format("units(%s)", as(x, STRING))};
        } else if (take("concat")) {
            need("(");
            Expr rhs=expression(0);
            need(")");
            if (!text_list(x.type)) fail("concat expects a list");
            x=concat_text_lists(x,rhs);
        } else if (take("slice")) {
            need("(");
            char *a = as(expression(0), NUMBER);
            char *b = take(",") ? as(expression(0), NUMBER) : x.type==STRING ? "CAP" : "EX_ROWS";
            need(")");
            if(x.type==STRING) x.code=format("text_slice(%s,%s,%s,%s)",buffer(),x.code,a,b);
            else if (text_list(x.type)) {
                bool open=open_list(x);
                x.code=format("slice_list(%s,%s,%s,%s)",list_buffer(),x.code,a,b);
                if (open) track_list(x,NULL,0,true);
            } else fail("slice expects text or a list");
        } else if (take("toFixed")) {
            need("(");
            int places = decimal_places(100);
            need(")");
            x = (Expr){STRING, format("decimal_fixed(%s,%s,%d,false)", buffer(), as(x, NUMBER), places)};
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
static bool test_asserts, in_assert;
static Expr parse_expression(int prec, const char *slot, bool *patch);
static Expr expression(int prec) {
    return parse_expression(prec, NULL, NULL);
}
static Expr parse_expression(int prec, const char *slot, bool *patch) {
    static const struct {
        char *token;
        int rank;
    } ops[] = {{"or", 1}, {"and", 2}, {"==", 3}, {"!=", 3}, {"<=", 4}, {">=", 4}, {"<", 4},
               {">", 4},  {"+", 5},   {"-", 5},  {"*", 6},  {"%", 6}, {"/",6}, {"&&",2}, {"||",1}, {NULL, 0}};
    enter();
    Expr x = atom();
    if (take("with")) {
        if (x.type<RECORD || x.type>=ARRAY) fail("with requires a record");
        Shape *shape=&shapes[x.type-RECORD];
        bool changed[MAX_FIELDS]={0};
        need("{");
        char *entries="";
        int count=0;
        do {
            char *key=name();
            int j=0;
            while(j<shape->count && !eq(shape->fields[j],key))++j;
            if(j==shape->count || changed[j])fail("invalid update %s",key);
            changed[j]=true; ++count;
            need(":");entries=format("%s%s",entries,field_init(key,shape->types[j]));
        }while(take(","));
        need("}");
        if (shape->count>24 || builder_count==256)fail("record too large");
        // A self-update writes just the listed fields. The expressions for
        // the fields still read the state at the start of the action.
        if (slot && eq(slot, x.code)) {
            *patch = true;
            x.code = format("pending.%s", slot + strlen("model."));
        }
        x.code=format("update_record(&objects[%d],%s,(Json[]){%s{0}},%d)",builder_count++,x.code,entries,count);
    }
    for (;;) {
        int i = 0;
        // Vendor properties can follow an expression on the same line.
        // Treat the leading dash as subtraction only outside a property.
        space();
        if (in_assert && !strncmp(p,"===",3)) break;
        if (!strncmp(p,"-exact-",7) && p[7+strspn(p+7,"abcdefghijklmnopqrstuvwxyz-")]=='=') break;
        while (ops[i].token && !(ops[i].rank > prec && !end() && take(ops[i].token)))
            ++i;
        if (!ops[i].token) break;
        char *op = ops[i].token;
        int rank = ops[i].rank;
        if (rank == 3 && x.type == RANGE)
            x = (Expr){NUMBERS, format("number_range(%s)", x.code)};
        Expr y;
        char *rhs = p;
        if (rank == 3 && (x.type == NUMBERS || x.type == BOOLS) && take("[") && take("]") && *p != '.')
            y = (Expr){x.type, "((Numbers){0})"};
        else {
            p = rhs;
            y = expression(rank);
            if (rank == 3 && y.type == RANGE)
                y = (Expr){NUMBERS, format("number_range(%s)", y.code)};
        }
        if (x.type == OPEN_VALUE && y.type != OPEN_VALUE) x = typed_argument(x, y.type);
        if (y.type == OPEN_VALUE && x.type != OPEN_VALUE) y = typed_argument(y, x.type);
        if (vocabulary(x.type)) x.type = STRING;
        // NUMBER has value zero, so the type of some(1) alone cannot
        // distinguish it from untyped none. Infer only the literal's type.
        if (rank == 3 && (x.type & OPTIONAL) && (y.type & OPTIONAL)) {
            if (x.type == OPEN_OPTION && y.type != OPEN_OPTION && !eq(y.code,"NULL")) {
                constrain_option(x, y.type);
                x.type = y.type;
            }
            if (y.type == OPEN_OPTION && x.type != OPEN_OPTION && !eq(x.code,"NULL")) {
                constrain_option(y, x.type);
                y.type = x.type;
            }
            if (eq(x.code, "NULL")) x.type = y.type;
            if (eq(y.code, "NULL")) y.type = x.type;
        }
        if (rank==3) {
            x=typed_empty(x,y.type);
            y=typed_empty(y,x.type);
        }
        if (id_value(x.type) || id_value(y.type))
            id_operands(&x,&y,rank==3);
        char *a = x.code, *b = as(y, x.type);
        if (rank==3 && x.type==LIST) {
            x=(Expr){BOOL,format("(%sstrings_equal(%s,%s))",eq(op,"!=") ? "!" : "",a,b)};
            continue;
        }
        if (rank == 3 && (x.type == NUMBERS || x.type == BOOLS)) {
            x = (Expr){BOOL, format("(%snumbers_equal(%s,%s))", eq(op, "!=") ? "!" : "", a, b)};
            continue;
        }
        // Records, tagged values, arrays of records and options all use
        // the same Json representation. Compare their contents recursively.
        if (rank == 3 && x.type >= RECORD) {
            x = (Expr){BOOL, format("(%sjson_equal(%s,%s))", eq(op, "!=") ? "!" : "", a, b)};
            continue;
        }
        if (x.type >= LIST) fail("unsupported collection or record operator");
        if (rank <= 2) {
            as(x, BOOL);
            x = (Expr){BOOL, format("(%s%s%s)", a, rank == 1 ? "||" : "&&", b)};
        } else if (rank == 3 && x.type == STRING) {
            if (a[0]=='"' && b[0]=='"') x=(Expr){BOOL,eq(a,b)==eq(op,"==")?"1":"0"};
            else x = (Expr){BOOL, format("(%sequal(%s,%s))", eq(op,"!=") ? "!" : "", a, b)};
        } else if (rank == 4 && x.type == STRING) {
            x = (Expr){BOOL, format("(compare(%s,%s)%s0)", a, b, op)};
        } else if (rank <= 4) {
            if (rank == 4) as(x, NUMBER);
            x = (Expr){BOOL, format("(%s%s%s)", a, op, b)};
        } else if (eq(op, "+") && x.type == STRING) {
            x.code = concat(a, b);
        } else {
            as(x, NUMBER);
            bool timestamp = caltrain || player || time_value ||
                             (clock_used && eq(op, "+") && eq(b, "clock_ms"));
            x.code = eq(op, "/") ? format("quotient(%s,%s)", a, b)
                     : eq(op, "%") ? format("modulo(%s,%s)", a, b)
                     : format("%s((double)%s%s%s)", timestamp ? "timestamp_value" : "", a, op, b);
        }
    }
    if (!prec && take("??")) {
        if (!(x.type&OPTIONAL)) fail("expected an optional value before ??");
        Type t=x.type&~OPTIONAL;
        Expr fallback=expression(0);
        t=joined_id(t,fallback.type);
        x=(Expr){t,format("(%s?%s:%s)",x.code,project(t,x.code).code,as(fallback,t))};
    } else if (!prec && take("?")) {
        as(x, BOOL);
        Expr yes = expression(0);
        need(":");
        Expr no = expression(0);
        if (yes.type==RANGE && no.type==NUMBERS) yes=typed_argument(yes,NUMBERS);
        if (no.type==RANGE && yes.type==NUMBERS) no=typed_argument(no,NUMBERS);
        yes = typed_empty(yes, no.type);
        no = typed_empty(no, yes.type);
        if (yes.type==LIST && no.type==WORDS)
            yes=(Expr){WORDS,format("words_from_list(%s,%s)",word_buffer(),yes.code)};
        if (length_expression && yes.type == STRING && no.type == NUMBER)
            no = (Expr){STRING, concat(format("decimal(%s,%s)",buffer(),no.code),"\"px\"")};
        if ((caltrain || length_expression) && yes.type == NUMBER && no.type == STRING)
            yes=(Expr){STRING,concat(format("decimal(%s,%s)",buffer(),yes.code),"\"px\"")};
        if(no.type==OPTIONAL && yes.type==STRING)no=(Expr){STRING,"\"\""};
        if(no.type==OPTIONAL && (yes.type&OPTIONAL)) no.type=yes.type;
        if(yes.type==OPTIONAL && (no.type&OPTIONAL)) yes.type=no.type;
        Type result=joined_id(yes.type,no.type);
        x = (Expr){result, format("(%s?%s:%s)", x.code, yes.code, as(no,result))};
        if (empty_literal(yes) && empty_literal(no)) track_list(x,NULL,0,true);
        if (reading_mode && x.type==STRING) {
            if (mode_count==MAX_LINES) fail("too many mode choices");
            mode_choices[mode_count++]=(ModeChoice){x.code,yes.code,no.code};
        }
    }
    --depth;
    return x;
}

typedef struct {
    char *name, *params[MAX_ARGS];
    Type types[MAX_ARGS];
    int count;
    bool web_reachable,refreshes;
    int write_path;
    int focus_line;
    const char *focus_path;
    struct ActionLink *calls;
} Action;
static Action actions[MAX_LINES];
static int action_count, first_action;
static Action *find_action(char *id) {
    for (int i = caltrain?0:first_action; i < action_count; ++i)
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
static bool small_state[MAX_LINES];
static char *assign(char *lhs, Expr rhs) {
    if (rhs.type >= RECORD) {
        const char *key = lhs + strlen("pending.");
        const char *save = small_state[atoi(key + 1)] ? "sheet_save" : "save_rows";
        return format("%s=%s(%s_storage,model.%s,%s);", lhs, save, key, key, rhs.code);
    }
    if (rhs.type == NUMBER) return format("%s=slot_number(%s);", lhs, rhs.code);
    if (rhs.type == RANGE) return format("%s=range_count(%s);", lhs, rhs.code);
    if (text_list(rhs.type)) return format("%s=*(%s);", lhs, rhs.code);
    return stored_text(rhs.type) ? format("copy_text(%s,%s);", lhs, rhs.code)
                              : format("%s=%s;", lhs, rhs.code);
}
static bool targets;
static void collect_video_literal(void);
static void skip_line(void);
static Type shop_type(const char *name) {
    for(int i=0;i<shape_count;++i)if(eq(shapes[i].name,name))return (Type)(RECORD+i);
    fail("missing shape %s",name);
}
static bool shop_handler(const char *id,int level);
#include "compile-calls.h"
#include "compile-web-styles.h"
#include "compile-actions.h"

#include "compile-media.h"
static Expr derived_values[MAX_LINES];
#include "compile-view.h"

#include "compile-observe.h"
// Parse each derive on its first read, then emit it before its consumers.
// The saved cursor lets the expression parser report the defining line.
typedef struct {
    char *id, *rhs;
    int line;
    bool active;
} Derive;
static Derive decls[MAX_LINES];
static int declared;

static int data_bindings;
static Binding resolved[MAX_LINES];
static Binding *resolve(char *id) {
    Binding *b = lookup(id);
    if (b) return b;
    if (scope>=0) {
        for (int i=0;i<data_bindings;++i)
            if (eq(id,bindings[i].name)) return &bindings[i];
        return NULL;
    }
    for (int i = 0; i < declared; ++i) {
        Derive *d = &decls[i];
        if (!d->id)continue;
        if (!eq(d->id, id)) continue;
        if (resolved[i].name) {
            bind_derive(resolved[i].name, resolved[i].value, root_look_reads[i]);
            bindings[bound-1].number_extent=resolved[i].number_extent;
            return &bindings[bound-1];
        }
        if (d->active) fail("cycle through derive '%s'", id);
        d->active = true;
        int saved_line = line;
        char *saved_p = p;
        p = d->rhs;
        line = d->line;
        NumericMap *saved_map = numeric_map;
        numeric_map = NULL;
        int outer_extent=number_extent;
        number_extent=0;
        Expr e = look_expression(&root_look_reads[i], true);
        int extent=number_extent;
        number_extent=outer_extent;
        numeric_map = saved_map;
        if (e.type == RANGE) e.code = format("range_count(%s)", e.code);
        if (!end()) fail("unexpected syntax near %.40s", p);
        char *key = format("d%d", derives);
        derived_values[derives] = (Expr){e.type, key};
        char *span=location_span(e.code);
        location_derive[derives]=span!=NULL;
        derive[derives++] = format(e.type == NUMBER ? "%s=slot_number(%s);" : "%s=%s;", key, span?span:e.code);
        if (span) key=location_string(key);
        bind_derive(d->id, (Expr){e.type, key}, root_look_reads[i]);
        if (e.type==NUMBERS || e.type==RANGE) bindings[bound-1].number_extent=extent;
        resolved[i]=bindings[bound-1];
        p = saved_p;
        line = saved_line;
        return lookup(id);
    }
    return NULL;
}
#include "compile-static.h"
#include "compile-imports.h"
#include "compile-shop.h"
static void parse(void) {
    next();
    if (indent != 0) fail("expected component");
    while (!indent && take("use")) module_import();
    if (take("routes")) parse_routes();
    while (indent == 0) {
        if (web_target && take("atom")) atom_decl();
        else if (take("font")) font_decl();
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
        else if (take("data")) {
            char *id=name();
            need(":");
            Type t=type();
            if (take("from")) { bundled_records(id,t); continue; }
            need("=");
            if (t==NUMBER || t==BOOL || t==STRING) { scalar_data(id,t); continue; }
            need("["); next();
            char *entries="[";
            if (data_count==64)fail("too many data sets");
            int rows=0;
            while(!take("]")) {
                if (indent<=0) fail("unclosed data literal");
                if (rows<EX_ROWS) {
                    char *line_start=p;
                    if (alpha(*p)) {
                        name();
                        if (take("(") && take("id") && take("=")) {
                            space();
                            if(*p=='"') {
                                char *value=string();
                                if (take(",") || take(")")) fixed_ids[data_count].ids[rows]=value;
                            }
                        }
                    }
                    p=line_start;
                }
                entries=format("%s%s",entries,p);
                p+=strlen(p);next();++rows;
            }
            char *after=p;
            int n=(int)strlen(entries);
            if (entries[n-1]==',') entries[n-1]=0;
            p=format("%s]",entries);
            Expr set=expression(0);
            as(set,t);
            if (t&ARRAY) shapes[(t&~ARRAY)-RECORD].rows=rows;
            char *key=format("d%d",derives);
            derived_values[derives]=(Expr){t,key};
            derive[derives++]=format("%s=%s;",key,set.code);
            bind(id,(Expr){t,key},false);
            fixed_ids[data_count].list=key;
            fixed_ids[data_count++].count=rows<EX_ROWS?rows:EX_ROWS;
            decls[declared++]=(Derive){id,NULL,line,false};
            p=after;next();
        }
        else if (take("shape")) shape_decl(false);
        else if (take("type")) shape_decl(true);
        else if (take("enum")) variant_decl();
        else if (take("source")) source_decl();
        else if (take("collection")) origin_decl();
        else if (take("sound")) sound_decl();
        else if(shop_app && take("api")) {
            need("shopApi");block(0);
            while(indent>0)skip_line();
        }
        else if (web_target && take("api")) api_decl();
        else if (take("fn")) function();
        else if (take("assert")) pure_assertion();
        else break;
    }
    data_bindings=bound;
    index_components();
    need("component");
    char *component_name=name();
    sheet_app=eq(component_name,"SheetApp");
    tour_used=eq(component_name,"TypeTour");
    space();
    modern=*p==':';
    int level = block(0);
    // Caltrain uses the current station in an action declared before its providers.
    if(caltrain)bind("station",(Expr){shop_type("Station"),"train_station"},false);
    while (indent == level) {
        if (duo && take("resource")) {duo_resource();continue;}
        if (caltrain && take("resource location")) {
            // Resolve the bundled schedule together, once per render.
            skip_line();
            need("derive"); need("selectedId"); need("=");
            bind("selectedId",expression(0),false); next();
            const char *keys[]={"station","northBoard","southBoard","nearby","allStations","matches","delivery"};
            const char *values[]={"","&train_north","&train_south","&train_nearby","&train_stations","&train_matches","NULL"};
            for(int k=0;k<7;++k) {
                need("resource");need(keys[k]);need("=");skip_line();
                if(k)bind((char*)keys[k],(Expr){k==6?shop_type("DeliveryState"):
                    (Type)(ARRAY|shop_type(k<3?"Departure":"Station")),(char*)values[k]},false);
            }
            continue;
        }
        if (take("mutation")) {
            int slot=mutation_count;
            mutation_decl();
            if (web_target && indent>level) failure_handler(slot);
            continue;
        }
        if (take("resource")) {
            int old_providers=provider_count, old_resources=resource_count;
            if (!modern || fieldbook || files_app || sheet_app) for (int j=0;j<declared;++j) resolve(decls[j].id);
            resource_decl();
            if (provider_count>old_providers) after_derive[old_providers]=derives;
            else if (resource_count>old_resources) resources[resource_count-1].after = derives;
            continue;
        }
        if (shop_app && take("derive collectionHandle")) {
            shop_declarations();continue;
        }
        if (take("derive")) {
            char *id = name();
            if (lookup(id)) fail("duplicate name '%s'", id);
            for (int j = 0; j < declared; ++j)
                if (decls[j].id && eq(decls[j].id, id)) fail("duplicate name '%s'", id);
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
            // Action declarations after the view still supply parameter
            // types to its curried handlers. Resolve them before binding.
            Position start=position();
            skip_line();
            while (indent>level) skip_line();
            while (indent==level && take("action")) action(level);
            Position after=position();
            restore(start);
            resolve_provided();
            view(-1, block(level), "1");
            if (indent==level) restore(after);
            if (scheme_used) {
                Node *root=&nodes[0];
                if (root->style_count==64) fail("too many styles");
                root->styles[root->style_count].key="color-scheme";
                root->styles[root->style_count++].value="model.scheme";
            }
            while(!indent) {
                if (take("type") || take("fn") || take("style") || take("shape")) {
                    skip_line();
                    while (indent > 0) skip_line();
                    if (!indent && take("}")) next();
                    continue;
                }
                if(!take("component"))break;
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
#include "compile-output.h"
#include "compile-arguments.h"
#include "compile-check.h"
int main(int argc, char **argv) {
    if (argc == 3 && eq(argv[1], "--test-oracle")) test_oracle=true;
    else if (argc == 4 && eq(argv[1], "--test-properties")) {
        property_path=argv[2];
        test_oracle=true;
    }
    else if (argc == 3 && eq(argv[1], "--test-asserts")) test_asserts=true;
    else if (argc == 3 && eq(argv[1], "--web")) target = "web";
    else if (argc == 4 && (eq(argv[1],"--target") || eq(argv[1],"--check")))
        select_target(argv[2],eq(argv[1],"--check"));
    if ((argc != 2 || eq(argv[1],"--check")) && !target && !test_oracle && !test_asserts && !property_path) {
        fputs("usage: contract [--test-oracle | --test-asserts | --test-properties SIDE | --web | --target HOST | --check HOST] app.contract\n", stderr);
        return 2;
    }
    web_target = target && eq(target, "web");
    native_model_target = !target || eq(target,"linux") || eq(target,"android");
    entry_path = path = argv[argc - 1];
    read_manifest();
    read_languages(argv[0]);
    read_design();
    size_t n = read_contract(source);
    // Split once. Replaying a for body must see the same line boundaries.
    view_arguments(source,n);
    limit = source + n;
    split_lines(source,limit);
    cursor = source;
    if (!strncmp(cursor, "\xef\xbb\xbf", 3)) cursor += 3;
    parse();
    if (check_only) check_target_modules();
    check_list_types();
    check_event_streams();
    if (web_target && (focus_used || check_style_writes)) {
        check_web_actions();
        validate_live_styles();
    }
    if (property_path) {
        path = entry_path;
        puts("#ifndef EX_TEST\n#error --test-properties requires EX_TEST\n#endif");
    }
    if (test_asserts) puts("#ifndef EX_TEST\n#error --test-asserts requires EX_TEST\n#endif");
    if (test_oracle) {
        for (int i=0;i<oracle_forwards;++i)
            if (oracle_index(oracle_forward[i])<0) fail("unknown resource '%s'",oracle_forward[i]);
        if (!property_path) puts("#ifndef EX_TEST\n#error --test-oracle requires EX_TEST\n#endif");
        if (oracle_count) printf("#define EX_ORACLE_SOURCES %d\n",oracle_count);
    }
    generate();
    free(property_script);
    free(look_reads);
    return fflush(stdout) || ferror(stdout) ? 1 : 0;
}
