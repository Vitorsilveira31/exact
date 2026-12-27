// Link kinds are data. Only identifiers, scheme names and the three
// admitted roles can enter the JSON passed to the Markdown reader.
typedef struct {
    const char *owner;
    char *id, *scheme, *role;
} LinkAtom;
static LinkAtom link_atoms[MAX_LINES];
static int link_count;

static LinkAtom *link_atom(const char *id) {
    for (int i=0;i<link_count;++i)
        if (link_atoms[i].owner==path && eq(id,link_atoms[i].id)) return &link_atoms[i];
    return NULL;
}

static void atom_decl(void) {
    char *id=name();
    if (link_atom(id)) fail("duplicate atom '%s'",id);
    if (link_count==MAX_LINES) fail("too many atoms");
    LinkAtom *spec=&link_atoms[link_count++];
    *spec=(LinkAtom){.id=id,.owner=path};
    while (!end()) {
        char *key=name(), value[CAP];
        need("=");
        if (!decoded_bytes(string(),value)) fail("expected a literal atom property");
        if (eq(key,"role")) {
            if (spec->role) fail("duplicate atom role");
            if (!eq(value,"button") && !eq(value,"link") && !eq(value,"none"))
                fail("expected atom role button, link or none");
            spec->role=format("%s",value);
        } else if (eq(key,"link")) {
            if (spec->scheme) fail("duplicate atom link");
            if (!eq(value,"relative")) {
                char *s=value;
                if (!isalpha((unsigned char)*s)) fail("expected a link scheme");
                while (isalnum((unsigned char)*s) || *s=='+' || *s=='-' || *s=='.') {
                    *s=(char)tolower((unsigned char)*s);
                    ++s;
                }
                if (!eq(s,":")) fail("expected a link scheme ending in ':'");
            }
            spec->scheme=format("%s",value);
        } else fail("unsupported atom property '%s'",key);
    }
    if (!spec->scheme) fail("expected a link scheme for atom '%s'",id);
    if (!spec->role) spec->role="button";
    next();
}

static void bind_link_atoms(Node *n) {
    if (n->kind!=EX_TEXT) fail("link atoms require text");
    if (style_value(n,"atoms")) fail("duplicate atoms");
    need("=");
    char ids[CAP];
    if (!decoded_bytes(string(),ids)) fail("expected an atom list");
    char *table="[";
    const char *space=" \t\n\r\f\v";
    char *schemes[CAP/2];
    int entries=0;
    for (char *s=ids;*s;) {
        s+=strspn(s,space);
        if (!*s) break;
        char *end=s+strcspn(s,space);
        if (*end) *end++=0;
        LinkAtom *spec=link_atom(s);
        if (!spec) fail("unknown atom '%s'",s);
        for (int i=0;i<entries;++i)
            if (eq(schemes[i],spec->scheme)) fail("duplicate atom link '%s'",spec->scheme);
        table=format("%s%s{\"name\":\"%s\",\"link\":\"%s\",\"role\":\"%s\"}",
                     table,entries ? "," : "",spec->id,spec->scheme,spec->role);
        schemes[entries++]=spec->scheme;
        s=end;
    }
    if (!entries) fail("expected a nonempty atom list");
    table=format("%s]",table);
    if (strlen(table)>=CAP) fail("atom list too large");
    put_style(n,"atoms",data_string(table,(int)strlen(table)));
}

static void check_link_atoms(const Node *n) {
    if (!style_value(n,"atoms")) {
        if (n->control_event[8]) fail("atompress needs atoms on the same text");
        return;
    }
    char markup[CAP];
    if (!decoded_bytes(style_value(n,"markup"),markup) || !eq(markup,"markdown"))
        fail("link atoms need Markdown");
}
