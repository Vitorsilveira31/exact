// Web refuses a provably unnamed dialog. Dynamic labels remain valid even
// when the state they read happens to be empty on the first frame.
static bool dialog_words(const char *s) {
    while (*s) {
        unsigned u=(unsigned char)*s++;
        if (u>=0xc0) {
            u&=u<0xe0 ? 31 : u<0xf0 ? 15 : 7;
            while ((*s&0xc0)==0x80) u=u*64+(*s++&63);
        }
        // Unicode White_Space, as used by Rust str::trim.
        if (!((u>=9 && u<=13) || u==32 || u==0x85 || u==0xa0 || u==0x1680 ||
              (u>=0x2000 && u<=0x200a) || u==0x2028 || u==0x2029 ||
              u==0x202f || u==0x205f || u==0x3000)) return true;
    }
    return false;
}
static bool given_dialog_name(const char *code) {
    if (!code) return false;
    int used=0;
    char text[CAP];
    if (!dialog_piece(&code,text,&used,0) || *code) return true;
    text[used]=0;
    return dialog_words(text);
}

// Only a fallback list needs the full vocabulary. Read the roles array
// from the same kernel schema as the publisher.
static bool known_role(const char *token) {
    static const Json *roles;
    if (!roles) {
        const char *file="kernel/tables/schema.json";
        int prefix=(int)directory_length(compiler_path);
        FILE *f=prefix ? fopen(format("%.*s../../%s",prefix,compiler_path,file),"rb") : NULL;
        if (!f) f=fopen(format("../%s",file),"rb");
        if (!f) f=fopen(file,"rb");
        if (!f) fail("cannot read ARIA roles from %s",file);
        static Document schema;
        size_t n=fread(schema.bytes,1,sizeof schema.bytes-1,f);
        fclose(f);
        schema.bytes[n]=0;
        const char *key=strstr(schema.bytes,"\"ariaRoles\"");
        const char *start=key ? strchr(key,'[') : NULL;
        const char *end=start ? strchr(start,']') : NULL;
        if (end) roles=json_read(&schema,start,(int)(end-start+1));
        if (!roles || roles->kind!=J_ARRAY) fail("invalid ARIA roles in %s",file);
    }
    for (const Json *role=roles->first;role;role=role->next)
        if (same_tag(token,json_text(role))) return true;
    return false;
}
static bool dialog_role(char *roles) {
    const char *space=" \t\n\r\f";
    for (char *at=roles;*at;) {
        at+=strspn(at,space);
        if (!*at) break;
        char *token=at;
        at+=strcspn(at,space);
        if (*at) *at++=0;
        if (same_tag(token,"dialog") || same_tag(token,"alertdialog")) return true;
        if (*at && known_role(token)) return false;
    }
    return false;
}

// Record authored layout before dimensions are folded. Even gap=0 opts
// out of the publisher's automatic grouping of alert rows.
static void remember_alert_layout(Node *n,const char *key) {
    size_t len=strlen(key);
    bool self=len>=5 && eq(key+len-5,"-self");
    if (eq(key,"display") || eq(key,"gap") || eq(key,"row-gap") || eq(key,"column-gap") ||
        eq(key,"flex-direction") || eq(key,"flex-wrap") || eq(key,"flex-flow") ||
        !strncmp(key,"grid",4) || (!self && (!strncmp(key,"align-",6) ||
        !strncmp(key,"justify-",8) || !strncmp(key,"place-",6)))) n->lays_out_children=true;
    if (self || eq(key,"position") || eq(key,"top") || eq(key,"bottom") || eq(key,"right") ||
        eq(key,"left") || eq(key,"width") || eq(key,"height") || eq(key,"inline-size") ||
        eq(key,"block-size") || eq(key,"aspect-ratio") || eq(key,"order") || eq(key,"flex") ||
        !strncmp(key,"inset",5) || !strncmp(key,"margin",6) || !strncmp(key,"min-",4) ||
        !strncmp(key,"max-",4) || !strncmp(key,"flex-",5) || !strncmp(key,"grid-",5))
        n->places_itself=true;
}

// A flat alert can use its literal first text as a title. The publisher
// only groups rows in message, input, action order (lower/src/alert_parts.rs).
static bool alert_title(int index) {
    const Node *dialog=&nodes[index];
    if (dialog->label || dialog->lays_out_children) return false;
    int part=0;
    for (int i=index+1;i<count;++i) {
        const Node *row=&nodes[i];
        if (row->parent!=index) continue;
        if (row->places_itself || row->instance!=dialog->instance) return false;
        int next=row->kind==EX_TEXT && !row->heading && !row->tag ? 1 :
                 row->kind==EX_INPUT || row->kind==EX_TOGGLE ? 2 : row->kind==EX_BUTTON ? 3 : 0;
        if (!part) {
            char title[CAP];
            if (next!=1 || !eq(row->visible,"1") || !decoded_bytes(row->text,title) ||
                !dialog_words(title)) return false;
        }
        if (next<part) return false;
        part=next;
    }
    return part==3;
}
static void check_dialog_names(void) {
    for (int i=0;i<count;++i) {
        const Node *n=&nodes[i];
        bool dialog=n->tag && eq(n->tag,"dialog");
        char role[CAP]={0};
        if (n->role) decoded_bytes(n->role,role);
        if (!dialog && !dialog_role(role)) continue;
        if (given_dialog_name(n->label) || given_dialog_name(style_value(n,"aria-labelledby")) ||
            given_dialog_name(style_value(n,"title"))) continue;
        if (dialog && eq(role,"alertdialog") && alert_title(i)) continue;
        fail("[web.input-invalid] lower-dialog-unnamed: give the dialog an aria-label, aria-labelledby or title");
    }
}
