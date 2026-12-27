#ifdef EX_SHEET
static bool sheet_reply_valid(int slot,const Json *root) {
    if (!root || root->kind!=J_OBJECT)return false;
    if (slot!=1) {
        const Json *a=json_member(root,slot?"ascending":"text");
        const Json *b=json_member(root,slot?"descending":"csv");
        if (!a || a->kind!=J_STRING || !b || b->kind!=(slot?J_STRING:J_BOOL))return false;
        for (int i=0;a->text[i];++i)if(i>=CAP-1)return false;
        if(slot)for (int i=0;b->text[i];++i)if(i>=CAP-1)return false;
        return true;
    }
    const Json *list=json_member(root,"rows"),*labels=json_member(root,"columns");
    double start=json_num(json_member(root,"start"));
    if (!list || list->kind!=J_ARRAY || !labels || labels->kind!=J_ARRAY ||
        labels->count>SHEET_COLS || start<0 || start+list->count>SHEET_ROWS ||
        (start+list->count)*labels->count>SHEET_CELLS ||
        json_count(json_member(root,"errors"))>SHEET_CELLS)return false;
    for (const Json *r=list->first;r;r=r->next) {
        const Json *cells=json_member(r,"cells");
        if (!cells || cells->kind!=J_ARRAY || cells->count!=labels->count ||
            json_num(json_member(r,"index"))!=start++)return false;
    }
    return true;
}
#endif
int ex_sheet_token(int slot) {
#ifdef EX_SHEET
    if(slot>=0 && slot<3)return sheet_requests[slot].token;
#else
    (void)slot;
#endif
    return 0;
}
const char *ex_sheet_args(int slot) {
#ifdef EX_SHEET
    if (ex_sheet_token(slot))return sheet_requests[slot].args;
#else
    (void)slot;
#endif
    return "";
}
int ex_sheet_reply(int slot,int token,const char *data,int length) {
#ifdef EX_SHEET
    if (!token || token!=ex_sheet_token(slot))return 0;
    static Document document;
    static SheetSmall replies[2];
    SheetRequest *r=sheet_requests+slot;
    const Json *root=slot==1?json_read(&document,data,length):sheet_read(&replies[slot/2],data,length);
    r->failed=!sheet_reply_valid(slot,root);
    r->value=r->failed?NULL:root;
    r->token=0;
    pending=model;
    return commit();
#else
    (void)slot;(void)token;(void)data;(void)length;return 0;
#endif
}
