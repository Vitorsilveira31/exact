// The host exposes one channel each for directories, text and pictures.
// A new read must not preempt an outstanding request of the same kind.
#ifdef EX_FILES
static FileRequest *pending_file(int kind) {
    FileRequest *next=NULL;
    for (int i=0;i<EX_FILE_READS;++i) {
        FileRequest *r=&file_requests.storage[i];
        if (r->kind==kind && r->token && (!next || r->token<next->token)) next=r;
    }
    return next;
}
static bool files_directory_valid(const Json *root) {
    const Json *list=json_member(root,"entries");
    if (!list || list->kind!=J_ARRAY || list->count>FILE_LIMIT ||
        file_length(json_text(json_member(root,"location")))>4096 ||
        file_length(json_text(json_member(root,"up")))>255)return false;
    for (const Json *item=list->first;item;item=item->next) {
        const char *id=json_text(json_member(item,"id"));
        const char *name=json_text(json_member(item,"name"));
        if (!*id || file_length(id)>255 || !*name || file_length(name)>1024 ||
            file_length(json_text(json_member(item,"excerpt")))>FILE_TEXT ||
            (json_num(json_member(item,"folder")) && json_num(json_member(item,"file"))))return false;
        for(const Json *it=list->first;it!=item;it=it->next)
            if(equal(id,json_text(json_member(it,"id"))))return false;
    }
    return true;
}
static bool files_reply_valid(const FileRequest *request,const Json *root) {
    if(!root)return false;
    if (!request->kind)return files_directory_valid(root);
    if (request->kind==1)return root->kind==J_STRING && file_length(root->text)<=FILE_TEXT;
    double w=json_num(json_member(root,"width")), h=json_num(json_member(root,"height"));
    return equal(json_text(json_member(root,"source")),request->id) &&
           w>=1 && w<=65535 && h>=1 && h<=65535;
}
#endif
int ex_files_token(int slot) {
#ifdef EX_FILES
    FileRequest *r=pending_file(slot);
    if (r)return r->token;
#else
    (void)slot;
#endif
    return 0;
}
const char *ex_files_args(int slot) {
#ifdef EX_FILES
    FileRequest *r=pending_file(slot);
    if (r)return r->args;
#else
    (void)slot;
#endif
    return "";
}
int ex_files_reply(int slot,int token,const char *data,int length) {
#ifdef EX_FILES
    FileRequest *r=pending_file(slot);
    if (!r || token!=r->token)return 0;
    const Json *root=json_read(&r->doc,data,length);
    r->token=0;
    r->failed=!files_reply_valid(r,root);
    r->result=r->failed?NULL:root;
    pending=model;
    return commit();
#else
    (void)slot;(void)token;(void)data;(void)length;
    return 0;
#endif
}
int ex_mouse_press(int node,int modifiers) {
#if defined(EX_FILES) || defined(EX_SHEET)
    shortcut_event=(DeviceEvent){.shiftKey=modifiers&1,.ctrlKey=modifiers&2,
                                 .altKey=modifiers&4,.metaKey=modifiers&8};
    int ok=ex_press(node);
    shortcut_event=(DeviceEvent){0};
    return ok;
#else
    (void)modifiers;
    return ex_press(node);
#endif
}
