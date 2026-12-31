int ex_train_focus(int node,int on) {
#ifdef EX_CALTRAIN
    if (!ex_visible(node) || ex_disabled(node)) return 0;
    pending=model;
    return focus_node(node,on) && commit();
#else
    (void)node;(void)on;return 0;
#endif
}
int ex_train_load(void) {
#ifdef EX_CALTRAIN
    pending=model;
    return load_frame() && commit();
#else
    return 0;
#endif
}
