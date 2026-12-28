// Match SourceLine::timeout_ms in contract/syntax. Zero means no limit.
// Browser timers accept at most 2^31 - 1 ms, even for a larger literal.
static unsigned timeout_ms(bool api) {
    if (take("none")) {
        if (api) fail("remove timeout none from the API");
        return 0;
    }
    unsigned long long n=0;
    while (digit(*p)) {
        int d=*p++-'0';
        if (n>(ULLONG_MAX-d)/10) fail("timeout exceeds the integer range");
        n=n*10+d;
    }
    if (n<100 || !end()) fail("timeout takes a whole number of milliseconds, at least 100");
    return n>2147483647u ? 2147483647u : (unsigned)n;
}

static bool request_setting(SourceDecl *s) {
    if (!web_target) return false;
    if (take("timeout")) {
        if (s->has_timeout) fail("duplicate timeout");
        s->timeout=timeout_ms(false);
        s->has_timeout=true;
        return true;
    }
    if (take("live")) {
        if (s->live) fail("duplicate live");
        s->live=true;
        return true;
    }
    return false;
}

// A GET with a context argument requests a fresh value once the current
// read ends. Keep only the latest context, without retiring the active
// token. Stage it until publication so a failed turn cannot consume it.
static int contexts, context_slot[MAX_REQUESTS];
static char *context_read(int slot,char *value) {
    int k=contexts++;
    context_slot[k]=slot;
    return format("copy_text(next_context[%d],%s);"
                  "if (*resources[%d].desired && !resources[%d].token && "
                  "!equal(read_context[%d],next_context[%d])) resources[%d].changed=true;",
                  k,value,slot,slot,k,k,slot);
}
static void publish_contexts(void) {
    for (int k=0;k<contexts;++k) {
        int i=context_slot[k];
        printf("if (!overflow && resources[%d].changed && *resources[%d].desired) "
               "copy_text(read_context[%d],next_context[%d]);\n",i,i,k,k);
    }
}
static void emit_request_policy(void) {
    if (contexts) printf("static char read_context[%d][CAP],next_context[%d][CAP];\n",contexts,contexts);
    bool limited=false, live=false;
    for (int i=0;i<resource_count;++i) {
        limited|=resources[i].source->timeout!=0;
        live|=resources[i].source->live;
    }
    if (limited) {
        puts("#define EX_TIMEOUTS 1");
        printf("[[maybe_unused]] static const unsigned request_timeout_ms[EX_SOURCES]={");
        for (int i=0;i<resource_count;++i) printf("%u,",resources[i].source->timeout);
        puts("};");
    }
    if (live) {
        printf("[[maybe_unused]] static const bool request_live[EX_SOURCES]={");
        for (int i=0;i<resource_count;++i) printf("%d,",resources[i].source->live);
        puts("};");
    }
}
