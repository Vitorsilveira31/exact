// These examples use a closed set of bundled pages. The generated program
// never opens a file or downloads a page in response to an input URL.
static bool browser_module, check_page, article_pane;
static bool page_tag(const char *tag) {
    return tag && ((browser_module && eq(tag, "reference-page")) ||
                   (check_page && eq(tag, "check-page")) ||
                   (article_pane && eq(tag, "article-pane")));
}
static int read_bundle_file(char *buf, int cap, const char *relative) {
    const char *slash = strrchr(path, '/');
    FILE *f = fopen(format("%.*s%s", slash ? (int)(slash - path + 1) : 0, path, relative), "rb");
    if (!f) fail("missing %s", relative);
    int n = (int)fread(buf, 1, cap, f);
    if (!n || n == cap || ferror(f) || memchr(buf, 0, n)) fail("invalid or oversized %s", relative);
    fclose(f);
    buf[n] = 0;
    return n;
}
static void page_grants(void) {
    static char bytes[JSON_BYTES];
    static Document doc;
    const char *needed[] = {"browser.automation", "webview.download", "webview.upload",
                            "webview.snapshot", "webview.inspect"};
    int n = read_bundle_file(bytes, sizeof bytes, "app.json");
    const Json *grants = json_member(json_read(&doc, bytes, n), "grants");
    if (!grants || grants->kind != J_ARRAY) fail("missing page grants");
    for (int i = check_page ? 0 : 1; i < (check_page ? 1 : 5); ++i) {
        const Json *v = grants->first;
        while (v && !eq(json_text(v), needed[i])) v = v->next;
        if (!v) fail("missing grant for %s", needed[i]);
    }
}
static void emit_pages(void) {
    if (!browser_module) return;
    if (check_page == article_pane) fail("expected one local webview module");
    page_grants();
    puts("const char *ex_page_html(const char *path) {");
    puts("if (!path) return \"\";");
    if (check_page) puts("if (equal(path,\"/\")) path=\"/index.html\";");
    const char *files[] = {"index.html", "reference.html", "article.html", "shore.html", "notes.css"};
    for (int i = check_page ? 0 : 1; i < (check_page ? 1 : 5); ++i) {
        static char bytes[65536];
        int n = read_bundle_file(bytes, sizeof bytes, format("pages/%s", files[i]));
        printf("if (equal(path,\"/%s\")) return \"", files[i]);
        for (int k = 0; k < n; ++k) {
            if (k && k % 32 == 0) puts("\""), putchar('"');
            printf("\\%03o", (unsigned char)bytes[k]);
        }
        puts("\";");
    }
    puts("return \"\"; }");
}
static char *page_command(void) {
    need(".");
    char *command = name();
    int count = 1;
    if (check_page) {
        if (eq(command, "type")) count = 3;
        else if (eq(command, "click") || eq(command, "read")) count = 2;
        else fail("unsupported form operation");
    } else if (!eq(command, "focus") && !eq(command, "capture") && !eq(command, "toggle") &&
               !eq(command, "float") && !eq(command, "inspect")) fail("unsupported article operation");
    const char *keys[] = {"target", "selector", "text"};
    char *entries = "";
    need("(");
    for (int k = 0; k < count; ++k) {
        if (k) need(",");
        need(keys[k]);
        need("=");
        entries = format("%s%s", entries, field_init(keys[k], STRING));
    }
    need(")");
    return format("emit_effect(&pending.effects,\"%s\",%s);", command, object_call(entries, count));
}
