// Optional host admission checks. --target also builds C23 extensions
// such as Return on Web, so its accepted language stays independent.
static void select_target(const char *name, bool check) {
    const char *hosts[]={"web","linux","android","windows","ios","macos",NULL};
    for (int i=0; hosts[i]; ++i)
        if (eq(name,hosts[i])) target=hosts[i];
    if (!target || !check) return;
    check_only=true;
    // Some checks run in the emitter. Always execute those, including
    // failures after the first macro, without exposing a partial header.
#ifdef _WIN32
    const char *sink="NUL";
#else
    const char *sink="/dev/null";
#endif
    if (!freopen(sink,"w",stdout)) {
        perror("contract --check");
        exit(2);
    }
}

static void check_target_service(const char *operation) {
    if (eq(target,"linux") && eq(operation,"geolocationPermission"))
        fail("[contract-module-target-unsupported] @exact/location (geolocationPermission) on Linux");
}

static void check_target_modules(void) {
    // Also reject an unsupported package left in the manifest when
    // there are no service sites.
    if (eq(target,"linux") && location_package)
        fail("[contract-module-target-unsupported] @exact/location on Linux");
}

// Rust's http::uri::Authority admits URI characters, bracketed literals
// (including IPv6 zone identifiers), and an optional u16 port. The Linux
// host additionally disallows userinfo and non-loopback plain HTTP.
static bool linux_authority(const char *host, const char *end, bool tls) {
    const char *name_end=end, *port=NULL;
    bool bracket=false, closed=false;
    int colons=0;
    for (const char *q=host; q<end; ++q) {
        if (*q=='[') {
            if (bracket || closed) return false;
            bracket=true;
        } else if (*q==']') {
            if (!bracket) return false;
            bracket=false;
            closed=true;
            if (*host=='[') name_end=q+1;
            colons=0;
        } else if (*q==':') {
            if (++colons>8) return false;
            if (*host!='[' && name_end==end) name_end=q;
            port=q+1;
        } else if (!isalnum((unsigned char)*q) && !strchr("-._~!$&'()*+,;=",*q) &&
                   !(bracket && *q=='%')) return false;
    }
    if (bracket || colons>1 || name_end==host) return false;
    if (!tls && !(name_end-host==9 && !strncmp(host,"127.0.0.1",9)) &&
        !(name_end-host==5 && !strncmp(host,"[::1]",5))) return false;
    if (name_end==end) return true;
    if (!port || port==end) return false;
    if (*port=='+' && ++port==end) return false;
    int number=0;
    for (; port<end; ++port) {
        if (!digit(*port)) return false;
        number=number*10+*port-'0';
        if (number>65535) return false;
    }
    return true;
}

// host/linux/api/src/remote.rs: read_url and web_link. A literal link
// may have a fragment; a source address cannot. Query and path arguments
// must never contribute to the authority.
static bool linux_address(const char *url, bool link) {
    bool tls=!strncmp(url,"https://",8);
    if (!tls && (link || strncmp(url,"http://",7))) return false;
    const char *host=url+(tls ? 8 : 7);
    const char *base_end=url+strcspn(url,"#");
    if ((!link && *base_end) || memchr(url,'\\',(size_t)(base_end-url))) return false;
    if (link)
        for (const unsigned char *q=(const unsigned char *)url; *q; ++q)
            if (*q<32 || *q==127 || (*q==194 && q[1]>=128 && q[1]<=159)) return false;
    return linux_authority(host,host+strcspn(host,"/?#"),tls);
}

static void check_target_node(const Node *n, int node_line) {
    // Attributes and class defaults are resolved after advancing past
    // the opening element. Report its line, not that of the first child.
    int next_line=line;
    line=node_line;
    char value[CAP];
    const char *presses=style_value(n,"-exact-return-presses");
    if (presses && !eq(target,"ios") && !eq(target,"macos")) {
        if (decoded_bytes(presses,value) && eq(value,"default"))
            fail("%s does not support -exact-return-presses=\"default\"",target);
        if (!eq(target,"android")) fail("%s does not support -exact-return-presses",target);
    }
    if (eq(target,"linux")) {
        if (style_value(n,"box-shadow")) fail("unsupported Linux style BoxShadow");
        // Like the Linux plan reader, only check direct literals.
        if (!n->svg && decoded_bytes(style_value(n,"href"),value) &&
            !(value[0]=='/' && value[1]!='/') && !linux_address(value,true))
            fail("Linux links must name an in-app path or an HTTPS address");
    }
    line=next_line;
}

// Check each resource or send, not unused declarations. A shared GET
// carrying headers must have only stream readers and no mutation site.
static void check_target_request(const SourceDecl *s, const char *reader) {
    if (!eq(target,"linux") || !s->url_literal) return;
    if (reader && s->post) {
        bool query=false;
        for (int i=0; i<s->count; ++i) query|=eq(s->params[i],"query");
        if (s->patch || !s->json || !query)
            fail("a Linux resource needs GET or a read-only GraphQL POST");
    }
    bool stream=reader && !s->post && json_member(json_member(manifest,"event_streams"),reader);
    char url[CAP];
    if (((s->accept_json || s->header_count) && !stream) ||
        !decoded_bytes(s->url,url) || !linux_address(url,false))
        fail("Linux needs GET or a JSON POST or PATCH over HTTPS or numeric loopback HTTP without custom headers");
}
