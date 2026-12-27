// Ahead-of-time compiler for the C23 subset of Contract.
// See contract/syntax and docs/contract-grammar.md for the full language.
#include "exact.h"
#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CAP = 1024, MAX_LINES = 8192, MAX_NODES = 512, MAX_DEPTH = 64, MAX_ARGS = 8 };
static const char *path;
static int line, indent;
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
    return !*p || !strncmp(p, "//", 2);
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

typedef enum { NUMBER, BOOL, STRING, LIST, ENTRY, TAB, STACK, TABS } Type;
typedef struct {
    Type type;
    char *code;
} Expr;
static const char *types[] = {"int", "int", "const char *", "const List *",
                              "const Visit *", "const NavStack *", "const NavStack *", "const NavStack *"};
static Type type(void) {
    if (take("number")) return NUMBER;
    if (take("string")) {
        if (take("[")) {
            need("]");
            return LIST;
        }
        return STRING;
    }
    if (take("bool")) return BOOL;
    fail("expected number, string or bool");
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
    if (buffers >= 2048) fail("too many string operations");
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
    char *name, *params[MAX_ARGS], *rhs;
    Type types[MAX_ARGS], result;
    int count, line;
    bool active;
} Function;
static Function functions[256];
static int function_count;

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
    need(":");
    f->result = type();
    need("=");
    f->line = line;
    f->rhs = p;
    p += strlen(p);
    next();
}

static char *list_buffer(void);
#include "compile-routes.h"
static Expr call(char *id) {
    if (router && (eq(id, "top") || eq(id, "depth") || eq(id, "stack") || eq(id, "fragment")))
        return route_call(id);
    if (eq(id, "min") || eq(id, "max")) {
        char *a = as(expression(0), NUMBER);
        need(",");
        char *b = as(expression(0), NUMBER);
        need(")");
        return (Expr){NUMBER, format("choose(%s,%s,%d)", a, b, eq(id, "min"))};
    }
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
    p = f->rhs;
    line = f->line;
    Expr result = expression(0);
    as(result, f->result);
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
static Expr primary(void) {
    if (take("[")) {
        int n = 0;
        char *args = "";
        if (!take("]")) {
            do {
                if (++n > EX_ROWS) fail("too many list elements");
                args = format("%s%s,", args, as(expression(0), STRING));
            } while (take(","));
            need("]");
        }
        return (Expr){LIST, format("literal_list(%s,(const char *[]){%s0})", list_buffer(), args)};
    }
    if (take("(")) {
        Expr x = expression(0);
        need(")");
        return x;
    }
    if (take("true")) return (Expr){BOOL, "1"};
    if (take("false")) return (Expr){BOOL, "0"};
    if (take("not") || take("!")) return (Expr){BOOL, format("(!%s)", as(atom(), BOOL))};
    if (take("-")) return (Expr){NUMBER, format("number(-(long long)%s)", as(atom(), NUMBER))};
    if (take("`")) return template_string();
    if (*p == '"') return (Expr){STRING, string()};
    if (digit(*p)) return (Expr){NUMBER, format("%d", integer())};
    char *id = name();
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
        if (x.type == TAB || x.type == ENTRY)
            x = route_member(x);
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
            char *b = take(",") ? as(expression(0), NUMBER) : "EX_ROWS";
            need(")");
            x.code = format("slice_list(%s,%s,%s,%s)", list_buffer(), as(x, LIST), a, b);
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
               {">", 4},  {"+", 5},   {"-", 5},  {"*", 6},  {"%", 6},  {NULL, 0}};
    enter();
    Expr x = atom();
    for (;;) {
        int i = 0;
        while (ops[i].token && !(ops[i].rank > prec && take(ops[i].token)))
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
            x = (Expr){BOOL, format("(%sequal(%s,%s))", i == 3 ? "!" : "", a, b)};
        } else if (rank == 4 && x.type == STRING) {
            x = (Expr){BOOL, format("(compare(%s,%s)%s0)", a, b, op)};
        } else if (rank <= 4) {
            if (rank == 4) as(x, NUMBER);
            x = (Expr){BOOL, format("(%s%s%s)", a, op, b)};
        } else if (eq(op, "+") && x.type == STRING) {
            x.code = concat(a, b);
        } else {
            as(x, NUMBER);
            x.code = eq(op, "%") ? format("modulo(%s,%s)", a, b)
                                 : format("number((long long)%s%s%s)", a, op, b);
        }
    }
    if (!prec && take("?")) {
        as(x, BOOL);
        Expr yes = expression(0);
        need(":");
        Expr no = expression(0);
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
static int action_count;
static Action *find_action(char *id) {
    for (int i = 0; i < action_count; ++i)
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
    if (rhs.type == LIST) return format("%s=*(%s);", lhs, rhs.code);
    return rhs.type == STRING ? format("copy_text(%s,%s);", lhs, rhs.code)
                              : format("%s=%s;", lhs, rhs.code);
}
static void body(int parent) {
    enter();
    int level = block(parent), saved = bound;
    while (indent == level) {
        if (take("if")) {
            emit(format("if (%s) {", as(expression(0), BOOL)));
            body(level);
            while (indent == level && take("else")) {
                if (take("if")) {
                    emit(format("} else if (%s) {", as(expression(0), BOOL)));
                    body(level);
                    continue;
                }
                emit("} else {");
                body(level);
                break;
            }
            emit("}");
            continue;
        }
        if (take("let")) {
            char *id = name();
            need("=");
            Expr e = expression(0);
            char *temp = format("l%d", local++);
            emit(format("%s %s=%s; (void)%s;", types[e.type], temp, e.code, temp));
            bind(id, (Expr){e.type, temp}, false);
        } else {
            char *id = name();
            if (router && eq(id, router)) {
                emit(nav_statement());
                next();
                continue;
            }
            Binding *b = lookup(id);
            if (!b || !b->writable) fail("expected a state assignment, got '%s'", id);
            need("=");
            Expr rhs = expression(0);
            as(rhs, b->value.type);
            // All reads use the state at entry. Publish the whole action at once.
            emit(assign(format("pending.%s", b->value.code + strlen("model.") + (rhs.type == LIST)),
                        rhs));
        }
        next();
    }
    bound = saved;
    --depth;
}

// A parameter without an annotation can get its scalar type from a direct
// state assignment. The normal expression pass still checks every use.
static Type inferred_type(int level, const char *param) {
    char *saved = p, *after = cursor;
    int old_line = line, old_indent = indent;
    Type t = STRING;
    for (;;) {
        p += strlen(p);
        next();
        if (indent <= level) break;
        if (!alpha(*p)) continue;
        Binding *target = lookup(name());
        if (target && target->writable && take("=") && take(param) && end()) {
            t = target->value.type;
            break;
        }
    }
    p = saved;
    cursor = after;
    line = old_line;
    indent = old_indent;
    return t;
}

static void action(int level) {
    char *id = name();
    if (find_action(id) || lookup(id)) fail("duplicate action '%s'", id);
    int saved = bound;
    Action *a = &actions[action_count];
    a->name = id;
    char *args = "";
    if (take("(") && !take(")")) {
        do {
            if (a->count >= MAX_ARGS) fail("too many action parameters");
            int i = a->count++;
            a->params[i] = name();
            a->types[i] = take(":") ? type() : inferred_type(level, a->params[i]);
            char *arg = format("a%d", i);
            args = format("%s%s%s %s", args, i ? "," : "", types[a->types[i]], arg);
            bind(a->params[i], (Expr){a->types[i], arg}, false);
        } while (take(","));
        need(")");
    }
    emit(format("[[maybe_unused]] static void act%d(%s) {", action_count++, *args ? args : "void"));
    for (int i = 0; i < a->count; ++i)
        emit(format("(void)a%d;", i));
    body(level);
    emit("}");
    bound = saved;
}

enum { PRESS, INPUT, CHANGE };
static char *handler(int event) {
    char *id = name();
    Action *a = find_action(id);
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
        if (n == a->count || a->types[n] != (event == CHANGE ? BOOL : STRING))
            fail("expected %s event parameter in '%s'", event == CHANGE ? "bool" : "string", id);
        args = format("%s%s%s", args, n ? "," : "", event == CHANGE ? "!nodes[i].checked" : "value");
        ++n;
    }
    if (n != a->count) fail("wrong argument count for '%s'", id);
    return format("act%td(%s);", a - actions, args);
}

typedef struct {
    int parent, kind, padding, gap, flex, heading, event, start, width, toggle, commit, full_width, top;
    char *button_style, *label_id, *role, *name, *icon, *pressed, *aria_checked;
    bool radio;
    int height, full_height, font_size, margin_top, min_zero;
    char *tag, *dom_id, *option;
    char *nav_key, *nav_back, *controls, *selected;
    bool absolute, relative, inset;
    char *text, *label, *placeholder, *id, *disabled, *checked, *visible, *call;
} Node;
static Node nodes[MAX_NODES];
static int count;
static int length(void) {
    bool quoted = take("\"");
    int n = integer();
    if (quoted) need("px\"");
    if (n > 4096) fail("layout value exceeds 4096");
    return n;
}
static void attrs(Node *n) {
    bool heading = false, toggle = false;
    unsigned long long seen = 0;
    static const char *keys[] = {"testId",      "gap",         "padding", "flex",        "aria-label",
                                 "placeholder", "disabled",    "checked", "value",       "type",
                                 "role",        "aria-level",  "press",   "input",       "change",
                                 "switch",      "align-items", "width",   "buttonStyle", "box-sizing",
                                 "padding-top", "name", "aria-checked", "aria-pressed",
                                 "height", "min-height", "min-width", "margin-top", "id",
                                 "font-size", "appearance", "navigationKey", "navigationBack",
                                 "position", "inset", "display", "flex-direction", "aria-selected",
                                 "aria-controls", "navigate", NULL};
    static_assert(sizeof keys / sizeof keys[0] <= 65);
    while (!end()) {
        char *k = name();
        int key = 0;
        while (keys[key] && !eq(keys[key], k))
            ++key;
        if (!keys[key]) fail("unsupported attribute '%s'", k);
        if (seen & (1ull << key)) fail("duplicate attribute '%s'", k);
        seen |= 1ull << key;
        if (eq(k, "switch")) {
            toggle = true;
            continue;
        }
        need("=");
        if (eq(k, "testId"))
            n->id = as(atom(), STRING);
        else if (eq(k, "id"))
            n->dom_id = as(atom(), STRING);
        else if (eq(k, "aria-controls"))
            n->controls = as(atom(), STRING);
        else if (eq(k, "aria-selected"))
            n->selected = as(atom(), BOOL);
        else if (eq(k, "navigationKey"))
            n->nav_key = as(atom(), STRING);
        else if (eq(k, "navigationBack")) {
            need("\"");
            char *id = name();
            need("\"");
            n->nav_back = format("\"%s\"", id);
            Action *a = find_action(id);
            if (a && !a->count) back_call = format("act%td();", a - actions);
        } else if (eq(k, "navigate")) {
            if (!router || navigate_call) fail("expected a single root navigation action");
            navigate_call = handler(INPUT);
        } else if (eq(k, "position")) {
            if (take("\"relative\"")) n->relative = true;
            else { need("\"absolute\""); n->absolute = true; }
        } else if (eq(k, "inset")) {
            if (length()) fail("only inset=0 is supported");
            n->inset = true;
        } else if (eq(k, "display"))
            need("\"flex\"");
        else if (eq(k, "flex-direction"))
            need(n->kind == EX_ROW ? "\"row\"" : "\"column\"");
        else if (eq(k, "font-size"))
            n->font_size = length();
        else if (eq(k, "margin-top"))
            n->margin_top = length();
        else if (eq(k, "min-width") || eq(k, "min-height")) {
            if (length()) fail("only zero minimums supported");
            n->min_zero |= eq(k, "min-width") ? 1 : 2;
        } else if (eq(k, "height")) {
            if (take("\"100%\""))
                n->full_height = 1;
            else
                n->height = length();
        } else if (eq(k, "appearance")) {
            if (!n->tag || !eq(n->tag, "list")) fail("appearance only supported on lists");
            need("\"none\"");
        } else if (eq(k, "align-items")) {
            need("\"flex-start\"");
            n->start = 1;
        } else if (eq(k, "width")) {
            if (take("\"100%\""))
                n->full_width = 1;
            else
                n->width = length();
        } else if (eq(k, "padding-top"))
            n->top = length() + 1;
        else if (eq(k, "box-sizing"))
            need("\"border-box\"");
        else if (eq(k, "buttonStyle")) {
            if (take("\"filled\""))
                n->button_style = "\"filled\"";
            else if (take("\"tinted\""))
                n->button_style = "\"tinted\"";
            else if (take("\"plain\""))
                n->button_style = "\"plain\"";
            else {
                need("\"bordered\"");
                n->button_style = "\"bordered\"";
            }
        } else if (eq(k, "gap"))
            n->gap = length();
        else if (eq(k, "padding"))
            n->padding = length();
        else if (eq(k, "flex"))
            n->flex = length();
        else if (eq(k, "aria-label"))
            n->label = as(atom(), STRING);
        else if (eq(k, "placeholder"))
            n->placeholder = as(atom(), STRING);
        else if (eq(k, "disabled"))
            n->disabled = as(atom(), BOOL);
        else if (eq(k, "checked"))
            n->checked = as(atom(), BOOL);
        else if (eq(k, "aria-checked"))
            n->aria_checked = as(atom(), BOOL);
        else if (eq(k, "aria-pressed"))
            n->pressed = as(atom(), BOOL);
        else if (eq(k, "name"))
            n->name = string();
        else if (eq(k, "value")) {
            if (n->tag && eq(n->tag, "option")) {
                n->option = as(atom(), STRING);
                continue;
            }
            if (n->kind != EX_INPUT) fail("value requires a text input");
            n->text = as(atom(), STRING);
        } else if (eq(k, "type")) {
            if (n->kind != EX_INPUT) fail("type requires input");
            if (take("\"checkbox\""))
                n->kind = EX_TOGGLE;
            else if (take("\"radio\"")) {
                n->kind = EX_TOGGLE;
                n->radio = true;
            } else
                need("\"text\"");
        } else if (eq(k, "role")) {
            if (n->kind == EX_ROW && take("\"tablist\""))
                n->role = "\"tablist\"";
            else if (n->kind == EX_COLUMN && take("\"tabpanel\"")) {
                n->role = "\"tabpanel\"";
                if (tab_context >= 0)
                    n->visible = format("(%s&&model.nav.selected==%d)", n->visible, tab_context);
            } else if (n->kind == EX_BUTTON && take("\"tab\""))
                n->role = "\"tab\"";
            else if (n->kind == EX_ROW && take("\"radiogroup\""))
                n->role = "\"radiogroup\"";
            else if (n->kind == EX_BUTTON && take("\"radio\""))
                n->role = "\"radio\"";
            else {
                need("\"heading\"");
                heading = true;
            }
        } else if (eq(k, "aria-level")) {
            n->heading = integer();
            if (n->heading < 1 || n->heading > 6) fail("heading level must be 1 to 6");
        } else {
            if (n->call) fail("only one event per node");
            n->event = eq(k, "press") ? PRESS : eq(k, "input") ? INPUT : CHANGE;
            if (n->event == CHANGE && n->kind == EX_INPUT) {
                // A text change supplies a string. A checkbox supplies a bool.
                char *save = p;
                Action *a = find_action(name());
                p = save;
                if (a && a->count && a->types[a->count - 1] == STRING) {
                    n->commit = 1;
                    n->event = INPUT;
                }
            }
            n->call = handler(n->event);
        }
    }
    if (n->absolute != n->inset) fail("absolute position requires inset=0");
    if (n->heading && !heading) fail("aria-level requires a heading");
    if (heading && n->kind != EX_TEXT) fail("expected text heading");
    if (heading && !n->heading) n->heading = 1;
    if ((n->checked || toggle) && n->kind != EX_TOGGLE) fail("expected checkbox");
    if (toggle && n->radio) fail("radio cannot be a switch");
    if (n->name && !n->radio) fail("name requires a radio input");
    if (n->pressed && n->kind != EX_BUTTON) fail("aria-pressed requires a button");
    if (n->aria_checked) {
        if (n->kind != EX_BUTTON || !n->role) fail("aria-checked requires a radio button");
        n->checked = n->aria_checked;
    }
    if ((n->placeholder || (n->kind == EX_TOGGLE && n->text)) && n->kind != EX_INPUT)
        fail("expected text input");
    if (n->call && n->kind != (n->event == PRESS ? EX_BUTTON : n->event == INPUT ? EX_INPUT : EX_TOGGLE))
        fail("event does not match control");
    n->toggle = toggle;
    if (n->button_style && n->kind != EX_BUTTON) fail("buttonStyle requires button");
    if (n->start && n->kind != EX_ROW && n->kind != EX_COLUMN) fail("align-items requires a stack");
    if (n->kind == EX_TOGGLE && !n->checked && !n->radio) fail("expected checked");
    if ((n->padding || n->gap) && n->kind != EX_ROW && n->kind != EX_COLUMN)
        fail("padding and gap require a container");
}
typedef struct {
    char *p, *cursor;
    int line, indent;
} Position;
static Position position(void) { return (Position){p, cursor, line, indent}; }
static void restore(Position at) {
    p = at.p;
    cursor = at.cursor;
    line = at.line;
    indent = at.indent;
}
typedef struct {
    char *id;
    Position at;
} Component;
static Component components[256];
static int component_count;
static void skip_line(void) {
    p += strlen(p);
    next();
}
static void index_components(void) {
    Position start = position();
    while (indent >= 0) {
        if (!indent && take("component")) {
            if (component_count == 256) fail("too many components");
            char *id = name();
            for (int i = 0; i < component_count; ++i)
                if (eq(id, components[i].id)) fail("duplicate component '%s'", id);
            components[component_count++] = (Component){id, position()};
        }
        skip_line();
    }
    restore(start);
}

typedef struct Slot {
    struct Slot *outer;
    Position fill;
    int bound, scope;
} Slot;
static Slot *slot;
static void view(int parent, int level, char *visible);
static void children(int parent, int level, char *visible) {
    if (!slot) fail("children outside a slot component");
    Slot *owner = slot;
    next();
    if (owner->fill.indent < 0) return;
    Position after = position();
    int saved_scope = scope;
    // A forwarded fill sees only the caller's bindings. Preserve the
    // callee's local names while compiling a slot inside another slot.
    int outer = bound;
    int first = owner->scope < 0 ? 0 : owner->scope;
    scope = bound;
    for (int i = first; i < owner->bound; ++i)
        bind(bindings[i].name, bindings[i].value, false);
    slot = owner->outer;
    restore(owner->fill);
    view(parent, indent, visible);
    bound = outer;
    scope = saved_scope;
    restore(after);
    slot = owner;
    if (indent > level) fail("children cannot have a body");
}

static void component(int parent, int level, char *visible, char *id) {
    Component *def = NULL;
    for (int i = 0; i < component_count; ++i)
        if (eq(id, components[i].id)) def = &components[i];
    if (!def) fail("unknown component '%s'", id);
    char *keys[MAX_ARGS];
    Expr args[MAX_ARGS];
    int argc = 0;
    if (!take(")")) {
        do {
            if (argc == MAX_ARGS) fail("too many component arguments");
            keys[argc] = name();
            need("=");
            args[argc++] = expression(0);
        } while (take(","));
        need(")");
    }
    next();
    Slot call = {slot, position(), bound, scope};
    if (indent <= level) call.fill.indent = -1;
    while (indent > level)
        skip_line();
    Position after = position();
    restore(def->at);
    int member = block(0);
    scope = bound;
    if (take("props")) {
        int prop = block(member);
        while (indent == prop) {
            char *key = name();
            need(":");
            Type t = type();
            int i = 0;
            while (i < argc && !eq(keys[i], key))
                ++i;
            if (i == argc) fail("missing prop '%s'", key);
            as(args[i], t);
            bind(key, args[i], false);
            --argc;
            keys[i] = keys[argc];
            args[i] = args[argc];
            next();
        }
    }
    if (argc) fail("unknown prop '%s'", keys[0]);
    if (take("slot")) {
        slot = &call;
        next();
    } else {
        slot = NULL;
        if (call.fill.indent >= 0) fail("component '%s' has no slot", id);
    }
    while (indent == member && take("derive")) {
        char *key = name();
        need("=");
        Expr value = expression(0);
        bind(key, value, false);
        next();
    }
    if (indent != member) fail("expected view in '%s'", id);
    need("view");
    view(parent, block(member), visible);
    if (indent > 0) fail("unexpected content after component view");
    slot = call.outer;
    bound = call.bound;
    scope = call.scope;
    restore(after);
}
static void view(int parent, int level, char *visible) {
    enter();
    while (indent == level) {
        if (take("for")) {
            char *item = name();
            char *index = take(",") ? name() : NULL;
            need("in");
            Expr sequence = atom();
            char *list = sequence.code;
            need("key");
            need("=");
            if (sequence.type == TABS || sequence.type == STACK) {
                bool tabs = sequence.type == TABS;
                need(item);
                need(".");
                need(tabs ? "name" : "id");
                next();
                if (indent <= level) fail("expected a view after for");
                Position first = position();
                int saved = bound, previous_tab = tab_context;
                // A keyed navigation page projects only the current visit. A
                // history list without a navigation key displays all visits.
                bool page = !tabs && strstr(p, "navigationKey=") != NULL;
                int limit = tabs ? tab_count : page ? 1 : EX_ROWS;
                for (int j = 0; j < limit; ++j) {
                    restore(first);
                    char *show = visible;
                    char *at = format("%d", j);
                    if (tabs) {
                        tab_context = j;
                        bind(item, (Expr){TAB, format("(&model.tabs[%d])", j)}, false);
                    } else {
                        if (page) {
                            at = format("((%s)->count-1)", list);
                            show = format("(%s&&%s==%s)", visible, list, active_stack);
                        } else show = format("(%s&&%d<(%s)->count)", visible, j, list);
                        bind(item, (Expr){ENTRY, format("(&(%s)->entries[%s])", list, at)}, false);
                    }
                    if (index) bind(index, (Expr){NUMBER, at}, false);
                    view(parent, first.indent, show);
                    bound = saved;
                    tab_context = previous_tab;
                }
                continue;
            }
            as(sequence, LIST);
            if (!index) fail("expected list index");
            need(index);
            int first = block(level);
            char *start = p, *after = cursor;
            int saved_line = line, saved = bound;
            // The index is the key. Each host can retain controls and focus
            // across appends without a platform-specific reconciliation loop.
            for (int i = 0; i < EX_ROWS; ++i) {
                p = start;
                cursor = after;
                indent = first;
                line = saved_line;
                bind(item, (Expr){STRING, format("(%s)->item[%d]", list, i)}, false);
                bind(index, (Expr){NUMBER, format("%d", i)}, false);
                view(parent, first, format("(%s&&%d<(%s)->count)", visible, i, list));
                bound = saved;
            }
            continue;
        }
        if (take("if")) {
            char *remaining = visible;
            for (;;) {
                char *cond = as(expression(0), BOOL);
                view(parent, block(level), format("(%s&&%s)", remaining, cond));
                if (indent != level || !take("else")) break;
                remaining = format("(%s&&!%s)", remaining, cond);
                if (!take("if")) {
                    view(parent, block(level), remaining);
                    break;
                }
            }
            continue;
        }
        char *tag = name();
        if (eq(tag, "children")) {
            children(parent, level, visible);
            continue;
        }
        if (isupper((unsigned char)*tag) && take("(")) {
            component(parent, level, visible, tag);
            continue;
        }
        if (count == MAX_NODES) fail("too many nodes");
        if (parent == -1 && count) fail("expected a single view root");
        int index = count++;
        Node *n = &nodes[index];
        n->parent = parent;
        n->visible = visible;
        if (parent >= 0 && nodes[parent].tag && eq(nodes[parent].tag, "select") && !eq(tag, "option"))
            fail("expected an option");
        if (eq(tag, "list") || eq(tag, "select") || eq(tag, "header") || (router && eq(tag, "main"))) {
            n->kind = EX_COLUMN;
            n->tag = tag;
        } else if (eq(tag, "option")) {
            if (parent < 0 || !nodes[parent].tag || !eq(nodes[parent].tag, "select"))
                fail("option outside select");
            n->kind = EX_TEXT;
            n->tag = tag;
            n->text = as(atom(), STRING);
        } else if (eq(tag, "textarea")) {
            n->kind = EX_INPUT;
            n->tag = tag;
        } else if (eq(tag, "column") || eq(tag, "main") || eq(tag, "view"))
            n->kind = EX_COLUMN;
        else if (eq(tag, "row"))
            n->kind = EX_ROW;
        else if (eq(tag, "input"))
            n->kind = EX_INPUT;
        else if (eq(tag, "text")) {
            n->kind = EX_TEXT;
            n->text = as(atom(), STRING);
        } else if (eq(tag, "button")) {
            n->kind = EX_BUTTON;
            space();
            if (*p == '"' || *p == '`' || *p == '(' ||
                (alpha(*p) && p[strspn(p, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")] == '.'))
                n->text = as(atom(), STRING);
        } else
            fail("unsupported tag '%s'", tag);
        attrs(n);
        if (n->tag && eq(n->tag, "option") && !n->option) n->option = n->text;
        next();
        if (n->kind == EX_BUTTON && !n->text) {
            if (indent <= level) fail("missing button title");
            int child = indent;
            if (take("image")) {
                need("\"symbol:");
                char *symbol = name();
                need("\"");
                n->icon = format("\"symbol:%s\"", symbol);
                next();
                if (indent <= level) continue;
                if (indent != child) fail("expected a title beside the image");
            }
            need("text");
            n->text = as(atom(), STRING);
            if (take("testId")) {
                need("=");
                n->label_id = string();
            }
            next();
        }
        if (indent > level) {
            if (n->kind != EX_ROW && n->kind != EX_COLUMN) fail("unexpected children under '%s'", tag);
            view(index, indent, "1");
        }
    }
    --depth;
}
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
        derive[derives++] = format("%s=%s;", key, e.code);
        bind(id, (Expr){e.type, key}, false);
        p = saved_p;
        line = saved_line;
        return lookup(id);
    }
    return NULL;
}
static void parse(void) {
    next();
    if (indent != 0) fail("expected component");
    if (take("routes")) parse_routes();
    while (indent == 0 && take("fn"))
        function();
    index_components();
    need("component");
    name();
    int level = block(0);
    while (indent == level) {
        if (take("derive")) {
            if (action_count) fail("declare derives before actions");
            char *id = name();
            if (lookup(id)) fail("duplicate name '%s'", id);
            for (int j = 0; j < declared; ++j)
                if (eq(decls[j].id, id)) fail("duplicate name '%s'", id);
            need("=");
            decls[declared++] = (Derive){id, p, line, false};
            p += strlen(p);
            next();
            continue;
        }
        if (declared && !derives)
            for (int j = 0; j < declared; ++j)
                resolve(decls[j].id);
        if (take("view")) {
            view(-1, block(level), "1");
            while (!indent && take("component")) {
                skip_line();
                while (indent > 0)
                    skip_line();
            }
            test_cases();
            if (indent != -1) fail("unexpected content after view");
            return;
        }
        if (take("action")) {
            action(level);
            continue;
        }
        bool state = take("state");
        if (!state) fail("unsupported component member near %.40s", p);
        if (action_count || declared) fail("declare states, derives and actions in order");
        char *id = name();
        bool typed = take(":");
        Type t = typed ? type() : NUMBER;
        need("=");
        Expr e = expression(0);
        if (typed) as(e, t);
        if (e.type > LIST) fail("unsupported state type");
        char *key = format("s%d", states);
        field[states] = format("%s %s%s;",
                               e.type == STRING ? "char"
                               : e.type == LIST ? "List"
                                                : "int",
                               key, e.type == STRING ? "[CAP]" : "");
        char *target = format("model.%s", key);
        init[states++] = assign(target, e);
        bind(id, (Expr){e.type, e.type == LIST ? format("&%s", target) : target}, true);
        next();
    }
    fail("expected view");
}

static char *text_or_empty(char *s) { return s ? s : "\"\""; }
static void generate(void) {
    emit_routes();
    printf("static Node nodes[%d];\n", count);
    if (lists) printf("static List lists[%d];\n", lists);
    if (buffers) printf("static char buf[%d][CAP];\n", buffers);
    puts("#ifdef EX_TEST\n#include <stdio.h>\n#endif");
    puts("static struct Model { unsigned char reserved;");
    if (router) printf("Navigation nav; NavStack tabs[%d];\n", tab_count);
    for (int i = 0; i < states; ++i)
        puts(field[i]);
    puts("} model, pending, previous;");
    for (int i = 0; i < derives; ++i) {
        Expr e = bindings[states + i].value;
        printf("static %s %s;\n", types[e.type], e.code);
    }
    puts("static void initial(void) {");
    if (router) puts("nav_initial(route_table,&model.nav,model.tabs);");
    for (int i = 0; i < states; ++i)
        puts(init[i]);
    puts("}");
    for (int i = 0; i < statements; ++i)
        puts(statement[i]);
    puts("static void render(void) {");
    for (int i = 0; i < derives; ++i)
        puts(derive[i]);
    for (int i = 0; i < count; ++i) {
        Node n = nodes[i];
        printf(
            "nodes[%d]=(Node){.parent=%d,.kind=%d,.padding=%d,.gap=%d,.flex=%d,.heading=%d,.id=%s};\n",
            i, n.parent, n.kind, n.padding, n.gap, n.flex, n.heading, text_or_empty(n.id));
        if (n.full_width) printf("nodes[%d].full_width=1;\n", i);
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
        printf("if (%s && %s) {\n", n.parent < 0 ? "1" : format("nodes[%d].visible", n.parent),
               n.visible);
        printf("nodes[%d].visible=1;\n", i);
        if (n.text) printf("nodes[%d].text=%s;\n", i, n.text);
        if (n.label) printf("nodes[%d].label=%s;\n", i, n.label);
        if (n.placeholder) printf("nodes[%d].placeholder=%s;\n", i, n.placeholder);
        if (n.disabled) printf("nodes[%d].disabled=%s;\n", i, n.disabled);
        if (n.pressed) printf("nodes[%d].pressed=1+!!(%s);\n", i, n.pressed);
        if (n.checked) printf("nodes[%d].checked=%s;\n", i, n.checked);
        puts("}");
    }
    puts("}");
    puts("static int dispatch(int i,const char *value) {\n(void)value;\nswitch(i) {");
    if (router) {
        printf("case -1: %s return 1;\n", back_call ? back_call :
               "nav_apply(route_table,&pending.nav,pending.tabs,NAV_BACK,\"\");");
        if (navigate_call) printf("case -2: %s return 1;\n", navigate_call);
        else puts("case -2: return nav_apply(route_table,&pending.nav,pending.tabs,NAV_GO,value);");
    }
    for (int i = 0; i < count; ++i)
        if (nodes[i].call) printf("case %d: %s return 1;\n", i, nodes[i].call);
    puts("default: return 0;\n}\n}");
    puts("#ifdef EX_TEST\nint find(const char *id);\nint ex_tests(void) {\nint errors=0;");
    for (int i = 0; i < steps; ++i)
        puts(tests[i]);
    printf("printf(\"%d tests, %%d failures\\n\",errors);\n", cases);
    puts("return errors;\n}\n#endif");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fputs("usage: contract app.contract > app.h\n", stderr);
        return 2;
    }
    path = argv[1];
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return 1;
    }
    size_t n = fread(source, 1, sizeof source, f);
    if (ferror(f) || n == sizeof source || memchr(source, 0, n)) fail("invalid or oversized source");
    fclose(f);
    // Split once. Replaying a for body must see the same line boundaries.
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
