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

static void declare_import(char *alias, const char *owner, char *id) {
    if (import_name_count == MAX_LINES) fail("too many imported names");
    if (resolve_local(alias).owner != path) fail("duplicate import '%s'", alias);
    import_names[import_name_count++] = (ImportName){{path, alias}, {owner, id}};
}

static void check_local(char *id) {
    if (resolve_local(id).owner != path) fail("declaration conflicts with import '%s'", id);
}
