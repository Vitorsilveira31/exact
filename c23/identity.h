#ifdef EX_ACCOUNT
// Requests travel with the pending action. No sign-in can escape a turn
// which overflows or fails validation before commit.
typedef struct { int operation, slot; } AccountRequest;
typedef struct {
    char subject[CAP];
    int state;
    bool current, loading, failed;
} AccountIdentity;
static AccountIdentity account_identity;

static const Json *account_record(bool profile) {
    static Json record[2], cells[2][3];
    const char *state=*account_identity.subject?"signed-in":
        account_identity.state==EX_LOCKED?"locked":
        account_identity.state==EX_UNAVAILABLE?"unavailable":"signed-out";
    Json *fields=cells[profile];
    fields[0]=(Json){.kind=J_STRING,.key="subject",
        .text=profile && !account_identity.current?"":account_identity.subject};
    fields[1]=(Json){.kind=J_STRING,.key="state",.text=state};
    fields[2]=(Json){.kind=J_STRING,.key="error",.text=account_identity.state?state:""};
    record[profile]=provider_object(fields,profile?1:3);
    return &record[profile];
}

static void account_send(AccountRequest *request,Result *replies,int slot,int operation) {
    if (operation==EX_SIGN_IN && (request->operation || *account_identity.subject)) return;
    if (request->operation) replies[request->slot]=(Result){0};
    *request=(AccountRequest){.operation=operation,.slot=slot};
    replies[slot]=(Result){.pending=1};
}
#endif
