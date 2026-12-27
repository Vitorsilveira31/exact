#ifdef EX_MAP
const char *ex_map_config(void) { return map_config; }
#else
const char *ex_map_config(void) {return "";}
#endif
static int prevented_event;
int ex_prevented(void) { return prevented_event; }
#ifdef EX_COMPONENT_EVENTS
int ex_event(int i, int kind, const char *data) {
    prevented_event = 0;
    if (!data || !ex_visible(i) || ex_disabled(i) || !(ex_event_mask(i) & kind)) return 0;
    int len = 0;
    while (len < CAP && data[len])
        ++len;
    if (len == CAP || !utf8_valid(data, len)) return 0;
    if (kind==EX_HOVER && !equal(data,"true") && !equal(data,"false")) return 0;
    const Json *camera = NULL;
#ifdef EX_VIEWER
    if ((kind == 65536 || kind == 131072) && equal(ex_tag(i),"live-video")) {
        static Document input;
        camera=json_read(&input,data,len);
        if (!camera || camera->kind!=J_OBJECT) return 0;
        if (kind == 65536) {
            double width=json_num(json_member(camera,"width")), height=json_num(json_member(camera,"height"));
            if (!(width>0 && height>0 && width<=16384 && height<=16384 &&
                  width==(int)width && height==(int)height)) return 0;
        } else if (!*json_text(json_member(camera,"kind"))) return 0;
    }
#endif
    if (kind == EX_MOVEEND) {
        static Document doc;
        camera = json_read(&doc, data, len);
        const Json *zoom = json_member(camera, "zoom");
        if (!zoom || zoom->kind != J_NUMBER || zoom->number < 0 || zoom->number > 30) return 0;
    }
    pending = model;
#ifdef EX_PRESENTATION
    pending.prevented = 0;
#endif
    if (!component_event(i, kind, data, camera) || !commit()) return 0;
#ifdef EX_PRESENTATION
    prevented_event = model.prevented;
#endif
    return 1;
}
#else
int ex_event(int i, int kind, const char *data) {
    (void)i;
    (void)kind;
    (void)data;
    return 0;
}
#endif
