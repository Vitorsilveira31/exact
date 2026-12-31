// The native interface projections expose only the fields implemented by
// their C providers. Reject unrelated package names and unknown exports.
static bool fence_import, notification_import;
static Type fence_type, fence_event_type, fence_status_type;
static char *fence_enter, *fence_leave;
static Type imported_shape(Shape s) {
    for (int j = 0; j < shape_count; ++j)
        if (eq(shapes[j].name, s.name)) fail("duplicate shape '%s'", s.name);
    if (shape_count == MAX_SHAPES) fail("too many shapes");
    shapes[shape_count] = s;
    return (Type)(RECORD + shape_count++);
}
#include "compile-services.h"
#include "compile-manifest.h"
#include "compile-map.h"
#include "compile-pages.h"
#include "compile-local-reads.h"
static void import_local(char **names, char **aliases, int n, bool content);
static Type input_shape, size_shape;
static char *item_normalizer;
static bool item_entry, item_code_used;
static void check_package_reference(const char *, char **, int);
static void module_import(bool root) {
    bool grouped = take("{");
    if (grouped && end()) next();
    char *names[MAX_FIELDS], *aliases[MAX_FIELDS];
    int n = 0;
    do {
        if (n == MAX_FIELDS) fail("too many imports");
        names[n] = name();
        aliases[n] = take("as") ? name() : names[n];
        for (int j = 0; j < n; ++j)
            if (eq(aliases[n], aliases[j])) fail("duplicate import '%s'", aliases[n]);
        ++n;
        if (!take(",")) break;
        if (grouped && end()) next();
        space();
        if (grouped && *p == '}') break;
    } while (true);
    if (grouped) {
        if (end()) next();
        need("}");
    }
    need("from");
    space();
    if (check_only) check_package_reference(p,aliases,n);
    if (!strncmp(p, "\"./", 3) || !strncmp(p, "\"../", 4)) {
        ++p;
        import_local(names, aliases, n, false);
        return;
    }
    if (web_target && take("\"exact:content\"")) {
        import_local(names,aliases,n,true);
        return;
    }
    if (n == 1 && eq(names[0], "Browser") && take("\"@exact/webview\"")) {
        if (browser_module) fail("duplicate browser module");
        browser_module = aliases[0];
        next();
        return;
    }
    if (web_target && import_reads(names,aliases,n)) {
        next();
        return;
    }
    if (n == 1 && eq(names[0], "normalize") && take("\"local/item-code\"")) {
        if (!manifest_package("local/item-code")) fail("add local/item-code to packages in app.json");
        if (root) {
            if (item_normalizer) fail("duplicate item normalizer");
            item_normalizer = aliases[0];
        }
        next();
        return;
    }
    for (int j = 0; j < n; ++j)
        if (!eq(aliases[j], names[j])) fail("unsupported package alias '%s'", aliases[j]);
    const char *const location[]={"geolocationPermission","GeolocationPermission",NULL};
    const char *const geo[] = {"geolocationStatus", "GeolocationStatus", NULL};
    const char *const fences[] = {
        "addGeofence",   "removeGeofence", "geofences",     "geofencingStatus", "geofenceenter",
        "geofenceleave", "Geofence",       "GeofenceEvent", "GeofencingStatus", NULL};
    const char *const notifications[] = {"showNotification", NULL};
    const char *const contacts[]={"contactsStatus","queryContacts","selectContacts","ContactsStatus",
                                   "ContactPage","ContactSelection","ContactInfo",NULL};
    const char *const calendar[]={"calendarStatus","calendars","calendarEvents","saveEvent","showEventEditor",
        "requestFullCalendarAccess","CalendarStatus","CalendarList","EventPage","CalendarEvent",
        "EventEditorResult",NULL};
    const char *const maps[]={"MapBadge","MapBadgeColors","MapCamera","MapMarker","MapMarkerImage","MapMarkerAnchor",NULL};
    const char *const *exports;
    static const char *const stock[]={"Count","tally",NULL}, *const scanner[]={"requestCamera","camera-box","enable","camera-preview",NULL};
    static const char *const labels[]={"item-label",NULL}, *const paste[]={"copyLabel",NULL};
    static const char *const cropper[]={"Crop","edit","badge-preview",NULL};
    static const char *const form[]={"check-page",NULL}, *const reading[]={"article-pane",NULL};
    static const char *const monitor[]={"live-video","VideoInput","VideoSize",NULL};
    static const char *const guides[] = {"guide-list", "guide-segments", "guide-search", "guide-query", NULL};
    static const char *const entry[] = {"item-entry", NULL};
    if (duo && take("\"local/guide-list\"")) {
        exports = guides;
    } else if (take("\"local/item-entry\"")) {
        if (!manifest_package("local/item-entry")) fail("add local/item-entry to packages in app.json");
        exports = entry;
        if (root) item_entry = true;
    } else if (take("\"local/live-video\"")) {
        exports=monitor;
        input_shape=imported_shape((Shape){.name="VideoInput",.count=9,
            .fields={"kind","x","y","dx","dy","code","text","modifiers","repeated"},
            .types={STRING,NUMBER,NUMBER,NUMBER,NUMBER,NUMBER,STRING,NUMBER,BOOL}});
        size_shape=imported_shape((Shape){.name="VideoSize",.count=2,.fields={"width","height"},
            .types={NUMBER,NUMBER}});
    } else if(take("\"local/webview-automation\"")) {
        check_page=true;
        exports=form;
    } else if(take("\"local/reading-desk\"")) {
        article_pane=true;
        exports=reading;
    } else if(take("\"local/cropper\"")) {
        exports=cropper;
        crop_type=imported_shape((Shape){.name="Crop",.count=2,
            .fields={"token","size"},.types={STRING,STRING}});
    } else if(take("\"local/stock\"")) {
        exports=stock;
        stock_type=imported_shape((Shape){.name="Count",.count=4,
            .fields={"code","quantity","total","summary"},.types={STRING,STRING,STRING,STRING}});
    } else if(take("\"local/camera\"")) {
        if (web_target && manifest && !camera_package) fail("add local/camera to packages in app.json");
        exports=scanner;
        camera_module=true;
        for(int i=0;i<n;++i)
            if (eq(names[i],"camera-preview") || eq(names[i],"enable")) frame_module=true;
    } else if(take("\"local/labels\"")) {
        exports=labels;
        label_module=true;
    } else if(take("\"local/pasteboard\"")) {
        exports=paste;
        paste_module=true;
    } else if(take("\"@exact/maps\"")) {
        exports=maps;
        import_map();
    } else if(take("\"@exact/contacts\"")) {
        exports=contacts;
        import_contacts();
    } else if(take("\"@exact/calendar\"")) {
        exports=calendar;
        import_calendar();
    } else if (take("\"@exact/location\"")) {
        if (!location_package) fail("missing @exact/location in packages");
        exports=location;
        location_permission=imported_shape((Shape){.name="GeolocationPermission",
            .fields={"state"},.types={STRING},.count=1});
    } else if (test_oracle && take("\"@fixture/location\"")) {
        // semantics/fixtures/location/exact.json supplies a synchronous
        // prompt status and no position until permission is granted.
        static const char *const fixture[]={"geolocationStatus","GeolocationStatus",
            "GeolocationCoordinates","GeolocationPosition","watchPosition",NULL};
        exports=fixture;
        fixture_location=true;
        geo_type=imported_shape((Shape){.name="GeolocationStatus",.fields={"available","state"},
                                        .types={BOOL,STRING},.count=2});
        Type coords=imported_shape((Shape){.name="GeolocationCoordinates",.fields={"latitude"},
                                          .types={NUMBER},.count=1});
        imported_shape((Shape){.name="GeolocationPosition",.fields={"coords"},.types={coords},.count=1});
    } else if (take("\"@exact/geolocation\"")) {
        exports = geo;
        geo_import = true;
        geo_type = imported_shape((Shape){.name = "GeolocationStatus",
                                          .fields = {"available", "state", "accuracy"},
                                          .types = {BOOL, STRING, STRING},
                                          .count = 3});
    } else if (take("\"@exact/geofencing\"")) {
        exports = fences;
        fence_import = true;
        fence_type =
            imported_shape((Shape){.name = "Geofence",
                                   .fields = {"name", "latitude", "longitude", "radius", "inside"},
                                   .types = {STRING, NUMBER, NUMBER, NUMBER, BOOL | OPTIONAL},
                                   .count = 5,
                                   .rows = 20});
        fence_event_type = imported_shape((Shape){.name = "GeofenceEvent",
                                                  .fields = {"geofence", "timestamp"},
                                                  .types = {fence_type, NUMBER},
                                                  .count = 2});
        fence_status_type = imported_shape((Shape){.name = "GeofencingStatus",
                                                   .fields = {"available", "state"},
                                                   .types = {BOOL, STRING},
                                                   .count = 2});
    } else if (take("\"@exact/notifications\"")) {
        exports = notifications;
        notification_import = true;
    } else
        fail("unknown module near %.64s", p);
    for (int j = 0; j < n; ++j) {
        int k = 0;
        while (exports[k] && !eq(names[j], exports[k]))
            ++k;
        if (!exports[k]) fail("unsupported module export '%s'", names[j]);
        if (check_only) app_module_import(aliases[j]);
    }
    next();
}
// Compile read-only record filters to a bounded list of projections.
// The field chains stay owned by the underlying provider.
static char *filters[MAX_LINES], *filter_types[MAX_LINES];
static int filter_count;
static Expr filter_records(Expr x) {
    if (filter_count == MAX_LINES || (scope >= 0 && !modern && !album_used)) fail("expected a root record filter");
    need("(");
    bool wrapped = take("(");
    char *key = name();
    char *index=wrapped && take(",") ? name() : NULL;
    if (wrapped) need(")");
    need("=>");
    int outer = bound;
    if(index)bind(index,(Expr){NUMBER,"row_index"},false);
    bind(key, (Expr){(Type)(x.type & ~ARRAY), "row"}, false);
    char *test = as(expression(0), BOOL);
    bound = outer;
    need(")");
    int i = filter_count++;
    filters[i] = test;
    char *params="", *args="";
    for (int j=0;j<outer;++j) {
        Expr arg=bindings[j].value;
        if ((arg.code[0]!='a' && arg.code[0]!='l') || !digit(arg.code[1])) continue;
        const char *ref=test;
        int n=(int)strlen(arg.code);
        while ((ref=strstr(ref,arg.code)) && ((ref!=test && (digit(ref[-1]) || alpha(ref[-1]))) ||
               part(ref+n))) ref+=n;
        if (!ref || strstr(args,arg.code)) continue;
        params=format("%s,%s %s",params,ctype_name(arg.type),arg.code);
        args=format("%s,%s",args,arg.code);
    }
    filter_types[i]=params;
    char *filtered = format("filter%d(%s%s)", i, x.code, args);
    if (shop_app) catalog_filter_bounds(x.code, filtered);
    return (Expr){x.type, filtered};
}
static void emit_filters(void) {
    for (int i = 0; i < filter_count; ++i) {
        printf("[[maybe_unused]] static const Json *filter%d(const Json *list%s){\n", i,filter_types[i]);
        printf("static Json out,items[%s];out=(Json){.kind=J_ARRAY};"
             "int row_index=-1;for(const Json *row=list?list->first:NULL;row;row=row->next){++row_index;(void)row_index;\n",chat_history || sheet_app?"4096":files_app?"128":"EX_SORTED_ROWS");
        printf("if(!(%s))continue;\n", filters[i]);
        puts("if(out.count==(int)(sizeof items/sizeof items[0])){overflow=1;return NULL;}"
             "Json *item=&items[out.count++];*item=*row;item->next=NULL;"
             "if(out.count==1)out.first=item;else item[-1].next=item;"
             "}return &out;}");
    }
}
