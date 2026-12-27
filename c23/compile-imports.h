// Sibling Contracts share the compilation unit. Keep each imported source
// alive for later component instantiation and preserve error locations.
enum { IMPORT_LIMIT = 128 };
static struct {
    const char *path;
    bool ready;
} imports[IMPORT_LIMIT];
static int import_count;

static void load_module(const char *file) {
    if (import_count == IMPORT_LIMIT) fail("too many imported files");
    Position outer = position();
    path = file;
    line = 0;
    int index = import_count++;
    imports[index].path = path;
    FILE *f = fopen(path, "rb");
    if (!f) fail("could not open local Contract");
    static char storage[4 << 20];
    static size_t used;
    cursor = storage + used;
    size_t len = fread(cursor, 1, sizeof storage - used, f);
    if (len == sizeof storage - used || ferror(f) || memchr(cursor, 0, len))
        fail("invalid or oversized imports");
    fclose(f);
    used += len + 1;
    limit = cursor + len;
    if (!strncmp(cursor, "\xef\xbb\xbf", 3)) cursor += 3;
    view_arguments(cursor, limit - cursor);
    split_lines(cursor,limit);
    p = NULL;
    next();
    while (!indent && take("use")) module_import();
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

static bool readable_contract(const char *file) {
    FILE *f = fopen(file, "rb");
    if (!f && errno == ENOENT) return false;
    if (!f) fail("cannot read Contract '%s'", file);
    fclose(f);
    return true;
}

static const char *local_path(void) {
    size_t length = directory_length(path);
    const size_t root = directory_length(entry_path);
    if (!take("./")) {
        while (take("../")) {
            if (length <= root) fail("import outside the app");
            --length;
            while (length > root && path[length - 1] != '/') --length;
        }
    }
    char *base = p;
    while (true) {
        char *segment = p;
        while (alpha(*p) || digit(*p) || *p == '-') ++p;
        if (p == segment) fail("invalid import name");
        if (*p != '/') break;
        ++p;
    }
    char *stem = format("%.*s%.*s", (int)length, path, (int)(p - base), base);
    bool deck = caltrain && p - base == 4 && !strncmp(base, "deck", 4);
    need(".contract\"");
    char *file = format("%s.contract", stem);
    if (!take("by")) return file;
    need("platform");
    if (!readable_contract(file)) fail("could not open shared Contract '%s'", file);
    if (target) {
        char *sibling = format("%s.%s.contract", stem, target);
        if (readable_contract(sibling)) return sibling;
    }
    // The headless and native hosts without a page renderer display the
    // same accessible Contract card as the original Android host.
    if (deck && !web_target) return format("%s.android.contract", stem);
    return file;
}

static bool declares(const char *file, char *id) {
    if (style_class((LocalName){file, id})) return true;
    for (int i = 0; i < shape_count; ++i)
        if (shapes[i].owner == file && eq(shapes[i].name, id)) return true;
    for (int i = 0; i < component_count; ++i)
        if (components[i].at.path == file && eq(components[i].id, id)) return true;
    for (int i = 0; i < function_count; ++i)
        if (functions[i].owner == file && eq(functions[i].name, id)) return true;
    return false;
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
    const char *file = content ? content_path() : local_path();
    if (eq(file, entry_path)) fail("circular local import");
    int j = 0;
    while (j < import_count && !eq(imports[j].path, file)) ++j;
    if (j == import_count) load_module(file);
    else if (!imports[j].ready) fail("circular local import");
    file = imports[j].path;
    for (int i = 0; i < n; ++i) {
        if (!declares(file, names[i])) fail("missing local export '%s' in %s", names[i], file);
        declare_import(aliases[i], file, names[i]);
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
