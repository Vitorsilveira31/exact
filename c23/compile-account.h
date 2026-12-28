// Linux account access belongs to the account host. An accepted profile
// source supplies a binding, never a header in the ordinary HTTP table.
static SourceDecl *account_profile;
static struct {
    const char *issuer, *client, *scopes, *callback;
} account_config;
static char *data_string(const char *,int);

static bool account_secret_name(const char *name) {
    size_t n=strlen(name);
    return n && n<=64 && *name!='.' && strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789._-")==n;
}

static bool account_header(SourceDecl *s) {
    if (!target || !eq(target,"linux") || !take("\"Authorization\"")) return false;
    if (account_profile) fail("expected one account authorization header");
    const char *binding=json_text(json_member(json_member(manifest,"auth"),"secret"));
    space();
    char value[CAP];
    if (!account_secret_name(binding) || *p!='"' || !decoded_bytes(string(),value) ||
        !end() || !eq(value,format("Bearer {secret:%s}",binding)))
        fail("account profile requires the bearer reference declared in auth.secret");
    account_profile=s;
    return true;
}

static const Json *account_member(const Json *obj,const char *name) {
    const Json *value=json_member(obj,name);
    if (!value) fail("missing account setting '%s'",name);
    for (const Json *other=value->next;other;other=other->next)
        if (eq(other->key,name)) fail("duplicate account setting '%s'",name);
    return value;
}

static bool account_app_id(const char *id) {
    if (strlen(id)>120 || !strchr(id,'.')) return false;
    for (const char *part=id;;) {
        if (*part<'a' || *part>'z') return false;
        const char *end=part+strspn(part,"abcdefghijklmnopqrstuvwxyz0123456789-");
        if (end[-1]=='-') return false;
        if (!*end) return true;
        if (*end!='.') return false;
        part=end+1;
    }
}

// Transport::for_issuer accepts only a canonical decimal port on this
// loopback transport. No paths, user information or URL normalization.
static bool account_loopback(const char *issuer) {
    static const char prefix[]="http://127.0.0.1:";
    if (strncmp(issuer,prefix,sizeof prefix-1)) return false;
    const char *port=issuer+sizeof prefix-1;
    if (!*port || *port=='0' || strlen(port)>5 || port[strspn(port,"0123456789")]) return false;
    return strtoul(port,NULL,10)<=65535;
}

// The manifest reader has already validated UTF-8. OAuth client IDs
// allow spaces, scopes cannot contain Unicode whitespace or a BOM.
static bool account_text(const char *text,bool scope) {
    bool visible=false;
    for (const unsigned char *s=(const unsigned char *)text;*s;) {
        unsigned cp=*s++;
        if (cp>=128) {
            int next=cp<224 ? 1 : cp<240 ? 2 : 3;
            cp&=0x3f>>next;
            while (next--) cp=cp*64+(*s++&63);
        }
        if (cp<32 || (cp>=127 && cp<=159)) return false;
        bool blank=cp==32 || cp==160 || cp==0x1680 || (cp>=0x2000 && cp<=0x200a) ||
                   cp==0x2028 || cp==0x2029 || cp==0x202f || cp==0x205f || cp==0x3000;
        if (scope && (blank || cp==0xfeff)) return false;
        visible|=!blank;
    }
    return visible;
}

static void check_account(bool partition) {
    if (!partition && !account_profile) return;
    if (!partition || !target || !eq(target,"linux"))
        fail("account authorization requires a Linux account partition");
    const Json *auth=account_member(manifest,"auth");
    if (auth->kind!=J_OBJECT || auth->count!=8 || !eq(json_text(account_member(auth,"kind")),"oauth2-pkce"))
        fail("expected the Linux loopback oauth2-pkce settings in app.json");
    const char *id=json_text(account_member(account_member(manifest,"app"),"id"));
    const char *callback=json_text(account_member(auth,"callback"));
    if (!account_app_id(id) || !eq(callback,format("%s:/oauth",id)))
        fail("auth.callback must be the dotted application id followed by :/oauth");
    const char *issuer=json_text(account_member(auth,"issuer"));
    if (!account_loopback(issuer) ||
        !eq(json_text(account_member(auth,"authorizationEndpoint")),format("%s/oauth/authorize",issuer)) ||
        !eq(json_text(account_member(auth,"tokenEndpoint")),format("%s/oauth/token",issuer)))
        fail("expected /oauth/authorize and /oauth/token at the fixed loopback auth.issuer");
    if (!account_secret_name(json_text(account_member(auth,"secret")))) fail("invalid auth.secret name");
    const char *client=json_text(account_member(auth,"clientId"));
    if (!account_text(client,false) || strlen(client)>=CAP) fail("invalid auth.clientId");
    const Json *scopes=account_member(auth,"scopes");
    if (scopes->kind!=J_ARRAY || !scopes->count) fail("expected a nonempty auth.scopes array");
    char joined[CAP];
    size_t length=0;
    for (const Json *item=scopes->first;item;item=item->next) {
        const char *scope=json_text(item);
        size_t size=strlen(scope);
        if (!account_text(scope,true) || length+(length!=0)+size>=sizeof joined)
            fail("invalid or oversized auth.scopes");
        if (length) joined[length++]=' ';
        memcpy(joined+length,scope,size);
        length+=size;
    }
    // The host owns all traffic in this account partition. The profile
    // resource has already been routed away from ordinary requests.
    if (resource_count || remote_name || source_count!=(account_profile!=NULL))
        fail("Linux account applications support only the account profile request");
    if (account_profile) {
        SourceDecl *s=account_profile;
        char url[CAP];
        if (s->count || s->post || s->json || s->header_count || s->accept_json ||
            s->serving || s->local || s->live || !eq(s->pointer,"\"\"") ||
            !decoded_bytes(s->url,url) || !eq(url,format("%s/api/me",issuer)))
            fail("account requests must GET /api/me at the declared issuer with only Authorization");
    }
    account_config.issuer=data_string(issuer,(int)strlen(issuer));
    account_config.client=data_string(client,(int)strlen(client));
    account_config.scopes=data_string(joined,(int)length);
    account_config.callback=data_string(callback,(int)strlen(callback));
}

static void emit_account(void) {
    if (!account_config.issuer) return;
    puts("#define EX_ACCOUNT 1");
    printf("#define EX_ACCOUNT_ISSUER %s\n",account_config.issuer);
    printf("#define EX_ACCOUNT_CLIENT %s\n",account_config.client);
    printf("#define EX_ACCOUNT_SCOPES %s\n",account_config.scopes);
    printf("#define EX_ACCOUNT_CALLBACK %s\n",account_config.callback);
}
