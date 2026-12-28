#ifdef EX_ACCOUNT
int ex_account_request(void) { return model.account.operation; }
int ex_account_loading(void) { return account_identity.loading; }

// AuthOutcome is ordinary Contract data, including on provider denial.
// Keep the help text constant and never echo a provider error or token.
static void account_finish(int slot,int operation,int reason) {
    model.account=(AccountRequest){0};
    if (slot<0) return;
    static const struct { const char *code,*help; bool retry; } errors[]={
        [EX_AUTH_REFUSED]={"authorization_refused","Check the authorization server configuration and try again.",true},
        [EX_AUTH_CANCELLED]={"access_denied","Sign-in was cancelled.",false},
        [EX_AUTH_TRANSPORT]={"token_transport","Check the token endpoint connection and try again.",true},
        [EX_AUTH_RETRY]={"token_http","Check the token endpoint and retry the callback.",true},
        [EX_AUTH_HTTP]={"token_http","Check the token endpoint and start a new sign-in.",false},
        [EX_AUTH_TOKEN]={"invalid_token_response","Configure the token endpoint to return a bearer credential and its account identity.",false},
        [EX_AUTH_LOCKED]={"locked","Unlock the device to read or change credentials.",true},
        [EX_AUTH_STORAGE]={"storage_unavailable","Make the credential store available and try again.",true},
    };
    bool success=operation==EX_SIGN_IN || operation==EX_SIGN_OUT;
    if ((unsigned)reason>=sizeof errors/sizeof errors[0]) reason=EX_AUTH_REFUSED;
    const char *code=success?(operation==EX_SIGN_IN?"signed_in":"signed_out"):errors[reason].code;
    Result *r=&model.replies[slot];
    *r=(Result){.count=4};
    r->cells[0]=(Json){.kind=J_BOOL,.key="ok",.number=success};
    r->cells[1]=(Json){.kind=J_STRING,.key="code",.text=code};
    r->cells[2]=(Json){.kind=J_STRING,.key="message",.text=success?"":errors[reason].help};
    r->cells[3]=(Json){.kind=J_BOOL,.key="retryable",.number=!success && errors[reason].retry};
}

void ex_account_refuse(int reason) {
    if (model.account.operation!=EX_SIGN_IN) return;
    account_finish(model.account.slot,0,reason);
    render();
}

void ex_account_close(int state) {
    int slot=model.account.operation?model.account.slot:-1;
    bool success=state==EX_SIGNED_OUT && model.account.operation==EX_SIGN_OUT;
    bool (*generate)(char[33])=origin_generate;
    if (origin_opened) ex_list_bind(EX_ORIGIN_LIST,-1);
    // Drop drafts, navigation history, selected rows and write receipts
    // together. A subsequent session can reuse the same record keys.
    for (size_t i=0;i<sizeof origin_images;++i) ((volatile unsigned char *)origin_images)[i]=0;
    for (size_t i=0;i<sizeof origin_bytes;++i) ((volatile char *)origin_bytes)[i]=0;
    ex_init();
    origin_generate=generate;
    account_identity.state=state;
    account_finish(slot,success?EX_SIGN_OUT:0,state==EX_LOCKED?EX_AUTH_LOCKED:EX_AUTH_STORAGE);
    previous=pending=model;
    render();
}

int ex_account_open(const char *subject,const char *json,int length,double epoch) {
    if (!subject || !*subject || origin_length(subject)>=CAP || origin_opened ||
        model.account.operation==EX_SIGN_OUT) return 0;
    int slot=model.account.operation==EX_SIGN_IN?model.account.slot:-1;
    account_identity=(AccountIdentity){0};
    copy_text(account_identity.subject,subject);
#ifdef EX_ACCOUNT_PROFILE
    account_identity.loading=true;
#endif
    account_finish(slot,EX_SIGN_IN,0);
    if (ex_origin_open(json,length,epoch)) return 1;
    ex_account_close(EX_UNAVAILABLE);
    return 0;
}

int ex_account_profile(const char *subject) {
    if (!origin_opened || !account_identity.loading || model.account.operation ||
        (subject && !equal(account_identity.subject,subject))) return 0;
    account_identity.loading=false;
    account_identity.current=subject!=NULL;
    account_identity.failed=!subject;
    render();
    return !overflow;
}
#endif
