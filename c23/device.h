#ifdef EX_DECLARED_SPLITS
EX_API(ex_split_visit) int ex_split_visit(void) {
    return nav_top(&model.tabs[model.nav.selected])->id;
}
EX_API(ex_split_view) int ex_split_view(int room,int folded) {
    if (overflow || room<0 || (model.split_room==room && model.split_folded==!!folded)) return 0;
    pending=model;
    pending.split_room=room;
    pending.split_folded=!!folded;
    return commit();
}
#endif
#ifdef EX_WINDOW_LINKS
EX_API(ex_window_link) int ex_window_link(const char *address,int mode) {
    if (overflow || !address || mode < -1 || mode > 1) return 0;
    pending=model;
    request_window(address,mode);
    return commit();
}
#endif
#ifdef EX_PAGE_FOCUS
EX_API(ex_page_focus) int ex_page_focus(int focused) {
    if (overflow || model.page_focus==!!focused) return 0;
    pending=model;
    pending.page_focus=!!focused;
    return commit();
}
#endif
#ifdef EX_PAGE_ONLINE
EX_API(ex_page_online) int ex_page_online(int online) {
    if (overflow) return 0;
    pending=model;
    pending.online=!!online;
    return commit();
}
#else
int ex_page_online(int online) { (void)online; return 0; }
#endif
#ifdef EX_WALL_TIME
EX_API(ex_wall) int ex_wall(const char *data,int length) {
    if (overflow) return 0;
    pending=model;
    return read_wall(&pending.wall,data,length) && commit();
}
EX_API(ex_take_wall_refresh) int ex_take_wall_refresh(void) {
    bool requested=model.wall.refresh;
    model.wall.refresh=false;
    return requested;
}
#endif
#ifdef EX_CONTRAST
static int viewport_contrast;
EX_API(ex_viewport_contrast) int ex_viewport_contrast(int value) {
    if (value<0 || value>3) return 0;
    viewport_contrast=value;
    return 1;
}
#endif
#ifdef EX_COLOR_SCHEME
// Stage the query with the other media features for one viewport commit.
static bool viewport_dark;
EX_API(ex_viewport_dark) void ex_viewport_dark(int dark) { viewport_dark=!!dark; }
#endif
#ifdef EX_VIEWPORT
int ex_wants_viewport(void) { return 1; }
static int prepare_viewport(int width, int height, int reduced, int pointer, int transparency) {
    if (overflow || width <= 0 || height <= 0 || width > 32768 || height > 32768 || pointer < 0 ||
        pointer > 2)
        return 0;
    pending = model;
    pending.viewport = (Viewport){.width=width,.height=height,.reduced=!!reduced,.pointer=pointer};
#ifdef EX_CONTRAST
    pending.viewport.contrast=viewport_contrast;
#endif
#ifdef EX_COLOR_SCHEME
    pending.viewport.dark=viewport_dark;
#endif
#ifdef EX_TRANSPARENCY
    pending.viewport.transparency=!!transparency;
#else
    (void)transparency;
#endif
    return 1;
}
int ex_viewport(int width, int height, int reduced, int pointer) {
    return prepare_viewport(width,height,reduced,pointer,0) && commit();
}
#ifdef EX_TRANSPARENCY
EX_API(ex_media) int ex_media(int width, int height, int reduced, int pointer, int transparency) {
    return prepare_viewport(width,height,reduced,pointer,transparency) && commit();
}
#endif
#if defined(EX_VIEWPORT_SEGMENTS) || defined(EX_VIEWPORT_POSTURE) || defined(EX_VIEWPORT_DENSITY)
// Commit the size and its segment counts together, never a partial fold.
EX_API(ex_segments) int ex_segments(int width,int height,int reduced,int pointer,int transparency,
                                    int folded,double horizontal,double vertical,double density) {
#ifdef EX_VIEWPORT_DENSITY
    if (!(density>0 && density<=__DBL_MAX__)) return 0;
#else
    (void)density;
#endif
    if ((folded!=0 && folded!=1) || !segment_count_valid(horizontal) || !segment_count_valid(vertical) ||
        !prepare_viewport(width,height,reduced,pointer,transparency)) return 0;
    pending.segments=(ViewportSegments){.horizontal=(uint32_t)horizontal,.vertical=(uint32_t)vertical,.folded=!!folded};
#ifdef EX_VIEWPORT_DENSITY
    pending.segments.density=density;
#endif
    return commit();
}
#endif
#else
int ex_wants_viewport(void) { return 0; }
int ex_viewport(int width, int height, int reduced, int pointer) {
    (void)width;
    (void)height;
    (void)reduced;
    (void)pointer;
    return 0;
}
#endif
#ifdef EX_FACES
int ex_face_weight(int j) {return j>=0 && j<EX_FACES?faces[j].weight:0;}
int ex_face_italic(int j) {return j>=0 && j<EX_FACES?faces[j].italic:0;}
int ex_face_count(void) { return EX_FACES; }
const char *ex_face_name(int j) { return j >= 0 && j < EX_FACES ? faces[j].family : ""; }
int ex_face_size(int j) { return j >= 0 && j < EX_FACES ? faces[j].size : 0; }
const unsigned char *ex_face_data(int j) { return j >= 0 && j < EX_FACES ? faces[j].data : NULL; }
#else
int ex_face_weight(int j) {(void)j;return 0;}
int ex_face_italic(int j) {(void)j;return 0;}
int ex_face_count(void) { return 0; }
const char *ex_face_name(int j) {
    (void)j;
    return "";
}
int ex_face_size(int j) {
    (void)j;
    return 0;
}
const unsigned char *ex_face_data(int j) {
    (void)j;
    return NULL;
}
#endif
int ex_inset(int i) { return valid(i) && nodes[i].inset; }
int ex_event_mask(int i) { return valid(i) ? nodes[i].mask : 0; }
#ifdef EX_GESTURES
static int device_event(int i, int kind, const char *key, const DeviceEvent *e) {
    if (!ex_visible(i) || ex_disabled(i) || !(ex_event_mask(i) & kind)) return 0;
#ifdef EX_PRESENTATION
    if (!active_node(i)) return 0;
#endif
    pending = model;
    if (!gesture(i, kind, key, e)) return 0;
    return commit();
}
int ex_pointer(int i, int kind, double x, double y) {
    if (kind != EX_DOWN && kind != EX_MOVE && kind != EX_UP && kind != EX_CANCEL && kind != EX_PAN) return 0;
    if (!(x >= -1e6 && x <= 1e6 && y >= -1e6 && y <= 1e6)) return 0;
    return device_event(i, kind, "", &(DeviceEvent){.offsetX = x, .offsetY = y});
}
int ex_key(int i, const char *key, int shift) {
    if (!key) return 0;
    for (int j = 0; j < CAP; ++j)
        if (!key[j]) return device_event(i, EX_KEY, key, &(DeviceEvent){.shiftKey = !!shift});
    return 0;
}
#else
int ex_pointer(int i, int kind, double x, double y) {
    (void)i;
    (void)kind;
    (void)x;
    (void)y;
    return 0;
}
int ex_key(int i, const char *key, int shift) {
    (void)i;
    (void)key;
    (void)shift;
    return 0;
}
#endif
