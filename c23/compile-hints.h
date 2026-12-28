// A static hint is referenced in the component or branch that declared
// it. Each unrolled branch has its own visibility expression. Comparing
// the identity here keeps two copies of 'if enabled' independent.
static bool bind_hints(void) {
    bool used=false;
    char *names[MAX_NODES]={0};
    for (int i=0;i<count;++i) {
        Node *anchor=&nodes[i];
        char *id=style_value(anchor,"interestfor");
        if (!id) continue;
        used=true;
        int target=-1,copies=0;
        for (int j=0;j<count;++j) {
            Node *tip=&nodes[j];
            if (!tip->dom_id || !eq(tip->dom_id,id)) continue;
            ++copies;
            if (tip->instance==anchor->instance && tip->visible==anchor->visible) {
                if (target!=-1) fail("ambiguous interestfor target");
                target=j;
            }
        }
        if (copies<=1) continue;
        char literal[CAP];
        if (target<0 || !decoded_bytes(id,literal))
            fail("expected a literal interestfor target in the same branch");
        if (!names[target]) {
            char *scoped=format("%s@%d.%d",literal,anchor->instance,target);
            names[target]=data_string(scoped,(int)strlen(scoped));
        }
        for (int j=0;j<anchor->style_count;++j) {
            const char *key=anchor->styles[j].key;
            if ((eq(key,"interestfor") || eq(key,"aria-describedby") || eq(key,"aria-controls")) &&
                eq(anchor->styles[j].value,id)) anchor->styles[j].value=names[target];
        }
    }
    for (int j=0;j<count;++j) if (names[j]) nodes[j].dom_id=names[j];
    return used;
}
