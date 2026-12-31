#define EX_JSON_READER
#define equal eq
static int nav_hex(unsigned char c) {
    return isxdigit(c) ? (digit(c) ? c - '0' : tolower(c) - 'a' + 10) : -1;
}
#include "json.h"
#undef equal
#undef EX_JSON_READER

// Use the application's declared providers regardless of import order or spelling.
static const Json *manifest;
static bool reporter_package, location_package, camera_package;
static const char *package_name(const Json *packages, const Json *item);
static bool manifest_package(const char *id) {
    const Json *packages = json_member(manifest, "packages");
    for (const Json *item = packages ? packages->first : NULL; item; item = item->next)
        if (eq(package_name(packages, item), id)) return true;
    return false;
}
static void read_manifest(void) {
    const char *file = strrchr(path, '/');
    file = file ? file + 1 : path;
    if (!eq(file, "app.contract")) return;
    char *filename = format("%.*sapp.json", (int)(file - path), path);
    FILE *f = fopen(filename, "rb");
    if (!f && errno == ENOENT) return;
    if (!f) fail("cannot read %s", filename);
    static Document config;
    int length = (int)fread(config.bytes, 1, sizeof config.bytes, f);
    if (ferror(f)) fail("cannot read %s", filename);
    fclose(f);
    manifest = json_read(&config, config.bytes, length);
    if (!manifest || manifest->kind != J_OBJECT) fail("invalid or oversized %s", filename);
    location_package = manifest_package("@exact/location");
    reporter_package = manifest_package("local/reporter");
    camera_package = manifest_package("local/camera");
}

typedef struct {
    const char *id;
    int arity;
    bool list;
} ModuleQuery;

typedef struct {
    const char *binding;
    char *arguments[MAX_ARGS];
    Type result;
} ModuleRead;

static bool module_identifier(void) {
    space();
    if (!alpha(*p)) return false;
    while (part(p)) ++p;
    return true;
}

static void skip_inference_literal(void);
static bool module_query(const ModuleQuery *query, ModuleRead *read) {
    if (!take("(")) return false;
    int arity = 0;
    if (!take(")")) {
        int depth = 0;
        arity = 1;
        if (read) read->arguments[0] = p;
        while (!end()) {
            if (*p == '"' || *p == '`') {
                skip_inference_literal();
                continue;
            }
            if (!depth && *p == ')') break;
            if (!depth && *p == ',') {
                if (arity == MAX_ARGS) return false;
                if (read) read->arguments[arity] = p + 1;
                ++arity;
            }
            if (strchr("([{", *p)) ++depth;
            if (strchr(")]}", *p)) --depth;
            ++p;
        }
        if (!take(")")) return false;
    }
    if (arity != query->arity || !take("as") || !take("shape")) return false;
    if (read) {
        space();
        if (!alpha(*p)) return false;
        Type row = declared_record(resolve_local(name()));
        if (row < RECORD || row >= ARRAY) return false;
        read->result = (Type)(row | (query->list ? ARRAY : 0));
    } else if (!module_identifier()) return false;
    if (query->list) {
        if (!take("[")) return false;
        space();
        while (digit(*p)) ++p;
        if (!take("]")) return false;
    }
    return end();
}

static bool declared_source(const char *id) {
    for (int i = 0; i < source_count; ++i)
        if (eq(sources[i].name, id)) return true;
    return false;
}

// Imports need the candidate interface early. Once declarations are resolved,
// check each projected record in its own namespace and honor local sources.
static unsigned bound_queries(const ModuleQuery *queries, size_t count, ModuleRead *reads) {
    unsigned matched = 0, shadowed = 0;
    bool root = reads != NULL;
    size_t level = 0;
    char *saved = p;
    for (char *row = cursor; row < limit; row += strlen(row) + 1) {
        p = row;
        if (end()) continue;
        size_t depth = (size_t)(p - row);
        if (!root) {
            if (!depth && take("component")) root = true;
            else if (!depth && take("source")) {
                for (size_t i = 0; i < count; ++i)
                    if (take(queries[i].id)) {
                        shadowed |= 1u << i;
                        break;
                    }
            }
            continue;
        }
        if (!depth) break;
        if (!level) level = depth;
        if (depth != level) continue;
        if (take("view")) break;
        if (!take("resource")) continue;
        space();
        char *binding = p;
        if (!module_identifier() || !take("=")) continue;
        for (size_t i = 0; i < count; ++i) {
            if (!take(queries[i].id)) continue;
            ModuleRead read = {0};
            if (!declared_source(queries[i].id) && module_query(&queries[i], reads ? &read : NULL)) {
                matched |= 1u << i;
                if (reads) {
                    p = binding;
                    read.binding = name();
                    reads[i] = read;
                }
            }
            break;
        }
    }
    p = saved;
    return matched & ~shadowed;
}

static const ModuleQuery schedule_queries[] = {
    {"defaultLocation", 0, false}, {"station", 2, false}, {"board", 3, true},
    {"nearest", 2, true}, {"stations", 1, true}, {"search", 2, true},
};

static bool schedule_reply(size_t op, Type result);
static bool reads_location(char *arg, const char *binding) {
    char *saved = p;
    p = arg;
    bool matches = take(binding) && (take(",") || take(")"));
    p = saved;
    return matches;
}

// Only a complete literal has a known scalar type here. The expression
// parser checks computed arguments once component state is in scope.
static bool schedule_input(char *arg, Type expected) {
    char *saved = p;
    p = arg;
    space();
    Type literal = OPEN_VALUE;
    if (*p == '"' || *p == '`') {
        skip_inference_literal();
        literal = STRING;
    } else if (take("true") || take("false")) literal = BOOL;
    else if (digit(*p) || (*p == '-' && digit(p[1]))) {
        (void)strtod(p, &p);
        literal = NUMBER;
    }
    bool valid = literal == OPEN_VALUE || literal == expected || !(take(",") || take(")"));
    p = saved;
    return valid;
}

static bool bind_schedule_queries(bool typed) {
    enum { count = sizeof schedule_queries / sizeof *schedule_queries };
    ModuleRead reads[count] = {0};
    unsigned matched = bound_queries(schedule_queries, count, typed ? reads : NULL);
    if (!(matched & 1u) || !(matched & ~1u)) return false;
    if (!typed) return true;
    if (!schedule_reply(0, reads[0].result)) return false;
    for (size_t i = 1; i < count; ++i) {
        if (!reads[i].binding || !schedule_reply(i, reads[i].result)) continue;
        const char *op = schedule_queries[i].id;
        char **args = reads[i].arguments;
        if (eq(op, "board")) {
            if (schedule_input(args[0], STRING) && schedule_input(args[1], STRING) &&
                schedule_input(args[2], NUMBER)) return true;
            continue;
        }
        int origin = eq(op, "station") || eq(op, "search") ? 1 : 0;
        if (!reads_location(args[origin], reads[0].binding)) continue;
        if (origin && !schedule_input(args[0], STRING)) continue;
        if (eq(op, "nearest") && !schedule_input(args[1], NUMBER)) continue;
        return true;
    }
    return false;
}
static bool bind_duo_queries(bool typed);
static void select_module_providers(void) {
    const Json *module = json_member(json_member(manifest, "rust"), "module");
    const Json *package = json_member(module, "package");
    if (!package || package->kind != J_STRING || !*json_text(package)) return;
    caltrain = bind_schedule_queries(false);
    duo = bind_duo_queries(false);
}

static void confirm_module_providers(void) {
    if (caltrain) caltrain = bind_schedule_queries(true);
    if (duo) duo = bind_duo_queries(true);
}
