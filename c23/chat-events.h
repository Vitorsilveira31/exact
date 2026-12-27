int ex_open_document(const char *data,int length) {
#ifdef EX_PLAYER
    static Document playlist;
    const Json *root=length<=65535?json_read(&playlist,data,length):NULL;
    player_queue=playlist_valid(root)?root:NULL;
    playlist_version=playlist_version==2147483647?1:playlist_version+1;
    pending=model;
    return commit();
#elif defined(EX_CHAT_HISTORY)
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
#ifdef EX_CALTRAIN
    (void)modifiers;
    return ex_event(i,65536,key);
#elif defined(EX_SHEET) || defined(EX_FILES) || defined(EX_CHAT_HISTORY) || defined(EX_PLAYER)
    shortcut_event=(DeviceEvent){.shiftKey=modifiers&1,.ctrlKey=modifiers&2,
                                 .altKey=modifiers&4,.metaKey=modifiers&8,.repeat=modifiers&16};
    int result=ex_event(i,65536,key);
    shortcut_event=(DeviceEvent){0};
    return result;
#else
    (void)i;(void)key;(void)modifiers;
    return 0;
#endif
}
