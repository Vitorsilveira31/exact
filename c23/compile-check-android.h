// Android admission only. The C23 build path may still use the native
// host's additional controls, bundled images and application surfaces.
static void check_android_manifest(void) {
    if (saves_file) fail("android host does not admit command.saveFile");
    // A present null is invalid, whereas omitting the member is fine.
    for (const Json *item=manifest ? manifest->first : NULL; item; item=item->next) {
        if (!eq(item->key,"surfaces")) continue;
        if (item->kind!=J_OBJECT) fail("/surfaces must be an object");
        if (item->count)
            fail("[contract-module-target-unsupported] /surfaces: Android does not draw app surfaces yet");
    }
}

// contract/cli/src/sources/preflight.rs inspects possible source values,
// not the test of a conditional, URL suffixes or unused components.
static void android_image_literal(const char *text) {
    char value[CAP];
    if (!decoded_bytes(text,value)) return;
    const char *asset=value;
    while (!strncmp(asset,"./",2)) asset+=2;
    if (strncmp(asset,"assets/",7)) return;
    const char *base=strrchr(asset,'/')+1;
    const char *dot=strrchr(base,'.');
    if (dot && dot!=base && same_tag(dot,".svg"))
        fail("[android-svg-image] Android cannot load '%s' as an image. Use inline svg or a PNG asset",value);
}

static void check_android_image(const char *text) {
    for (int i=mode_count-1; i>=0; --i) {
        const ModeChoice *choice=&mode_choices[i];
        if (text!=choice->result) continue;
        check_android_image(choice->yes);
        check_android_image(choice->no);
        return;
    }
    android_image_literal(text);
}

// A Boolean in the style table is lowered to a string choice. Only
// literal false disables a request for Android playback controls.
static bool android_false(const char *code) {
    return eq(code,"(0?\"true\":\"false\")");
}

static void check_android_media(const Node *n) {
    // Indices follow media_attr. Both kinds of media share these reports.
    if (n->media[5]) fail("Android does not admit handlers.event.fullscreenchange");
    if (n->media[6]) fail("Android does not admit handlers.event.loadedmetadata");
    if (n->media[8]) fail("Android does not admit handlers.event.ratechange");
    if (!eq(n->tag,"audio")) return;

    // engine/core-plan/src/native_tables/media.rs: foreground_audio and
    // unmoved_audio. Styles such as width and opacity are not properties.
    const char *controls=style_value(n,"controls");
    if (controls && !android_false(controls)) fail("Android node.Audio requires controls=false or no controls");
    const char *unsupported[]={"currentTime","preload","playsinline","title","lang","tabindex",
                               "autofocus","inert","draggable",NULL};
    for (int i=0; unsupported[i]; ++i)
        if (style_value(n,unsupported[i])) fail("unsupported Android node.Audio property %s",unsupported[i]);
    if (n->role || n->disabled || n->pressed || n->controls || n->selected || n->call)
        fail("unsupported Android node.Audio property or handler");
    // aria-label has its own field and is supported on a player.
    for (int i=0; i<n->style_count; ++i)
        if (!strncmp(n->styles[i].key,"aria-",5))
            fail("unsupported Android node.Audio property %s",n->styles[i].key);
}

static void check_android_control(const Node *n) {
    bool picker=n->tag && eq(n->tag,"select");
    const char *kind=picker ? "select" : n->radio ? "radio" : NULL;
    if (!kind && n->kind==EX_INPUT) {
        const char *types[]={"date","datetime-local","time","file",NULL};
        const char *type=style_value(n,"type");
        for (int i=0; types[i]; ++i)
            if (style_literal(type,types[i])) kind=types[i];
    }
    if (!kind) return;
    bool hidden=false;
    for (const Node *at=n; at; at=at->parent<0 ? NULL : &nodes[at->parent]) {
        if (at->tag && eq(at->tag,"label"))
            fail("[lower-attr-tag] Android cannot present a labeled `%s` control",kind);
        const char *value=style_value(at,"aria-hidden");
        if (value && !android_false(value) && !style_literal(value,"false")) hidden=true;
    }
    if (picker && !hidden && !given_dialog_name(n->label) &&
        !given_dialog_name(style_value(n,"aria-labelledby")))
        fail("[lower-control-unnamed] this picker has no name");
}

static void check_android_node(const Node *n) {
    if (n->tag && eq(n->tag,"image") && !n->svg) android_image_literal(n->text);
    if (n->tag && (eq(n->tag,"audio") || eq(n->tag,"video"))) check_android_media(n);
    check_android_control(n);
}

static int worker_owner(void) { return instance; }

// Row key types are available only once the view has been lowered.
static void check_visible_keys(void) {
    for (int i=0;i<geometry_count;++i) {
        const GeometryReader *r=&geometry_readers[i];
        bool found=false;
        for (int j=0;j<count;++j) {
            const Node *list=&nodes[j];
            if (list->instance!=r->owner || !list->virtualized || !list->tag ||
                !eq(list->tag,"list") || !list->dom_id) continue;
            // A runtime id can match. Its key type is only compared when
            // both ends are statically known (contract/lower/src/visible_keys.rs).
            char id[CAP];
            if (!decoded_bytes(list->dom_id,id)) {
                found=true;
                continue;
            }
            if (!eq(id,r->id)) continue;
            found=true;
            for (int k=j+1;k<count;++k) {
                const Node *row=&nodes[k];
                if (row->parent!=j || !row->row_key) continue;
                Type key=row->row_key_type;
                bool number=key==NUMBER || numeric_id(key);
                if (!(key&OPTIONAL) && (r->keys==NUMBERS ? number : !number && stored_text(key))) break;
                path=r->file;
                line=r->line;
                fail("[lower-visible-keys] visibleKeys does not match the row key of %s",r->id);
            }
        }
        if (!found) {
            path=r->file;
            line=r->line;
            fail("[lower-visible-keys] expected virtualized list with id %s",r->id);
        }
    }
}
