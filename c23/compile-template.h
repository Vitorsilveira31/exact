// Interpolation shares the parser for ordinary Contract expressions.
static const char *web_font_template;
static void check_font_slot(const char *hole, Expr value);
static Expr template_string(void) {
    bool math=p==web_font_template;
    char *s = literal('`');
    // Each nested join appends to its own result, so a template needs
    // just one output buffer in addition to the individual expressions.
    char *out = *p=='`' ? NULL : buffer();
    while (*p != '`') {
        const char *hole=p;
        need("${");
        Expr x = expression(0);
        need("}");
        if (math) check_font_slot(hole,x);
        if (x.type >= LIST && !vocabulary(x.type)) fail("cannot interpolate a collection or record");
        char *v = x.code;
        if (x.type == NUMBER) v = format("decimal(%s,%s)", buffer(), v);
        if (x.type == BOOL) v = format("(%s?\"true\":\"false\")", v);
        s = format("join(%s,%s,%s)",out,s,v);
        char *tail = literal('`');
        if (!eq(tail, "\"\"")) s = format("join(%s,%s,%s)",out,s,tail);
    }
    ++p;
    return (Expr){STRING, s};
}
