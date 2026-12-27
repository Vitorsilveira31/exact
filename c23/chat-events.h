int ex_open_document(const char *data,int length) {
#ifdef EX_CHAT_HISTORY
    document_valid=data && length>0 && length<JSON_BYTES && utf8_valid(data,length);
    if (document_valid) parse_conversation(data,length);
    pending=model;
    return commit();
#else
    (void)data;(void)length;
    return 0;
#endif
}
int ex_shortcut(int i,const char *key,int modifiers) {
#ifdef EX_CHAT_HISTORY
    shortcut_event=(DeviceEvent){.shiftKey=modifiers&1,.ctrlKey=modifiers&2,
                                 .altKey=modifiers&4,.metaKey=modifiers&8};
    int result=ex_event(i,65536,key);
    shortcut_event=(DeviceEvent){0};
    return result;
#else
    (void)i;(void)key;(void)modifiers;
    return 0;
#endif
}
