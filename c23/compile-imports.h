// Sibling Contracts share the compilation unit. Keep each imported source
// alive for later component instantiation and preserve error locations.
enum { IMPORT_LIMIT = 128 };
static struct {
    const char *path;
    Position start;
    bool ready;
} imports[IMPORT_LIMIT];
static int import_count;

static void open_module(const char *file, bool keep) {
    path = file;
    line = 0;
    FILE *f = fopen(path, "rb");
    if (!f) fail("[contract-use-unreadable] could not open %s Contract", keep ? "local" : "shared");
    static char storage[4 << 20];
    static size_t used;
    cursor = storage + used;
    size_t len = fread(cursor, 1, sizeof storage - used, f);
    if (len == sizeof storage - used || ferror(f) || memchr(cursor, 0, len))
        fail("invalid or oversized imports");
    fclose(f);
    cursor[len] = 0;
    if (keep) used += len + 1;
    limit = cursor + len;
    if (!strncmp(cursor, "\xef\xbb\xbf", 3)) cursor += 3;
    view_arguments(cursor, limit - cursor);
    split_lines(cursor,limit);
    p = NULL;
    next();
}

static void load_module(const char *file) {
    if (import_count == IMPORT_LIMIT) fail("too many imported files");
    Position outer = position();
    int index = import_count++;
    imports[index].path = file;
    open_module(file, true);
    imports[index].start = position();
    while (!indent && take("use")) module_import(false);
    while (!indent) {
        if (take("shape")) shape_decl(false);
        else if (take("type")) shape_decl(true);
        else if (take("enum")) variant_decl();
        else if (take("assert")) pure_assertion();
        else if (take("style")) style_decl();
        else if (take("fn")) function();
        else if (take("source")) source_decl();
        else break;
    }
    if (indent >= 0) {
        if (indent || strncmp(p, "component ", 10)) fail("unsupported local declaration");
        index_components();
    }
    imports[index].ready = true;
    restore(outer);
}

static const char *entry_path;
static size_t directory_length(const char *file) {
    const char *slash = strrchr(file, '/');
    return slash ? (size_t)(slash + 1 - file) : 0;
}

static const char *import_label(const char *file) {
    size_t root = directory_length(entry_path);
    return strncmp(file, entry_path, root) ? file : file + root;
}

static void import_cycle(const char *file) {
    const char *chain = import_label(entry_path);
    for (int i = 0; i < import_count; ++i)
        if (!imports[i].ready) chain = format("%s -> %s", chain, import_label(imports[i].path));
    fail("[contract-use-cycle] circular local import: %s -> %s", chain, import_label(file));
}

// A directory before ".." must exist. Resolve it before looking in the
// module cache so the same type keeps its identity across import paths.
#if defined(__GLIBC__) && !defined(__USE_XOPEN_EXTENDED)
extern char *realpath(const char *, char *);
#endif
static char *import_directory(const char *dir) {
#ifdef _WIN32
    char *resolved = _fullpath(NULL, dir, 0);
    if (resolved)
        for (char *q = resolved; *q; ++q) if (*q == '\\') *q = '/';
    return resolved;
#else
    return realpath(dir, NULL);
#endif
}

static char *resolve_parent_segments(const char *stem) {
    size_t root = directory_length(entry_path), length = directory_length(stem);
    char *base = import_directory(format("%.*s.", (int)root, entry_path));
    char *dir = import_directory(format("%.*s.", (int)length, stem));
    if (!base || !dir) fail("[contract-use-unreadable] could not resolve local Contract directory");
    size_t n = strlen(base);
    if (strncmp(dir, base, n) || (base[n-1] != '/' && dir[n] && dir[n] != '/'))
        fail("[contract-use-path] import outside the app");
    char *tail = dir + n;
    if (*tail == '/') ++tail;
    char *result = format("%.*s%s%s%s", (int)root, entry_path, tail, *tail ? "/" : "", stem + length);
    free(base);
    free(dir);
    return result;
}

static bool readable_contract(const char *file) {
    FILE *f = fopen(file, "rb");
    if (!f && errno == ENOENT) return false;
    if (!f) fail("cannot read Contract '%s'", file);
    fclose(f);
    return true;
}

enum { IMPORT_COMPONENT = 1, IMPORT_STYLE = 2, IMPORT_TYPE = 4, IMPORT_FN = 8, IMPORT_ENUM = 16 };

static int shared_declaration(void) {
    if (take("component")) return IMPORT_COMPONENT;
    if (take("style")) return IMPORT_STYLE;
    if (take("type") || take("shape")) return IMPORT_TYPE;
    if (take("fn")) return IMPORT_FN;
    if (take("enum")) return IMPORT_ENUM;
    return 0;
}

// Compare declarations as written. The shared file's imports are not loaded,
// so resolving its types against the selected file would change the interface.
typedef struct {
    const char *name, *type;
    bool fallback;
} InterfaceField;
typedef struct InterfaceSignature {
    struct InterfaceSignature *next;
    int kind, count;
    InterfaceField fields[MAX_FIELDS];
    const char *result, *binding;
    bool slot;
} InterfaceSignature;

// Separators in nested types, callback arguments and default values belong
// to the expression. Only the presence of a default is part of the interface.
static char *interface_text(const char *stops, bool type) {
    space();
    char *start = p;
    int nested = 0;
    while (*p && strncmp(p, "//", 2)) {
        if (!nested && strchr(stops, *p)) break;
        if (*p=='"' || *p=='`') {
            skip_inference_literal();
            continue;
        }
        if (strchr("([{", *p) || (type && *p=='<')) ++nested;
        if (strchr(")]}", *p) || (type && *p=='>')) --nested;
        ++p;
    }
    if (start==p || nested) fail("[contract-use-interface] expected a complete declaration");
    if (!type) return NULL;
    char *text = format("%.*s", (int)(p-start), start), *out = text;
    char quote = 0;
    for (char *s=text; *s; ++s) {
        if (quote) {
            if (*s==quote) quote=0;
            else if (*s=='\\' && s[1]) *out++=*s++;
        } else if (*s=='"' || *s=='`') quote=*s;
        else if (*s==' ' || *s=='\t') continue;
        else if (*s==')' && out>text && out[-1]==',') --out;
        *out++=*s;
    }
    *out=0;
    return text;
}

static const char *interface_type(void) {
    char *start = p;
    if (take("action") && take("(")) {
        enter();
        char *args = "";
        while (!take(")")) {
            char *at = p;
            name();
            if (!take(":")) p=at;
            const char *type = interface_type();
            args=format("%s%s%s", args, *args ? "," : "", type);
            if (!take(",")) {
                need(")");
                break;
            }
        }
        --depth;
        return format("action(%s)",args);
    }
    p=start;
    char *type = interface_text(",)}=:", true);
    if (!strncmp(type,"Id<",3)) {
        char *carrier = strstr(type,",string>");
        if (carrier) {
            const char *rest = carrier + strlen(",string");
            memmove(carrier, rest, strlen(rest)+1);
        }
    }
    size_t n = strlen(type);
    if (n && type[n-1]=='?') return format("option<%.*s>",(int)n-1,type);
    return type;
}

static InterfaceField *interface_field(InterfaceSignature *s) {
    if (s->count==MAX_FIELDS) fail("too many interface members");
    return &s->fields[s->count++];
}

static void interface_parameter(InterfaceSignature *s) {
    InterfaceField *f = interface_field(s);
    f->name = name();
    f->type = take(":") ? interface_type() : "";
    f->fallback = take("=");
    if (f->fallback) interface_text(",)}", false);
}

static void component_interface(InterfaceSignature *s) {
    int member = block(0);
    while (indent==member && !take("view")) {
        bool props = take("props");
        bool slot = !props && take("slot");
        if (slot) s->slot=true;
        if (!slot && !props && take("bind")) s->binding=interface_text("",true);
        skip_line();
        while (indent>member) {
            if (props) interface_parameter(s);
            if (slot) {
                InterfaceField *f = interface_field(s);
                f->name = format("@%s",name());
                f->type = "";
                f->fallback = true;
            }
            skip_line();
        }
    }
}

static void read_signature(InterfaceSignature *s, int kind) {
    Position start = position();
    s->kind = kind;
    if (kind==IMPORT_TYPE) {
        bool object = take("=");
        if (object) need("{");
        if (end()) next();
        while (indent>=0 && (object || indent>0) && !take("}")) {
            interface_parameter(s);
            take(",");
            if (end()) next();
        }
    } else if (kind==IMPORT_ENUM) {
        need("=");
        if (end()) next();
        for (;;) {
            take("|");
            space();
            InterfaceField *f = interface_field(s);
            f->name = *p=='"' ? string() : interface_text("|",true);
            f->type = "";
            if (!end()) continue;
            next();
            if (indent<=0) break;
        }
    } else {
        if (take("(")) {
            while (!take(")")) {
                interface_parameter(s);
                if (!take(",")) {
                    need(")");
                    break;
                }
            }
        }
        if (kind==IMPORT_FN) {
            if (!take("->")) need(":");
            s->result = interface_type();
        } else if (kind==IMPORT_COMPONENT) component_interface(s);
    }
    restore(start);
}

static void verify_signature(const char *id, const InterfaceSignature *want, const InterfaceSignature *have) {
    bool props = want->kind==IMPORT_COMPONENT;
    if (!props && want->count!=have->count)
        fail("[contract-use-interface] '%s' needs the same number of parameters, fields or variants",id);
    if (want->result && (!have->result || !eq(want->result,have->result)))
        fail("[contract-use-interface] '%s' must return %s",id,want->result);
    if (want->binding && (!have->binding || !eq(want->binding,have->binding)))
        fail("[contract-use-interface] '%s' needs bind %s",id,want->binding);
    if (want->slot && !have->slot)
        fail("[contract-use-interface] '%s' needs its shared slot",id);
    bool matched[MAX_FIELDS]={0};
    for (int i=0; i<want->count; ++i) {
        const InterfaceField *a = &want->fields[i];
        int j=i;
        if (props) {
            j=0;
            while (j<have->count && !eq(a->name,have->fields[j].name)) ++j;
        }
        if (j>=have->count || matched[j] || !eq(a->name,have->fields[j].name))
            fail("[contract-use-interface] match the shared declaration of '%s' in '%s'",a->name,id);
        const InterfaceField *b = &have->fields[j];
        if (!eq(a->type,b->type))
            fail("[contract-use-interface] '%s' in '%s' must have type %s",a->name,id,a->type);
        if (a->fallback!=b->fallback && (!props || a->fallback))
            fail("[contract-use-interface] match the default requirement for '%s' in '%s'",a->name,id);
        matched[j]=true;
    }
    for (int j=0; j<have->count; ++j)
        if (!matched[j] && !have->fields[j].fallback)
            fail("[contract-use-interface] give extra prop '%s' in '%s' a default",have->fields[j].name,id);
}

static void check_selected_signature(Position module, const char *id, InterfaceSignature *wanted) {
    if (!wanted) return;
    Position caller = position();
    restore(module);
    int remaining=0;
    for (InterfaceSignature *s=wanted; s; s=s->next) remaining |= s->kind;
    while (indent>=0 && remaining) {
        int kind = indent ? 0 : shared_declaration();
        if ((remaining & kind) && take(id)) {
            remaining &= ~kind;
            for (InterfaceSignature *s=wanted; s; s=s->next) if (s->kind==kind) {
                InterfaceSignature selected={0};
                read_signature(&selected,kind);
                verify_signature(id,s,&selected);
            }
        }
        skip_line();
    }
    if (remaining) fail("[contract-use-interface] missing declaration of '%s'",id);
    while (wanted) {
        InterfaceSignature *next=wanted->next;
        free(wanted);
        wanted=next;
    }
    restore(caller);
}

typedef struct {
    int kinds;
    InterfaceSignature *signature;
    bool iframe;
    Position frame;
} SharedDeclaration;

// Only the selected module contributes imports (LLP 1091). Native frame
// replacements still need the shared load and message bindings.
static bool platform_interface(const char *file, char **names, int n, SharedDeclaration *expected) {
    Position outer = position();
    bool retain = caltrain && !web_target;
    open_module(file, retain);
    bool frame = false;
    int component = -1;
    int member = 0;
    while (indent >= 0) {
        if (!indent) {
            component = -1;
            member = 0;
            int kind = shared_declaration();
            if (kind) {
                char *id = name();
                for (int i = 0; i < n; ++i) if (eq(id, names[i])) {
                    expected[i].kinds |= kind;
                    InterfaceSignature *s = calloc(1, sizeof *s);
                    if (!s) fail("cannot read platform interface");
                    read_signature(s, kind);
                    s->next = expected[i].signature;
                    expected[i].signature = s;
                    if (kind == IMPORT_COMPONENT) component = i;
                }
            }
        } else if (component >= 0) {
            if (!member) member = indent;
            if (indent == member && take("view") && end()) {
                next();
                if (indent > member && take("iframe")) {
                    frame = true;
                    for (int i = 0; i < n; ++i) if (eq(names[i], names[component])) {
                        expected[i].iframe = true;
                        if (retain) expected[i].frame = position();
                    }
                }
                component = -1;
                continue;
            }
        }
        skip_line();
    }
    restore(outer);
    for (int i = 0; i < n; ++i)
        if (!expected[i].kinds) fail("[contract-use-interface] declare '%s' in %s", names[i], file);
    return frame;
}

static const char *local_path(char **names, int n, SharedDeclaration *expected, const char **fallback) {
    size_t length = directory_length(path);
    const size_t root = directory_length(entry_path);
    if (!strncmp(p, "./", 2)) p += 2;
    else {
        while (!strncmp(p, "../", 3)) {
            p += 3;
            if (length <= root) fail("import outside the app");
            --length;
            while (length > root && path[length - 1] != '/') --length;
        }
    }
    static const char suffix[] = ".contract\"";
    char *base = p;
    bool parents = false;
    while (true) {
        char *segment = p;
        while (alpha(*p) || digit(*p) || *p == '-' || *p == ' ' || (unsigned char)*p >= 128 ||
               (*p == '.' && strncmp(p, suffix, sizeof suffix - 1))) ++p;
        if (*p == '/' && p - segment == 2 && !strncmp(segment, "..", 2)) {
            if (segment == base && length <= root) fail("[contract-use-path] invalid import name outside the app");
            parents = true;
        } else if (p == segment || (*p == '/' && (p[-1] == '.' || p[-1] == ' ')))
            fail("[contract-use-path] invalid import name");
        if (*p != '/') break;
        ++p;
    }
    char *stem = format("%.*s%.*s", (int)length, path, (int)(p - base), base);
    need(suffix);
    if (parents) stem = resolve_parent_segments(stem);
    char *file = format("%s.contract", stem);
    if (!take("by")) return file;
    need("platform");
    char *sibling = target ? format("%s.%s.contract", stem, target) : NULL;
    bool selected = sibling && readable_contract(sibling);
    if (!selected && target && !eq(target, "linux") && !eq(target, "windows")) return file;
    bool frame = platform_interface(file, names, n, expected);
    if (selected) return sibling;
    // Hosts without a page renderer can use the Android replacement for
    // the iframe. Other exports still come from the shared module.
    if (frame) {
        char *native = format("%s.android.contract", stem);
        if (readable_contract(native)) *fallback = native;
    }
    return file;
}

static int local_declarations(const char *file, char *id) {
    int kinds = style_class((LocalName){file, id}) ? IMPORT_STYLE : 0;
    for (int i = 0; i < shape_count; ++i)
        if (shapes[i].owner == file && eq(shapes[i].name, id))
            kinds |= enums[i].name || shapes[i].vocabulary ? IMPORT_ENUM : IMPORT_TYPE;
    for (int i = 0; i < component_count; ++i)
        if (components[i].at.path == file && eq(components[i].id, id)) kinds |= IMPORT_COMPONENT;
    for (int i = 0; i < function_count; ++i)
        if (functions[i].owner == file && eq(functions[i].name, id)) kinds |= IMPORT_FN;
    return kinds;
}

// Resolve the built-in library relative to the compiler, never the app.
// Its declarations use the same parser and prop binding as local imports.
static const char *content_path(void) {
    const char *file="contract/lib/content.contract";
    size_t prefix=directory_length(compiler_path);
    if (prefix) {
        char *path=format("%.*s../../%s",(int)prefix,compiler_path,file);
        if (readable_contract(path)) return path;
    }
    char *path=format("../%s",file);
    return readable_contract(path) ? path : file;
}
static void import_local(char **names, char **aliases, int n, bool content) {
    SharedDeclaration expected[MAX_FIELDS] = {0};
    const char *fallback = NULL;
    const char *source = content ? content_path() : local_path(names, n, expected, &fallback);
    for (int i = 0; i < n; ++i) {
        const char *file = fallback && expected[i].iframe ? fallback : source;
        if (eq(file, entry_path)) import_cycle(file);
        int j = 0;
        while (j < import_count && !eq(imports[j].path, file)) ++j;
        if (j == import_count) load_module(file);
        else if (!imports[j].ready) import_cycle(file);
        file = imports[j].path;
        // A use can name another file's own import. Bind the original
        // declaration, keeping the intermediate alias local to its file.
        const char *caller = path;
        path = file;
        LocalName binding = resolve_local(names[i]);
        path = caller;
        int kinds = local_declarations(binding.owner, binding.name);
        if (!kinds) fail("[%s] missing local export '%s' in %s",
                         expected[i].kinds ? "contract-use-interface" : "contract-use-unknown", names[i], file);
        if ((kinds & expected[i].kinds) != expected[i].kinds)
            fail("[contract-use-interface] match the shared declaration of '%s' in %s", names[i], file);
        check_selected_signature(imports[j].start, names[i], expected[i].signature);
        if (expected[i].frame.p)
            for (int k = 0; k < component_count; ++k)
                if (components[k].at.path == file && eq(components[k].id, names[i]))
                    components[k].frame = expected[i].frame;
        declare_import(aliases[i], binding.owner, binding.name);
    }
    next();
}

static struct {
    char *name, *target;
} tool_decls[64];
static int tool_count;
static void tool_decl(void) {
    if (tool_count == 64) fail("too many tools");
    tool_decls[tool_count].name = name();
    need("writes");
    string();
    need("=");
    tool_decls[tool_count++].target = name();
    next();
}
static void emit_tools(void) {
    if (!tool_count) return;
    puts("#define EX_TOOLS 1\nstatic int tool_action(const char *key){");
    for (int j = 0; j < tool_count; ++j) {
        Action *a = find_action(tool_decls[j].target);
        if (!a || a->count) fail("expected a tool action with no parameters");
        printf("if(equal(key,\"%s\")){act%td();return 1;}\n", tool_decls[j].name, a - actions);
    }
    puts("return 0;}");
}
