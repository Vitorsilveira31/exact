// Optional host admission checks. --target also builds C23 extensions
// such as Return on Web, so its accepted language stays independent.
static void select_target(const char *name, bool check) {
    const char *hosts[]={"web","linux","android","windows","ios","macos",NULL};
    for (int i=0; hosts[i]; ++i)
        if (eq(name,hosts[i])) target=hosts[i];
    if (!target || !check) return;
    check_only=true;
    // Some checks run in the emitter. Always execute those, including
    // failures after the first macro, without exposing a partial header.
#ifdef _WIN32
    const char *sink="NUL";
#else
    const char *sink="/dev/null";
#endif
    if (!freopen(sink,"w",stdout)) {
        perror("contract --check");
        exit(2);
    }
}

static void check_target_service(const char *operation) {
    if ((eq(target,"linux") || eq(target,"macos")) && eq(operation,"geolocationPermission"))
        fail("[contract-module-target-unsupported] @exact/location (geolocationPermission) on %s",target);
}

#include "compile-package-target.h"
#ifndef _WIN32
#include "compile-ts-worker.h"
#endif
#include "compile-check-android.h"
// Only result arms can supply the final value. A condition may compare
// ordinary strings that never become an input type or an image source.
static void check_choice_literals(const char *code,void (*check)(const char *)) {
    char value[CAP];
    if (decoded_bytes(code,value)) {
        check(value);
        return;
    }
    for (int i=mode_count-1;i>=0;--i) if (mode_choices[i].result==code) {
        check_choice_literals(mode_choices[i].yes,check);
        check_choice_literals(mode_choices[i].no,check);
        break;
    }
}

static void check_input_type(const char *type) {
    if (!eq(type,"text") && !eq(type,"password"))
        fail("web.input-invalid: a changing input type needs text or password in every arm");
}

static char *input_type_expression(void) {
    if (!web_target || !check_only) return as(expression(0),STRING);
    mode_count=0;
    checking_choices=reading_mode=true;
    char *value=as(expression(0),STRING);
    checking_choices=reading_mode=false;
    if (mode_count) check_choice_literals(value,check_input_type);
    return value;
}

#include <sys/stat.h>
static bool project_input(const char *file) {
    char *sibling=format("%.*s%s",(int)directory_length(entry_path),entry_path,file);
#ifdef _WIN32
    struct _stat st;
    return !_stat(sibling,&st) && (st.st_mode&_S_IFMT)==_S_IFREG;
#else
    struct stat st;
    return !lstat(sibling,&st) && S_ISREG(st.st_mode);
#endif
}
#ifndef _WIN32
#include "compile-worker-exports.h"
#endif

// An ordinary document with no router only owns "/". Preserve sibling
// links declared in web_routes, matching a whole path or segment prefix.
static bool web_sibling(const char *url) {
    const Json *options=json_member(manifest,"web_routes");
    size_t n=strcspn(url,"?#");
    if (n<=1) return true;
    const Json *exact=json_member(options,"external_exact");
    for (const Json *it=exact?exact->first:NULL;it;it=it->next)
        if (strlen(json_text(it))==n && !strncmp(url,json_text(it),n)) return true;
    const Json *prefixes=json_member(options,"external_paths");
    if (!prefixes) return false;
    for (size_t i=0;i<n;++i) {
        unsigned char c=url[i];
        if (c<=32 || c==127 || c=='%' || c=='\\') return false;
        if (c=='/' && url[i+1]=='.') {
            size_t end=i+2;
            if (end<n && url[end]=='.') ++end;
            if (end==n || url[end]=='/') return false;
        }
    }
    for (const Json *it=prefixes->first;it;it=it->next) {
        size_t length=strlen(json_text(it));
        if (length && length<=n && !strncmp(url,json_text(it),length) &&
            (n==length || url[length]=='/')) return true;
    }
    return false;
}

// A single document tree without retained visits cannot share the route
// session's fallback page. See web/src/routes.rs, documents and joined.
static void check_web_fallback(void) {
    if (client_routes || declared_splits || stack_read || retains_route || panel_count || resource_count)
        return;
    int roots=0;
    bool fallback=false;
    for (int i=0;i<route_count;++i) {
        const RouteDecl *r=&routes[i];
        if (r->window || r->component) return;
        if (eq(r->name,"notfound")) fallback=!r->build;
        else if (r->parent<0) ++roots;
    }
    if (roots==1 && fallback)
        fail("web.static-required: Authored notfound route needs build-time rendering");
}

// The sf/ namespace requires an exact Apple name with a portable path.
// Unprefixed aliases have their own lookup in the Web publisher.
static bool portable_sf_symbol(const char *key) {
    return apple_symbol(key+3)!=NULL;
}

static void check_web_symbol(const char *key) {
    if (strncmp(key,"sf/",3) || portable_sf_symbol(key)) return;
    fail("web.static-required: imageSource symbol:%s has no licensed portable web glyph",key);
}

static void check_image_source(const char *value) {
    if (!strncmp(value,"symbol:",7)) check_web_symbol(value+7);
    if (!strncmp(value,"app:/",5))
        fail("web.static-required: imageSource scheme in %s is refused",value);
}

static char *web_image_source(void) {
    reading_image=true;
    changing_images|=*p!='"';
    if (check_only) {
        mode_count=0;
        checking_choices=reading_mode=true;
    }
    char *source=as(look_expression(&address_reads,false),STRING);
    reading_image=false;
    if (check_only) {
        checking_choices=reading_mode=false;
        check_choice_literals(source,check_image_source);
    }
    return source;
}

// A form may observe focus bubbling from an input even when its submit
// button cannot deliver it. Resolve the complete subtree after all mounts.
static int focus_owner_line[MAX_NODES];
static bool check_focus_owners;
static void check_native_focus(void) {
    enum { FIELD=1, CONTROL=2 };
    unsigned char subtree[MAX_NODES]={0};
    for (int i=count-1;i>=0;--i) {
        const Node *n=&nodes[i];
        if (n->kind==EX_INPUT) subtree[i]|=FIELD;
        else if (n->kind==EX_BUTTON || n->kind==EX_TOGGLE || n->call ||
                 (n->tag && (eq(n->tag,"link") || eq(n->tag,"select"))) ||
                 style_value(n,"tabindex")) subtree[i]|=CONTROL;
        if (n->parent>=0 && n->parent<i) subtree[n->parent]|=subtree[i];
        if (subtree[i]==CONTROL && focus_owner_line[i]) {
            line=focus_owner_line[i];
            fail("[lower-attr-tag] %s cannot deliver %s from a non-field control",target,
                 n->custom[15] ? "focusin" : "focusout");
        }
    }
}

static void check_target_modules(void) {
    if (check_focus_owners) check_native_focus();
    if (web_target) check_fixed_inputs();
    if (web_target) check_web_fallback();
    if (web_target && route_count==1 && !routes[0].build && !client_routes &&
        !route_address_read && !fragment_read &&
        !query_count && !location_count && !stack_read && !guard_route && !navigate_call &&
        !action_count && !resource_count && !provider_count && !states && !viewport_used)
        fail("web.static-required: Route %s needs request-time route enumeration",routes[0].pattern_text);
    if (!eq(target,"windows") && json_member(manifest,"ndjson_posts"))
        fail("[ndjson-post-target] ndjson_posts requires the Windows local-stream host");
    if (web_target && (capture_screens || player) && !project_input("app.ts"))
        fail("web.static-required: %s needs a data provider",capture_screens?"captureScreens":"playlist");
    if (eq(target,"linux")) {
        bool worker=(clipboard_write || capture_screens) && (project_input("app.ts") || project_input("app.ibc"));
        if (clipboard_write && worker)
            fail("Linux module packages cannot yet be combined with an app worker");
        if (capture_screens && !worker && !json_member(manifest,"rust"))
            fail("Linux needs a declared URL for every remote source");
        const Json *activity=json_member(manifest,"live_activities");
        const Json *host=json_member(json_member(manifest,"host"),"linux");
        if (activities_used && activity && !json_member(host,"activityUpdates"))
            for (const Json *entry=activity->first;entry;entry=entry->next) {
                const Json *push=json_member(entry,"push");
                if (push && push->kind==J_BOOL && push->number)
                    fail("Activity %s requires push. Set host.linux.activityUpdates",
                         json_text(json_member(entry,"kind")));
            }
    }
    if (eq(target,"android")) check_android_manifest();
    if (eq(target,"ios") && saves_file) fail("ios host does not admit command.saveFile");
    char *worker=check_local_packages();
#ifndef _WIN32
    if (web_target && worker && app_worker_count) check_ts_worker(worker);
    if (eq(target,"macos") || (worker && (eq(target,"android") || eq(target,"ios"))))
        check_worker_exports(worker);
#endif
    free(worker);
    // Also reject an unsupported package left in the manifest when
    // there are no service sites.
    if (eq(target,"linux") && location_package)
        fail("[contract-module-target-unsupported] @exact/location on Linux");
}

// Rust's http::uri::Authority admits URI characters, bracketed literals
// (including IPv6 zone identifiers), and an optional u16 port. The Linux
// host additionally disallows userinfo and non-loopback plain HTTP.
static bool linux_authority(const char *host, const char *end, bool tls) {
    const char *name_end=end, *port=NULL;
    bool bracket=false, closed=false;
    int colons=0;
    for (const char *q=host; q<end; ++q) {
        if (*q=='[') {
            if (bracket || closed) return false;
            bracket=true;
        } else if (*q==']') {
            if (!bracket) return false;
            bracket=false;
            closed=true;
            if (*host=='[') name_end=q+1;
            colons=0;
        } else if (*q==':') {
            if (++colons>8) return false;
            if (*host!='[' && name_end==end) name_end=q;
            port=q+1;
        } else if (!isalnum((unsigned char)*q) && !strchr("-._~!$&'()*+,;=",*q) &&
                   !(bracket && *q=='%')) return false;
    }
    if (bracket || colons>1 || name_end==host) return false;
    if (!tls && !(name_end-host==9 && !strncmp(host,"127.0.0.1",9)) &&
        !(name_end-host==5 && !strncmp(host,"[::1]",5))) return false;
    if (name_end==end) return true;
    if (!port || port==end) return false;
    if (*port=='+' && ++port==end) return false;
    int number=0;
    for (; port<end; ++port) {
        if (!digit(*port)) return false;
        number=number*10+*port-'0';
        if (number>65535) return false;
    }
    return true;
}

// host/linux/api/src/remote.rs: read_url and web_link. A literal link
// may have a fragment; a source address cannot. Query and path arguments
// must never contribute to the authority.
static bool linux_address(const char *url, bool link) {
    bool tls=!strncmp(url,"https://",8);
    if (!tls && (link || strncmp(url,"http://",7))) return false;
    const char *host=url+(tls ? 8 : 7);
    const char *base_end=url+strcspn(url,"#");
    if ((!link && *base_end) || memchr(url,'\\',(size_t)(base_end-url))) return false;
    if (link)
        for (const unsigned char *q=(const unsigned char *)url; *q; ++q)
            if (*q<32 || *q==127 || (*q==194 && q[1]>=128 && q[1]<=159)) return false;
    return linux_authority(host,host+strcspn(host,"/?#"),tls);
}

static void check_target_node(const Node *n, int node_line) {
    // Attributes and class defaults are resolved after advancing past
    // the opening element. Report its line, not that of the first child.
    int next_line=line;
    line=node_line;
    if (eq(target,"android")) check_android_node(n);
    if (apple_target) {
        if (n->media[8]) fail("%s host does not admit handlers.event.ratechange",target);
        const char *menu=style_value(n,"contextPopover");
        if (eq(target,"ios") && n->kind==EX_BUTTON && (n->mask & EX_CONTEXTMENU) &&
            menu && !view_literal(menu,""))
            fail("[host.ios.unpresented-popover] contextPopover and contextmenu cannot share a button");
    }
    char value[CAP];
    if (native_model_target && !apple_target) {
        if (n->custom[15] || n->custom[16]) {
            focus_owner_line[n-nodes]=node_line;
            check_focus_owners=true;
        }
        if (style_value(n,"scroll-behavior")) fail("%s does not admit style.scroll_behavior",target);
        const char *transition=style_value(n,"transition");
        if (transition && !decoded_bytes(transition,value))
            fail("%s does not admit a computed `transition`",target);
    }
    const char *presses=style_value(n,"-exact-return-presses");
    if (presses && !apple_target) {
        if (decoded_bytes(presses,value) && eq(value,"default"))
            fail("%s does not support -exact-return-presses=\"default\"",target);
        if (!eq(target,"android")) fail("%s does not support -exact-return-presses",target);
    }
    if (eq(target,"linux")) {
        if (n->tag && eq(n->tag,"video")) fail("The Linux host has no video player");
        if (style_value(n,"box-shadow")) fail("unsupported Linux style BoxShadow");
        if (style_value(n,"active-scale")) fail("unsupported Linux style PressScale");
        if (style_value(n,"active-opacity")) fail("unsupported Linux style PressOpacityTo");
        if (style_value(n,"scroll-start")) fail("unsupported Linux property ScrollStart");
        const char *popover=style_value(n,"popover"), *trigger=style_value(n,"popovertarget");
        const char *action=style_value(n,"popovertargetaction"), *popup=style_value(n,"aria-haspopup");
        bool hint=view_literal(popover,"hint") || (view_literal(popover,"manual") &&
                                                  view_literal(n->role,"tooltip"));
        if ((popover && !hint && (!view_literal(popover,"auto") || !view_literal(n->role,"menu") || !n->dom_id)) ||
            (trigger && (n->kind!=EX_BUTTON || style_value(n,"href") || style_value(n,"command"))) ||
            (action && (!trigger || !view_literal(action,"hide"))) ||
            (popup && (!trigger || !view_literal(popup,"menu"))))
            fail("Linux needs automatic menus with a button target and toggle or hide action");
        if (style_value(n,"-exact-layout-transition")) fail("linux does not admit style.layout_transition");
        if (style_value(n,"aria-orientation")) fail("unsupported Linux property AccessibilityOrientation");
        if (n->mask & EX_PAN) fail("linux does not admit handlers.event.pan");
        // The GTK host also provides native icons for disclosure arrows.
        if (n->icon && decoded_bytes(n->icon,value) && !strncmp(value,"symbol:sf/",10) &&
            !eq(value,"symbol:sf/arrowtriangle.forward.fill") && !eq(value,"symbol:sf/arrowtriangle.down.fill") &&
            !portable_sf_symbol(value+7)) fail("unsupported Linux Image source %s",value);
        // Like the Linux plan reader, only check direct literals.
        if (!n->svg && decoded_bytes(style_value(n,"href"),value) &&
            !(value[0]=='/' && value[1]!='/') && !linux_address(value,true))
            fail("Linux links must name an in-app path or an HTTPS address");
    }
    if (web_target) {
        if (style_value(n,"sharedElement"))
            fail("web.static-required: sharedElement requires moving an element between views");
        if (style_value(n,"vertical-align"))
            fail("web.static-required: vertical-align needs paragraph atom projection");
        // A parent recognizer cannot deliver a gesture to this node.
        if (n->release_mask && !style_value(n,"gesture")) {
            static const char *const events[]={
                [EX_SWIPE_LEFT]="swipeleft", [EX_SWIPE_RIGHT]="swiperight",
                [EX_DOUBLE_CLICK]="dblclick", [EX_LONG_PRESS]="longpress",
                [EX_DETENT_RELEASE]="detentrelease"
            };
            for (unsigned k=0;k<sizeof events/sizeof *events;++k)
                if (events[k] && (n->release_mask&(1<<k)))
                    fail("web.static-required: The web needs a gesture on this element to deliver %s",events[k]);
        }
        if (!route_count && n->tag && eq(n->tag,"link") &&
            decoded_bytes(style_value(n,"href"),value) && value[0]=='/' && value[1]!='/' &&
            !web_sibling(value)) fail("web.static-required: Unreachable link %s",value);
        const char *fit=style_value(n,"viewport-fit");
        if (fit && !decoded_bytes(fit,value) && !json_member(manifest,"web_viewport_fit"))
            fail("web.static-required: viewport-fit needs constant document metadata");
        if (n->tag && eq(n->tag,"image") && !n->icon && style_value(n,"-exact-tint-color"))
            fail("web.static-required: tint_color on browser images needs a template image mask");
        if (n->kind==EX_TEXT && style_value(n,"markup") && n->text && !decoded_bytes(n->text,value) &&
            (chat_history || files_app || strstr(n->text,"model.")))
            fail("web.static-required: markdown on static web cannot read mutable state");
    }
    line=next_line;
}

// Check each resource or send, not unused declarations. A shared GET
// carrying headers must have only stream readers and no mutation site.
static void check_target_request(const SourceDecl *s, const char *reader) {
    if (!eq(target,"linux") || !s->url_literal) return;
    // Local v1 binds requests by exact address and method, without a network transport.
    if (json_member(json_member(json_member(manifest,"host"),"linux"),"local")) return;
    if (reader && s->post) {
        bool query=false;
        for (int i=0; i<s->count; ++i) query|=eq(s->params[i],"query");
        if (s->patch || !s->json || !query)
            fail("a Linux resource needs GET or a read-only GraphQL POST");
    }
    bool stream=reader && !s->post && json_member(json_member(manifest,"event_streams"),reader);
    char url[CAP];
    if (((s->accept_json || s->header_count) && !stream) ||
        !decoded_bytes(s->url,url) || !linux_address(url,false))
        fail("Linux needs GET or a JSON POST or PATCH over HTTPS or numeric loopback HTTP without custom headers");
}
