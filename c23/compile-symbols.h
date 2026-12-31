// Each loaded file has one canonical path pointer. Keep aliases in the
// importing file so a helper called from an imported function still uses
// its own definitions, even if the caller has a name in common with it.
typedef struct {
    const char *owner;
    char *name;
} LocalName;
typedef struct {
    LocalName local, declared;
} ImportName;
static ImportName import_names[MAX_LINES];
static int import_name_count;

static LocalName resolve_local(char *id) {
    for (int i = 0; i < import_name_count; ++i) {
        ImportName *item = &import_names[i];
        if (item->local.owner == path && eq(item->local.name, id)) return item->declared;
    }
    return (LocalName){path, id};
}

// LLP 1088 D5 reserves words at bindings. Member names such as .some
// remain legal, so this check must stay out of the token reader.
static void check_binding_name(const char *id) {
    static const char *const reserved[] = {
        "when", "if", "else", "for", "in", "match", "case", "as", "fn",
        "and", "or", "not", "true", "false", "none", "some", NULL
    };
    for (int i = 0; reserved[i]; ++i)
        if (eq(id, reserved[i])) fail("syntax-expected-name: '%s' is reserved in Contract. Choose another name.", id);
}

static void declare_import(char *alias, const char *owner, char *id) {
    check_binding_name(alias);
    if (import_name_count == MAX_LINES) fail("too many imported names");
    if (resolve_local(alias).owner != path) fail("duplicate import '%s'", alias);
    import_names[import_name_count++] = (ImportName){{path, alias}, {owner, id}};
}

static void check_local(char *id) {
    if (resolve_local(id).owner != path) fail("declaration conflicts with import '%s'", id);
}
