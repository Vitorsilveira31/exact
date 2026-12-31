// web/src/media.rs
#include "media.h"
#include "emit-expr.h"
#include "resources.h"

struct web_media {
    bool mounted, listed, sounds, background, metadata, parts;
    bool picture, request, exit, seek;
    bool paused, autoplay, times, sources;
    struct u32_set events;
    struct slice recorder;
};

static bool has_prop(const struct plan *plan, const struct nodes_row *node, enum generated_prop_id id) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*binding, id))
            return true;
    return false;
}

static bool audio(const struct plan *plan, const struct nodes_row *node) {
    struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
    return tag.some && slice_is(tag.value, "audio");
}

static bool media_listed_sources(const struct plan *plan, uint32_t site) {
    EACH (child, plan->nodes) {
        if (!child->parent.some || child->parent.value != site)
            continue;
        struct slice_option tag = sites_literal_text(plan, child, GENERATED_PROP_ID_SEMANTIC_TAG);
        if (tag.some && slice_is(tag.value, "source") && has_prop(plan, child, GENERATED_PROP_ID_SRC))
            return true;
    }
    return false;
}

static bool url_video(const struct plan *plan, const struct nodes_row *node) {
    return node->node_type == GENERATED_NODE_TYPE_VIDEO && !audio(plan, node)
           && (has_prop(plan, node, GENERATED_PROP_ID_SRC)
               || media_listed_sources(plan, (uint32_t)(node - plan->nodes.at)));
}

void web_media_prepare(struct web_projection *context) {
    EACH (node, context->plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_VIDEO) {
            context->page.media = NEW(struct web_media);
            return;
        }
}

bool web_media_active(const struct web_projection *context) {
    const struct web_media *media = context->page.media;
    return media && (media->mounted || media->seek || media->request || media->exit);
}

bool web_media_event(enum event_kind kind) {
    return (kind >= EVENT_KIND_LOADEDMETADATA && kind <= EVENT_KIND_CANPLAY)
           || kind == EVENT_KIND_FULLSCREENCHANGE
           || kind == EVENT_KIND_ENTERPICTUREINPICTURE || kind == EVENT_KIND_LEAVEPICTUREINPICTURE
           || kind == EVENT_KIND_PICTUREINPICTUREERROR;
}

bool web_media_carried(const struct plan *plan, const struct handlers_row *handler,
                       struct builder *out, struct slice *error) {
    uint32_t count = plan_action(plan, handler->action)->params.len;
    if (count == handler->args.len)
        return true;
    if (count != handler->args.len + 1) {
        *error = TEXT("A playback event carries at most one value");
        return false;
    }
    if (handler->args.len)
        put_byte(out, ',');
    switch (handler->event) {
    case EVENT_KIND_DURATIONCHANGE:
    case EVENT_KIND_TIMEUPDATE:
        put_format(out, "(v=>Number.isFinite(v)?v:0)((e._media??e.target)?.{})",
                   handler->event == EVENT_KIND_TIMEUPDATE ? TEXT("currentTime") : TEXT("duration"));
        return true;
    case EVENT_KIND_ERROR:
        put(out, TEXT("e.message??e.mediaError??$player.error(e._media??e.target)"));
        return true;
    case EVENT_KIND_PICTUREINPICTUREERROR:
        put(out, TEXT("e.detail"));
        return true;
    case EVENT_KIND_FULLSCREENCHANGE:
        put(out, TEXT("e.target.getRootNode().fullscreenElement===e.target"));
        return true;
    default:
        *error = format("{} does not carry a value", event_kind_name(handler->event));
        return false;
    }
}

static const char *property(enum generated_prop_id id) {
    static const char *const names[] = {
        [GENERATED_PROP_ID_SRC] = "src",
        [GENERATED_PROP_ID_MUTED] = "muted",
        [GENERATED_PROP_ID_PAUSED] = "paused",
        [GENERATED_PROP_ID_VOLUME] = "volume",
        [GENERATED_PROP_ID_PLAYBACK_RATE] = "playbackRate",
        [GENERATED_PROP_ID_CURRENT_TIME] = "currentTime",
        [GENERATED_PROP_ID_START_TIME] = "startTime",
        [GENERATED_PROP_ID_END_TIME] = "endTime",
        [GENERATED_PROP_ID_PRESERVES_PITCH] = "preservesPitch",
        [GENERATED_PROP_ID_PLAYBACK_VISIBILITY_THRESHOLD] = "playbackVisibilityThreshold",
        [GENERATED_PROP_ID_DISABLEPICTUREINPICTURE] = "disablepictureinpicture",
        [GENERATED_PROP_ID_ALLOWS_PICTURE_IN_PICTURE_PLAYBACK] = "allowsPictureInPicturePlayback",
        [GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY] = "policy",
        [GENERATED_PROP_ID_MEDIA_TITLE] = "title",
        [GENERATED_PROP_ID_MEDIA_ARTIST] = "artist",
        [GENERATED_PROP_ID_MEDIA_ALBUM] = "album",
        [GENERATED_PROP_ID_MEDIA_ARTWORK] = "artwork",
    };
    return id < sizeof names / sizeof *names ? names[id] : nullptr;
}

static const char *presence(enum generated_prop_id id) {
    switch (id) {
    case GENERATED_PROP_ID_CONTROLS:
        return "controls";
    case GENERATED_PROP_ID_AUTOPLAY:
        return "autoplay";
    case GENERATED_PROP_ID_LOOP:
        return "loop";
    case GENERATED_PROP_ID_PLAYSINLINE:
        return "playsinline";
    case GENERATED_PROP_ID_DISABLEREMOTEPLAYBACK:
        return "disableremoteplayback";
    default:
        return nullptr;
    }
}

bool web_media_controlled(enum generated_prop_id id) {
    if (id == GENERATED_PROP_ID_SRC || id == GENERATED_PROP_ID_MUTED
        || id == GENERATED_PROP_ID_DISABLEPICTUREINPICTURE)
        return false;
    // Native player preferences have no HTML attributes.
    return property(id) || (id >= GENERATED_PROP_ID_CAN_START_PICTURE_IN_PICTURE_AUTOMATICALLY_FROM_INLINE
                            && id <= GENERATED_PROP_ID_PREVENTS_DISPLAY_SLEEP_DURING_VIDEO_PLAYBACK);
}

bool web_media_binding(const struct bindings_row *binding) {
    if (binding->kind != BINDING_KIND_PROP)
        return false;
    enum generated_prop_id id = binding->id;
    return property(id) || presence(id) || web_media_controlled(id);
}

static bool address(struct web_projection *context, const struct bindings_row *binding, struct builder *out,
                    struct slice *error) {
    bool src = binding->id == GENERATED_PROP_ID_SRC;
    struct slice_option text = native_tables_literal_string(context->plan, binding->expr);
    if (text.some) {
        struct slice url;
        if (src)
            TRY(web_media_url(context, text.value, &url, error));
        else
            TRY(web_image_url(context, text.value, false, &url, error));
        return web_emit_value(plan_value_str(url), out, error);
    }
    context->page.live_media |= src;
    context->page.live_images |= !src;
    put(out, src ? TEXT("$mediaSource(") : TEXT("$imageSource("));
    TRY(web_emit_expr(context, binding->expr, out, error));
    put_byte(out, ')');
    return true;
}

static void key(struct builder *out, struct slice name) {
    if (out->length)
        put_byte(out, ',');
    put_format(out, "{}:", name);
}

bool web_media_node(struct web_projection *context, uint32_t site, uint32_t node, struct slice guard,
                    struct builder *values, struct builder *updates,
                    bool (*depends)(struct web_projection *, struct plan_code, bool), struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *row = &plan->nodes.at[site];
    struct web_media *media = context->page.media;
    media->mounted = true;
    struct json session = json_member(&context->manifest->json, TEXT("audio_session"));
    media->sounds |= session.kind == JSON_STRING && slice_in(session.string, "playback", "playback-mix")
                     && audio(plan, row);
    media->background |= media->sounds;
    media->listed |= media_listed_sources(plan, site);
    for (uint32_t i = 0; i < row->handlers.len; i++) {
        enum event_kind event = plan_handler(plan, row->handlers.start + i)->event;
        if (!web_media_event(event) || event == EVENT_KIND_FULLSCREENCHANGE)
            continue;
        if (event == EVENT_KIND_ENTERPICTUREINPICTURE || event == EVENT_KIND_LEAVEPICTUREINPICTURE
            || event == EVENT_KIND_PICTUREINPICTUREERROR) {
            if (!url_video(plan, row)) {
                *error = format("Use {} on a video with a URL source", event_kind_name(event));
                return false;
            }
            media->picture = true;
        } else
            u32_set_add(&media->events, event);
    }
    struct builder props = {}, metadata = {}, attributes = {};
    bool source = false;
    EACH (b, sites_node_bindings(plan, row)) {
        if (!web_media_binding(b))
            continue;
        enum generated_prop_id id = b->id;
        const char *name = property(id);
        const char *attr = presence(id);
        if (!name && !attr)
            continue;
        bool changing = depends(context, b->expr, true);
        media->paused |= id == GENERATED_PROP_ID_PAUSED;
        media->autoplay |= id == GENERATED_PROP_ID_AUTOPLAY;
        media->times |= id == GENERATED_PROP_ID_CURRENT_TIME && changing;
        media->sources |= id == GENERATED_PROP_ID_SRC && changing;
        media->parts |= id == GENERATED_PROP_ID_START_TIME || id == GENERATED_PROP_ID_END_TIME;
        media->background |= id == GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY;
        if (attr) {
            if (!changing)
                continue;
            name = attr;
            put_format(&attributes, "n{}.toggleAttribute('{}',!!m{}.{});", node, slice_of(attr), node,
                       slice_of(attr));
        }
        struct builder *target = id >= GENERATED_PROP_ID_MEDIA_TITLE && id <= GENERATED_PROP_ID_MEDIA_ARTWORK
                                     ? &metadata : &props;
        key(target, slice_of(name));
        if (id == GENERATED_PROP_ID_SRC || id == GENERATED_PROP_ID_MEDIA_ARTWORK)
            TRY(address(context, b, target, error));
        else
            TRY(web_emit_expr(context, b->expr, target, error));
        source |= id == GENERATED_PROP_ID_SRC;
    }
    if (metadata.length) {
        media->metadata = true;
        key(&props, TEXT("metadata"));
        put_format(&props, "{{{}}}", built(&metadata));
    }
    put_format(values, "const m{}=", node);
    if (guard.length)
        put_format(values, "{}?", guard);
    put_format(values, "{{{}}}", built(&props));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    if (guard.length)
        put_format(updates, "if(m{}){{", node);
    put(updates, built(&attributes));
    if (source)
        put_format(updates, "if(n{}.getAttribute('src')!==m{}.src)n{}.setAttribute('src',m{}.src);",
                   node, node, node, node);
    put_format(updates, "$player.sync(n{},m{});", node, node);
    if (guard.length)
        put_byte(updates, '}');
    return true;
}

bool web_media_command(struct slice name) {
    return slice_in(name, "fastSeek", "requestPictureInPicture", "exitPictureInPicture");
}

bool web_media_target(const struct web_projection *context) {
    const struct web_media *media = context->page.media;
    return media && (media->seek || media->request);
}

// The time in fastSeek may be computed even when the target is literal.
static struct slice_option literal_target(struct slice args) {
    if (slice_starts(args, TEXT("[\""))) {
        for (uint32_t i = 2; i + 1 < args.length; ++i) {
            if (args.at[i] == '\\') {
                ++i;
                continue;
            }
            if (args.at[i] != '"')
                continue;
            struct json text;
            struct slice ignored = {};
            if ((args.at[i + 1] == ',' || args.at[i + 1] == ']')
                && json_parse(slice_range(args, 1, i + 1), &text, &ignored) && text.kind == JSON_STRING)
                return (struct slice_option){true, text.string};
            break;
        }
    }
    return (struct slice_option){};
}

static bool target_allowed(const struct plan *plan, struct slice args, bool picture, struct slice *error) {
    struct slice_option known = literal_target(args);
    bool computed = false;
    const struct nodes_row *wrong = nullptr;
    EACH (row, plan->nodes) {
        if (!has_prop(plan, row, GENERATED_PROP_ID_ID))
            continue;
        bool valid = picture ? url_video(plan, row) : row->node_type == GENERATED_NODE_TYPE_VIDEO;
        if (!known.some && valid)
            return true;
        struct slice_option id = sites_literal_text(plan, row, GENERATED_PROP_ID_ID);
        if (!id.some)
            computed |= valid;
        else if (known.some && slice_equal(id.value, known.value)) {
            if (valid)
                return true;
            wrong = row;
        }
    }
    if (computed && !wrong)
        return true;
    *error = picture ? TEXT("requestPictureInPicture needs a URL video. Pass the id of a video with a src.")
                     : TEXT("fastSeek needs a player. Pass the id of a video or audio.");
    if (wrong) {
        struct slice_option tag = sites_literal_text(plan, wrong, GENERATED_PROP_ID_SEMANTIC_TAG);
        struct slice kind = tag.some ? tag.value : wrong->node_type == GENERATED_NODE_TYPE_PRESSABLE
                                                       ? TEXT("button") : generated_node_type_name(wrong->node_type);
        *error = format("The id `{}` belongs to `{}`. {}", known.value, kind, *error);
    }
    return false;
}

bool web_emit_media_command(struct web_projection *context, struct slice name, uint32_t count,
                            struct slice args, struct builder *out, struct slice *error) {
    struct web_media *media = context->page.media;
    bool seek = slice_is(name, "fastSeek");
    bool request = slice_is(name, "requestPictureInPicture");
    if (count != (seek ? 2u : request ? 1u : 0u)) {
        *error = request ? TEXT("Use requestPictureInPicture(id) for video. Remove the image window options.")
                         : format("Unsupported browser Command {} with {} arguments", name, count);
        return false;
    }
    if (count) {
        TRY(target_allowed(context->plan, args, request, error));
    } else {
        bool available = false;
        EACH (node, context->plan->nodes)
            available |= url_video(context->plan, node);
        if (!available) {
            *error = TEXT("Use exitPictureInPicture() on a page with a video.");
            return false;
        }
    }
    if (!media) {
        *error = TEXT("Use a media command on a page with a video or audio player");
        return false;
    }
    media->seek |= seek;
    media->request |= request;
    media->exit |= !count;
    struct slice operation = seek ? TEXT("seek") : request ? TEXT("request") : TEXT("exit");
    put_format(out, "browserCommands.push([$player.{},{},e?.currentTarget]);",
               operation, count ? args : TEXT("[]"));
    return true;
}

#define USER_START(el) "navigator.userActivation?.isActive&&(" el ".matches(':focus-within')||" \
                       "document.activeElement===document.body&&" el ".matches(':hover'))"

static bool early_recorder(struct web_media *media, struct slice *error);

// The media templates use semicolons at every statement boundary.
static void compact_script(struct builder *out, struct slice source) {
    EACH (line, slice_lines(source)) {
        struct slice code = slice_trim(*line);
        if (!slice_starts(code, TEXT("//")))
            put(out, code);
    }
}

bool web_media_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    if (!web_media_active(context))
        return true;
    struct web_media *media = context->page.media;
    if (media->seek) {
        media->times = true;
        u32_set_add(&media->events, EVENT_KIND_SEEKING);
    }
    bool records = media->events.count != 0;
    media->paused &= records;
    media->times &= records;
    media->autoplay &= media->paused;
    media->sources |= media->listed && context->page.live_media;
    if (records)
        TRY(early_recorder(media, error));
    static const char runtime[] = {
#embed "../../../web/src/media.js"
    };
    struct slice text = {runtime, sizeof runtime};
    bool commands = media->request || media->exit;
    // Select nested alternatives before their enclosing block.
    TRY(web_alternative(&text, TEXT("picture"), commands || media->picture, error));
    TRY(web_alternative(&text, TEXT("picture-command"), commands, error));
    TRY(web_alternative(&text, TEXT("media.auto"), media->autoplay, error));
    text = slice_replace(text, TEXT("/*media.user-start*/"), TEXT(USER_START("el")));
    TRY(web_alternative(&text, TEXT("media.routes"), context->plan->router.some, error));
    TRY(web_alternative(&text, TEXT("media.early"), media->paused, error));
    TRY(web_alternative(&text, TEXT("media.times"), media->times, error));
    TRY(web_alternative(&text, TEXT("media.seek"), media->seek, error));
    TRY(web_alternative(&text, TEXT("media.loads"), media->sources && (media->times || media->paused), error));
    TRY(web_alternative(&text, TEXT("media.part"), media->parts, error));
    TRY(web_alternative(&text, TEXT("media.listed"), media->listed, error));
    TRY(web_alternative(&text, TEXT("media.session"), media->metadata, error));
    TRY(web_alternative(&text, TEXT("media.background"), media->background, error));
    text = slice_replace(text, TEXT("/*media.sounds*/"), media->sounds ? TEXT("el.localName==='audio'||")
                                                                     : TEXT(""));
    put(out, TEXT("const $player=((r,focusById)=>{"));
    if (context->plan->regions.count) {
        // A hidden arm retains its nodes in a template. Release the player and its
        // listeners, but keep the source nodes that the arm's bindings update.
        if (media->listed) {
            text = slice_replace(text, TEXT("node.replaceChildren();"),
                                 TEXT("if(node.childElementCount&&node.getRootNode().nodeType===11)"
                                      "node._mediaSources=[...node.childNodes];node.replaceChildren();"));
            text = slice_replace(text, TEXT("const st = mediaState(el);"),
                                 TEXT("if(el._mediaSources){el.append(...el._mediaSources);"
                                      "delete el._mediaSources;el.load()}const st = mediaState(el);"));
            // WebKit ignores load() on an element inside a template fragment. Connect it
            // while it releases the media, then put it back in place.
            text = slice_replace(text, TEXT("node.load();"),
                                 TEXT("if(node.getRootNode().nodeType===11){"
                                      "const p=node.parentNode,x=node.nextSibling;"
                                      "document.body.appendChild(node);node.load();p.insertBefore(node,x)}"
                                      "else node.load();"));
        }
        if (media->listed || media->parts || media->metadata || media->picture || commands) {
            put(out, TEXT("function mediaListen(el,st,type,fn,opts){"
                          "if(opts===true)opts={capture:true};"
                          "if(!opts?.signal)opts={...opts,signal:(st.listeners?" "?=new AbortController).signal};"
                          "el.addEventListener(type,fn,opts)}"));
            text = slice_replace(text, TEXT("el.addEventListener("), TEXT("mediaListen(el,st,"));
            text = slice_replace(text, TEXT("mediaStates.delete(node);"),
                                 TEXT("st.listeners?.abort();mediaStates.delete(node);"));
        }
    }
    compact_script(out, text);
    put(out, TEXT("\naddEventListener('pagehide',e=>{if(!e.persisted)mediaDestroyAll()});"
                  "return{sync:mediaSync,sweep:mediaSyncAll,error:mediaErrorCode"));
    if (media->seek)
        put(out, TEXT(",seek:mediaSeek"));
    if (media->request)
        put(out, TEXT(",request:([id],key)=>requestPicture(id,key)"));
    if (media->exit)
        put(out, TEXT(",exit:exitCurrentPicture"));
    put(out, TEXT("}})(document.body"));
    if (web_media_target(context))
        put(out, TEXT(",$scroll.focusById"));
    put(out, TEXT(");"));
    return true;
}

void web_media_recorder(const struct web_page *page, struct builder *out) {
    if (page->media && page->media->recorder.length) {
        put(out, TEXT("<script>(r=>{r._media=[];"));
        compact_script(out, page->media->recorder);
        put(out, TEXT("\n})(document.body)</script>"));
    }
}

void web_media_started(struct web_projection *context, struct builder *out) {
    struct web_media *media = context->page.media;
    if (!media || !media->recorder.length)
        return;
    put(out, TEXT("queueMicrotask(()=>{const r=document.body,early=r._media;r._media=null;"
                  "for(const [,send]of early)send();"));
    if (media->sources)
        put(out, TEXT("r._sources.disconnect();r._sources=null;"));
    put(out, TEXT("});"));
}


// Keep the event's values and the user's later play and seek choices until all listeners attach.
static bool early_recorder(struct web_media *media, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/control/early-media.js"
    };
    struct slice text = {source, sizeof source};
    TRY(web_alternative(&text, TEXT("control.listed"), media->listed, error));
    TRY(web_alternative(&text, TEXT("control.sources"), media->sources, error));
    bool commands = media->paused || media->times;
    if (media->paused) {
        u32_set_add(&media->events, EVENT_KIND_PAUSE);
        u32_set_add(&media->events, EVENT_KIND_PLAY);
    }
    if (media->times)
        u32_set_add(&media->events, EVENT_KIND_SEEKING);
    struct builder types = {}, fields = {}, choice = {}, undone = {};
    EACH (event, media->events) {
        if (types.length)
            put_byte(&types, ',');
        put_format(&types, "'{}'", event_kind_name(*event));
        if (*event == EVENT_KIND_TIMEUPDATE)
            put(&fields, TEXT("currentTime,"));
        if (*event == EVENT_KIND_DURATIONCHANGE)
            put(&fields, TEXT("duration,"));
        if (*event == EVENT_KIND_ERROR)
            put(&fields, TEXT("error,"));
    }
    if (commands) {
        if (media->paused)
            put(&choice, TEXT("const halted={play:false,playing:false,pause:true,ended:true}[type];"));
        put(&choice, TEXT("const choice="));
        if (media->times)
            put(&choice, TEXT("type==='seeking'?'moves':"));
        if (media->paused) {
            put(&choice, TEXT("halted||type==='play'"));
            if (media->autoplay)
                put(&choice, TEXT("&&(!n.autoplay||n._early!==undefined||" USER_START("n") ")"));
            put(&choice, TEXT("?'plays':"));
        }
        put(&choice, TEXT("0;if(choice)load[choice]=(load[choice]|0)+1;"));
        if (media->paused)
            put(&choice, TEXT("if(halted!==undefined)n._early=halted;"));
    }
    bool time = media->times && u32_set_has(media->events, EVENT_KIND_TIMEUPDATE);
    if (media->paused)
        put(&undone, TEXT("&&(halted!==false||load.stop!==(load.plays|0))"));
    if (time)
        put(&undone, TEXT("&&(type!=='timeupdate'||load.moves||!n.seeking)"));
    struct slice load = {};
    if (commands)
        load = media->sources ? TEXT(",load=n._load?" "?={src:n.getAttribute('src')}")
                              : TEXT(",load=n._load?" "?={}");
    else if (media->sources)
        load = TEXT(",load=n._load");
    struct slice hold = media->paused ? time ? TEXT("n._early=halted??currentTime;") : TEXT("n._early=halted;")
                                     : time ? TEXT("n._early=currentTime;") : TEXT("");
    text = slice_replace(text, TEXT("/*control.types*/"), format("[{}]", built(&types)));
    text = slice_replace(text, TEXT("if(!log)return;"), TEXT("if(!log||!(e.target instanceof HTMLMediaElement))return;"));
    text = slice_replace(text, TEXT("/*control.log*/"), TEXT("_media"));
    text = slice_replace(text, TEXT("/*control.load*/"), load);
    text = slice_replace(text, TEXT("/*control.read*/"), fields.length ? format(",{{{}}}=n", built(&fields)) : TEXT(""));
    text = slice_replace(text, TEXT("/*control.values*/"),
                         fields.length ? format("e._media={{{}}};", built(&fields)) : TEXT(""));
    text = slice_replace(text, TEXT("/*control.choice*/"), built(&choice));
    text = slice_replace(text, TEXT("/*control.chosen*/"), commands ? TEXT("if(choice)load[choice]--;") : TEXT(""));
    text = slice_replace(text, TEXT("/*control.undone*/"), built(&undone));
    text = slice_replace(text, TEXT("/*control.hold*/"), hold);
    text = slice_replace(text, TEXT("/*control.free*/"), hold.length ? TEXT("n._early=undefined;") : TEXT(""));
    text = slice_replace(text, TEXT("/*control.sample*/"), TEXT(""));
    media->recorder = slice_replace(text, TEXT("/*control.push*/"), TEXT("log.push([n,send]);"));
    return true;
}
