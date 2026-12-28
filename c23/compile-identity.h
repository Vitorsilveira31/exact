// A Linux account exposes public fields only. The bearer token, its
// persistence and the authorized GET all stay outside the Contract model.
static char *account_binding, *profile_binding;
static bool account_commands;

static Type identity_read(int i,char *binding) {
    if (!origin.account || account_binding) fail("expected one account-partitioned collection");
    Type t=provider_result();
    provider_field(t,"state",STRING);
    provider_field(t,"subject",STRING);
    provider_field(t,"error",STRING);
    if (shapes[t-RECORD].count!=3) fail("unexpected account field");
    account_binding=binding;
    provider_reads[i]="account_record(false)";
    pending_reads[i]=failed_reads[i]="0";
    return t;
}

static Type profile_read(int i,char *binding) {
    if (!account_binding || profile_binding) fail("expected one profile after exactAccount()");
    need(")"); need("when"); need(account_binding); need("."); need("state"); need("==");
    char state[CAP];
    if (!decoded_bytes(string(),state) || !eq(state,"signed-in")) fail("expected a signed-in profile gate");
    need("as"); need("shape");
    Type t=record_type();
    if (t!=account_profile->result) fail("profile source shape mismatch");
    provider_field(t,"subject",STRING);
    if (shapes[t-RECORD].count!=1) fail("unsupported profile field");
    need("else"); need("empty"); need("("); need("subject"); need("="); need("\"\""); need(")");
    profile_binding=binding;
    provider_reads[i]="account_record(true)";
    pending_reads[i]="account_identity.loading";
    failed_reads[i]="account_identity.failed";
    return t;
}

static char *identity_send(const char *op,Type t,int i) {
    bool login=eq(op,"exactSignIn");
    if (!login && !eq(op,"exactSignOut")) fail("unsupported account mutation");
    need(")");
    provider_field(t,"ok",BOOL);
    provider_field(t,"code",STRING);
    provider_field(t,"message",STRING);
    provider_field(t,"retryable",BOOL);
    if (shapes[t-RECORD].count!=4) fail("unexpected authentication result field");
    account_commands=true;
    return format("account_send(&pending.account,pending.replies,%d,%s);",i,login?"EX_SIGN_IN":"EX_SIGN_OUT");
}
