// Lower the Unicode functions only after the app's own functions have
// resolved. Grapheme is an implicit record name only in a program using it.
static bool prefixes_used, accents_used, normalize_used;
static bool locale_used, element_lang_used;
static int grapheme_lists;
static Type grapheme_type;
static Expr scalar_length(void) {
    need("."); need("from"); need("(");
    char *text=as(expression(0),STRING);
    need(")"); need("."); need("length");
    return (Expr){NUMBER,format("scalar_count(%s)",text)};
}
static Expr unicode_call(char *id) {
    if (eq(id,"canonicalLocale") || eq(id,"langOf")) {
        char *text=as(expression(0),STRING);
        need(")");
        if (eq(id,"langOf")) {
            if (!geometry_action()) fail("langOf requires an action");
            element_lang_used=true;
            return (Expr){STRING,format("element_lang(%s)",text)};
        }
        locale_used=true;
        return (Expr){STRING,format("canonical_locale(%s,%s)",buffer(),text)};
    }
    bool prefix=eq(id,"firstGraphemes"), parts=eq(id,"graphemes");
    bool fold=eq(id,"foldAccents");
    if (!prefix && !parts && !fold && !eq(id,"isIdeographic")) fail("unknown function '%s'",id);
    char *text=as(expression(0),STRING);
    if (prefix) {
        prefixes_used=true;
        need(",");
        char *start=p;
        take("-");
        space();
        if (digit(*p)) {
            double literal=strtod(number_literal(),NULL);
            if (take(")") && literal<0x1p52 && (long long)literal!=literal)
                fail("firstGraphemes requires a whole number literal");
        }
        p=start;
        char *n=as(expression(0),NUMBER);
        need(")");
        return (Expr){STRING,format("first_graphemes(%s,%s,%s)",buffer(),text,n)};
    }
    need(")");
    if (parts) {
        if (!grapheme_type) {
            for (int i=0;i<shape_count;++i)
                if (eq(shapes[i].name,"Grapheme")) fail("duplicate shape Grapheme");
            if (shape_count==MAX_SHAPES) fail("too many shapes");
            shapes[shape_count]=(Shape){.name="Grapheme",.count=2,
                .fields={"segment","index"},.types={STRING,NUMBER}};
            grapheme_type=(Type)(RECORD+shape_count++);
            if (projected_strings<256) projected_strings=256;
        }
        return (Expr){grapheme_type|ARRAY,format("grapheme_rows(&clusters[%d],%s)",grapheme_lists++,text)};
    }
    accents_used=true;
    if (fold) return (Expr){STRING,format("fold_accents(%s,%s)",buffer(),text)};
    return (Expr){BOOL,format("is_ideographic(%s)",text)};
}

static char *normalize_method(char *text) {
    need("(");
    int form=0;
    if (!take(")")) {
        if (take("\"NFC\"")) form=0;
        else if (take("\"NFD\"")) form=1;
        else if (take("\"NFKC\"")) form=2;
        else if (take("\"NFKD\"")) form=3;
        else fail("normalize expects NFC, NFD, NFKC or NFKD written as a literal");
        need(")");
    }
    normalize_used=true;
    return format("normalize_text(%s,%s,%d)",buffer(),text,form);
}
