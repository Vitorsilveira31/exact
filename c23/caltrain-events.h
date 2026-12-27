int ex_train_focus(int node,int on) {
#ifdef EX_CALTRAIN
    if(!ex_visible(node))return 0;
    const char *id=ex_id(node);
    if(!equal(id,"station-search"))
        return on && id[0]=='d' && id[1]=='e' && id[2]=='p' && id[3]=='-' && ex_press(node);
    pending=model;
    if(on)train_focusSearch();
    else train_blurSearch();
    return commit();
#else
    (void)node;(void)on;return 0;
#endif
}
int ex_train_load(void) {
#ifdef train_recordDeckLoad
    for(int i=0;i<ex_count();++i)
        if(ex_visible(i) && equal(ex_id(i),"deck-card")) {
            pending=model;
            train_recordDeckLoad();
            train_recordDeckMessage("deck-ready");
            return commit();
        }
#endif
    return 0;
}
