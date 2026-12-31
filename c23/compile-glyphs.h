// Emit only the symbol assets used by this app.
// Use the same role precedence as kernel/schema/build/names.rs.
static const Json *symbol_table(void) {
    static Document schema;
    static const Json *rows;
    if (!rows) rows=kernel_array(&schema,"symbols");
    return rows;
}

static const Json *apple_symbol(const char *name) {
    for (const Json *row=symbol_table()->first;row;row=row->next)
        if (eq(name,json_text(json_item(row,1)))) return row;
    return NULL;
}

static char symbol_separator(char c) {
    return c=='.' || c=='_' ? '-' : c;
}

static bool symbol_spelling(const char *name,const char *key) {
    while (*name && symbol_separator(*name)==symbol_separator(*key)) {
        ++name;
        ++key;
    }
    return !*name && !*key;
}

static const Json *symbol_role(const char *name) {
    if (!strncmp(name,"sf/",3)) return apple_symbol(name+3);
    const Json *rows=symbol_table()->first;
    for (int field=0;field<2;++field)
        for (const Json *row=rows;row;row=row->next)
            if (symbol_spelling(name,json_text(json_item(row,field)))) return row;
    static Document schema;
    static const Json *aliases;
    if (!aliases) aliases=kernel_array(&schema,"symbolAliases");
    for (const Json *alias=aliases->first;alias;alias=alias->next) {
        if (!symbol_spelling(name,json_text(json_item(alias,0)))) continue;
        const char *role=json_text(json_item(alias,1));
        for (const Json *row=rows;row;row=row->next)
            if (eq(role,json_text(json_item(row,0)))) return row;
    }
    return NULL;
}

// A state initializer or action can provide the source of a computed
// image. Remember symbol literals in expressions without reading files.
static const char *glyph_choices[MAX_LINES];
static int glyph_choice_count;

static void collect_glyph(const char *code) {
    char value[CAP];
    if (!decoded_bytes(code,value) || strncmp(value,"symbol:",7)) return;
    for (int j=0;j<glyph_choice_count;++j) if (eq(glyph_choices[j],code)) return;
    if (glyph_choice_count==MAX_LINES) fail("too many symbol choices");
    glyph_choices[glyph_choice_count++]=code;
}

static void attach_glyph(const char *node,const char *code,bool changing) {
    char value[CAP];
    if (!decoded_bytes(code,value) || strncmp(value,"symbol:",7)) return;
    if (apple_target) {
        const char *name = value+7;
        if (!strncmp(name, "sf/", 3)) name += 3;
        else {
            const Json *symbol = symbol_role(name);
            if (!symbol) return;
            name = json_text(json_item(symbol, 1));
        }
        if (!*name) return;
        if (changing) printf("if(equal(image->text,%s)){image->icon=image->text;\n",code);
        int length = (int)strlen(name);
        printf("%s.asset=(const unsigned char *)%s;%s.asset_size=%d;\n",
               node, data_string(name, length), node, length);
        if (changing) puts("return;}");
        return;
    }
    const Json *row=symbol_role(value+7);
    if (!row) return;
    const char *role=json_text(json_item(row,0));
    const char *data=json_text(json_item(row,2));
    size_t n=strlen(role);
    bool filled=n>=5 && eq(role+n-5,"-fill");
    static Document schema;
    static const Json *glyphs;
    if (!glyphs) glyphs=kernel_array(&schema,"symbolGlyphs");
    for (const Json *art=glyphs->first;art;art=art->next) {
        if (!eq(role,json_text(json_item(art,0))) || !eq("material",json_text(json_item(art,1)))) continue;
        data=json_text(json_item(art,2));
        filled=json_item(art,3)->number!=0;
        break;
    }
    // Symbol assets have a fill flag followed by the UTF-8 path in a 24-unit box.
    if (changing) printf("if(equal(image->text,%s)){image->icon=image->text;\n",code);
    printf("{static const unsigned char glyph[]={%d",filled);
    for (const unsigned char *q=(const unsigned char *)data;*q;++q) printf(",%u",(unsigned)*q);
    printf("};%s.asset=glyph;%s.asset_size=sizeof glyph;}\n",node,node);
    if (changing) puts("return;}");
}

static bool emit_glyph_choices(void) {
    if (!modern || !glyph_choice_count) return false;
    for (int i=0;i<count;++i) {
        const Node *n=&nodes[i];
        if (n->icon || n->asset || !n->tag || !eq(n->tag,"image")) continue;
        puts("static void select_glyph(Node *image) { (void)image;");
        for (int j=0;j<glyph_choice_count;++j) attach_glyph("(*image)",glyph_choices[j],true);
        puts("}");
        return true;
    }
    return false;
}
