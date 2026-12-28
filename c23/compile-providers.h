// Native providers are selected by their declared source signatures.
// Each port defines its input types and the record fields it supplies.
static bool test_oracle, fixture_location;
static bool geo_import, geo_used, listen_used, focus_used;
enum { MAX_PROVIDERS=160 };
static char *provider_reads[MAX_PROVIDERS];
static char *failed_reads[MAX_PROVIDERS];
static char *pending_reads[MAX_PROVIDERS],*provider_names[MAX_PROVIDERS];
static bool storm_used,album_used;
static char *storm_counter;
static int provider_count;
static int worker_slots;
static Type geo_type;
static bool viewport_used, transparency_used, online_used, device_fact[MAX_PROVIDERS];
static int page_focus_slot=-1;
static bool viewport_segments, viewport_posture, viewport_density;
static int viewport_gates,segment_gates;
static bool device_binding(char *name) {
    Binding *b=lookup(name);
    if (!b) return false;
    for (int j=0;j<provider_count;++j)
        if (device_fact[j] && eq(b->value.code,format("provider%d",j))) return true;
    return false;
}
static int stream_count;
static bool meter_used;
static int surface_projections;
static struct { char *name; int slot,shape; } surface_reads[MAX_PROVIDERS];
static int surface_slots;
static bool android_surfaces(void) { return target && eq(target,"android"); }
static bool flow_used, scheme_used, reflow_used;
static int after_derive[MAX_PROVIDERS];

// Match exact_core_plan::app_source_names. A host or imported module
// supplies its own operations, and declared requests bypass the worker.
static const char *app_module_names[MAX_LINES], *app_worker_names[MAX_LINES];
static int app_module_count, app_worker_count;

static void app_module_import(const char *alias) {
    for (int i=0;i<app_module_count;++i)
        if (eq(alias,app_module_names[i])) return;
    if (app_module_count==MAX_LINES) fail("too many module imports");
    app_module_names[app_module_count++]=alias;
}

static bool host_source(const char *id) {
    // plan/src/sources.rs: runner-owned and account sources.
    static const char *const host[]={
        "exactDelivery","exactViewport","exactGeometry","exactNativeChain","exactPage",
        "exactSurface","exactCanvasPerformance","exactTime","exactTransport","exactMIDI",
        "exactActivities","startActivity","updateActivity","endActivity","commitTextRange",
        "@share","exactAccount","exactSignIn","exactSignOut",NULL
    };
    for (int i=0;host[i];++i) if (eq(id,host[i])) return true;
    return false;
}

static void app_worker_use(const char *id) {
    if (host_source(id)) return;
    for (int i=0;i<source_count;++i) if (eq(id,sources[i].name)) return;
    for (int i=0;i<app_module_count;++i) if (eq(id,app_module_names[i])) return;
    // Multiple resources or actions can use one operation.
    int i=0;
    while (i<app_worker_count && strcmp(app_worker_names[i],id)<0) ++i;
    if (i<app_worker_count && eq(app_worker_names[i],id)) return;
    if (app_worker_count==MAX_LINES) fail("too many app sources");
    for (int j=app_worker_count++;j>i;--j) app_worker_names[j]=app_worker_names[j-1];
    app_worker_names[i]=id;
}
#include "compile-modules.h"
#include "compile-account.h"
static void provider_field(Type t, const char *key, Type expected) {
    if (t<RECORD || t>=ARRAY) fail("provider requires a record result");
    Shape *s = &shapes[t - RECORD];
    for (int i = 0; i < s->count; ++i)
        if (eq(key, s->fields[i]) && s->types[i] == expected) return;
    fail("provider requires field %s.%s", s->name, key);
}
static void provider_shape(Type t, const char *key, int count) {
    if (t<RECORD || t>=ARRAY) fail("expected %s shape",key);
    Shape *s = &shapes[t - RECORD];
    if (!eq(s->name, key) || s->count != count) fail("expected %s shape with %d fields", key, count);
}
static Type provider_shape_result(void) {
    need("as");
    need("shape");
    Type result = record_type();
    if (take("else")) {
        need("empty");
        need("(");
        need(")");
    }
    return result;
}
static Type provider_result(void) {
    need(")");
    return provider_shape_result();
}
static bool activities_used, clock_used, time_value;
static bool viewport_contrast,wall_details,dynamic_zones;
static bool utc_offsets,viewport_scheme,wall_source[MAX_PROVIDERS];
static Type browser_clock(void) {
    static Type inferred;
    static const Shape fields={.name="exactTime()",.count=9,
        .fields={"epochAtZero","utcOffset","seed","firstDayOfWeek","locale","formatLocale",
                 "resolvedLocale","timeZone","direction"},
        .types={NUMBER,NUMBER,NUMBER,NUMBER,STRING,STRING,STRING,STRING,STRING}};
    need(")");
    if (end()) {
        wall_details=true;
        if (!inferred) {
            if (shape_count==MAX_SHAPES) fail("too many shapes");
            shapes[shape_count]=fields;
            inferred=(Type)(RECORD+shape_count++);
        }
        return inferred;
    }
    Type type=provider_shape_result();
    Shape *shape=&shapes[type-RECORD];
    for (int j=0;j<shape->count;++j) {
        int k=0;
        while (k<fields.count && !eq(shape->fields[j],fields.fields[k])) ++k;
        if (k==fields.count) fail("exactTime() has no field %s",shape->fields[j]);
        if (!eq(shape->fields[j],"epochAtZero")) wall_details=true;
        if (shape->types[j]!=fields.types[k]) fail("wrong exactTime() field type for %s",shape->fields[j]);
    }
    return type;
}
static bool wall_binding(const char *name) {
    for (int i=0;i<provider_count;++i)
        if (wall_source[i] && eq(provider_names[i],name)) return true;
    return false;
}
#include "compile-history.h"
#include "compile-live-list.h"
#include "compile-activities.h"
#include "compile-oracle.h"
#include "compile-worker.h"
#include "compile-origin.h"
#include "compile-identity.h"
#include "compile-mutations.h"
#include "compile-reflow.h"
static bool capture_screens;
static int reporting_slot = -1;
static char *reporting_name;
static void require_module(const char *module, const char *op) {
    const char *last=strrchr(path,'/');
    FILE *file=fopen(format("%.*sgrants.json",last ? (int)(last-path+1) : 0,path),"rb");
    if (!file) fail("missing grants.json for %s",op);
    static char bytes[JSON_BYTES];
    static Document doc;
    int n=(int)fread(bytes,1,sizeof bytes,file);
    if (ferror(file)) fail("cannot read grants.json");
    fclose(file);
    const Json *root=json_read(&doc,bytes,n);
    const Json *entries=json_member(root,"app");
    if (!entries || entries->kind!=J_ARRAY || json_num(json_member(root,"version"))!=1)
        fail("expected grants version 1");
    for (const Json *row=entries->first; row; row=row->next) {
        if (!eq(json_text(json_member(row,"cap")),"native.module") ||
            !eq(json_text(json_member(row,"module")),module)) continue;
        const Json *ops=json_member(row,"ops");
        if (!ops || ops->kind!=J_ARRAY) continue;
        for (const Json *v=ops->first; v; v=v->next)
            if (eq(json_text(v),op)) return;
    }
    fail("missing grant for %s.%s",module,op);
}
static void provider_decl(char *binding, char *id) {
    if (check_only) app_worker_use(id);
    if (provider_count == MAX_PROVIDERS) fail("too many local sources");
    int i = provider_count++;
    provider_names[i]=binding;
    Type result;
    need("(");
    int scene = reflow_source(id);
    if (eq(id,"exactAccount")) {
        result=identity_read(i,binding);
    } else if (account_profile && eq(id,account_profile->name)) {
        result=profile_read(i,binding);
    } else if (eq(id,"countLetters")) {
        char *text=as(expression(0),STRING);
        need(")");need("as");need("shape");need("number");
        result=NUMBER;
        if (builder_count>=256) fail("too many data providers");
        provider_reads[i]=format("count_letters(&objects[%d].root,%s)",builder_count++,text);
    } else if (eq(id,"tableText")) {
        sheet_app=true;
        result=provider_result();
        provider_reads[i]="sheet_source(0,1,\"[]\")";
        pending_reads[i]="sheet_pending(0)";
        failed_reads[i]="sheet_failed(0)";
    } else if (sheet_app && (eq(id,"calculate") || eq(id,"sortRows"))) {
        bool sort=eq(id,"sortRows");
        char *args;
        if (!sort) {
            char *text=as(expression(0),STRING);need(",");
            Expr edits=expression(0);need(",");
            char *csv=as(expression(0),BOOL);need(",");
            Expr boundary=expression(0);need(",");
            char *replay=as(expression(0),NUMBER);
            if (!(edits.type&ARRAY) || !(boundary.type&ARRAY))fail("expected edit and row lists");
            args=format("sheet_calculation(%s,%s,%s,%s,%s)",text,edits.code,csv,boundary.code,replay);
        } else {
            need("tableRows");need(".");need("slice");need("(");
            char *begin=as(expression(0),NUMBER);need(",");char *end=as(expression(0),NUMBER);
            need(")");need(".");need("map");need("(");char *key=name();need("=>");
            need("readCell");need("(");Expr rows=expression(0);
            need(",");need(key);need(".");need("index");need(",");
            char *col=as(expression(0),NUMBER);need(")");need(".");need("source");need(")");
            args=format("sheet_order(%s,%s,%s,%s)",rows.code,begin,end,col);
        }
        need(")");need("when");char *active=as(expression(0),BOOL);
        need("as");need("shape");result=record_type();
        need("else");need("empty");need("(");need(")");
        int slot=sort?2:1;
        provider_reads[i]=format("sheet_source(%d,%s,(%s)?%s:NULL)",slot,active,active,args);
        pending_reads[i]=format("sheet_pending(%d)",slot);
        failed_reads[i]=format("sheet_failed(%d)",slot);
    } else if (eq(id,"folder")) {
        files_app=true;
        char *a=as(expression(0),STRING);need(",");
        char *page=as(expression(0),NUMBER);need(",");
        char *term=as(expression(0),STRING);need(",");
        char *text=as(expression(0),BOOL);need(",");
        char *desc=as(expression(0),BOOL);need(",");
        char *revision=as(expression(0),NUMBER);need(",");
        char *reveal=as(expression(0),STRING);
        result=provider_result();
        provider_reads[i]=format("files_directory(%s,%s,%s,%s,%s,%s,%s)",a,page,term,text,desc,revision,reveal);
        pending_reads[i]="(file_requests[0].token!=0)";
        failed_reads[i]="file_requests[0].failed";
    } else if (files_app && eq(id,"folderNames")) {
        as(expression(0),STRING);need(",");as(expression(0),STRING);need(",");
        as(expression(0),BOOL);need(",");as(expression(0),NUMBER);
        need(")"); need("when");as(expression(0),BOOL);
        need("as");need("shape");need("string");need("[");need("]");
        need("else");need("empty");need("(");need(")");
        provider_reads[i]="&directory_names.indices";
        pending_reads[i]="(file_requests[0].token!=0)";
        failed_reads[i]="file_requests[0].failed";
        bind(binding,(Expr){WORDS,"(&directory_names)"},false);
        next();return;
    } else if (files_app && eq(id,"thumbnails")) {
        char *items=as(expression(0),LIST);
        need(")");need("when");char *active=as(expression(0),BOOL);
        need("as");need("shape");need("string");need("[");need("]");
        need("else");need("empty");need("(");need(")");
        provider_reads[i]="NULL";
        pending_reads[i]=failed_reads[i]="0";
        bind(binding,(Expr){LIST,format("((%s)?%s:&empty_tiles)",active,items)},false);
        next();return;
    } else if (files_app && (eq(id,"fileText") || eq(id,"filePicture"))) {
        int slot=eq(id,"fileText")?1:2;
        char *item=as(expression(0),STRING);
        need(")");need("when");char *active=as(expression(0),BOOL);
        need("as");need("shape");
        if (slot==1) {need("string");result=STRING;} else result=record_type();
        provider_reads[i]=format("files_preview(%d,%s,%s)",slot,active,item);
        pending_reads[i]=format("(file_requests[%d].token!=0)",slot);
        failed_reads[i]=format("file_requests[%d].failed",slot);
    } else if (eq(id,"exactPage")) {
        result=provider_result();
        Shape *shape=&shapes[result-RECORD];
        if (shape->count==1 && eq(shape->fields[0],"onLine") && shape->types[0]==BOOL) {
            online_used=true;
            provider_reads[i]="page_online_record(model.online)";
        } else {
            provider_field(result,"hasFocus",BOOL);
            page_focus_slot=i;
            provider_reads[i]="page_focus_record(model.page_focus)";
        }
        device_fact[i]=true;
        pending_reads[i]=failed_reads[i]="0";
    } else if (page_focus_slot>=0 && eq(id,"listNotes")) {
        fieldbook=true;
        provider_reads[page_focus_slot]="book_page()";
        char *folder=as(expression(0),STRING);need(",");
        char *term=as(expression(0),STRING);need(",");
        char *page=as(expression(0),NUMBER);need(",");
        char *selected=as(expression(0),NUMBER);
        result=provider_result();
        provider_reads[i]=format("book_list(%s,%s,%s,%s)",folder,term,page,selected);
        pending_reads[i]=failed_reads[i]="0";
    } else if (fieldbook && eq(id,"writingStats")) {
        char *text=as(expression(0),STRING);
        need(")");need("when");char *active=as(expression(0),BOOL);
        need("as");need("shape");result=record_type();
        need("else");need("empty");need("(");need(")");
        provider_reads[i]=format("((%s)?book_stats(%s):NULL)",active,text);
        pending_reads[i]=failed_reads[i]="0";
    } else if (eq(id,"playlist")) {
        result=provider_result();
        provider_shape(result,"Queue",2);
        player=true;
        provider_reads[i]="player_queue";
        failed_reads[i]="!player_queue";
        pending_reads[i]="0";
    } else if (eq(id,"conversationText")) {
        chat_history=true;
        need(")"); need("as"); need("shape"); need("string");
        result=STRING;
        provider_reads[i]="&document_input";
        pending_reads[i]="0";
        failed_reads[i]="!document_valid";
    } else if (chat_history && (eq(id,"history") || eq(id,"embeddedPicture"))) {
        char *value=as(expression(0),STRING);
        need(")"); need("when");
        char *active=as(expression(0),BOOL);
        need("as"); need("shape");
        result=record_type();
        if (take("else")) { need("empty"); need("("); need(")"); }
        if (eq(id,"history")) {
            provider_reads[i]=format("((%s)?document_history(%s):NULL)",active,value);
            failed_reads[i]="0";
        } else {
            provider_reads[i]=format("((%s)?document_picture(%s):NULL)",active,value);
            failed_reads[i]=format("!provider%d",i);
        }
        pending_reads[i]="0";
    } else if (local_chat && eq(id,"transcript")) {
        Expr pairs=expression(0);
        if (!(pairs.type&ARRAY)) fail("expected transcript exchanges");
        need(",");
        char *markdown=as(expression(0),BOOL);
        need(")"); need("when");
        char *active=as(expression(0),BOOL);
        need("as"); need("shape");
        result=record_type();
        need("else"); need("empty"); need("("); need(")");
        provider_reads[i]=format("((%s)?chat_transcript(%s,%s):NULL)",active,pairs.code,markdown);
        pending_reads[i]=failed_reads[i]="0";
    } else if (eq(id,"startReporting")) {
        if (!reporter_package) fail("startReporting requires local/reporter in app.json");
        reporter=true;
        int slot=reporting_slot=service_call(id,-1);
        reporting_name=binding;
        need(")"); need("as"); need("shape"); need("bool");
        result=BOOL;
        provider_reads[i]=format("service_value(&services[%d])",slot);
        pending_reads[i]=format("model.calls[%d].token",slot);
        failed_reads[i]=format("model.calls[%d].failed",slot);
    } else if (eq(id,"captureScreens")) {
        require_module("screen-capture",id);
        capture_screens=true;
        int slot=service_call(id,-1);
        need(")"); need("when");
        services[slot].when=as(expression(0),BOOL);
        need("as"); need("shape"); need("string");
        result=STRING;
        provider_reads[i]=format("service_value(&services[%d])",slot);
        pending_reads[i]=format("model.calls[%d].token",slot);
        failed_reads[i]=format("model.calls[%d].failed",slot);
    } else if (eq(id,"exactSurface") && android_surfaces() &&
               !json_member(json_member(manifest,"surfaces"),"meter")) {
        char *name=string();
        result=provider_result();
        if (result<RECORD || result>=ARRAY) fail("expected a surface record");
        int j=0;
        while (j<surface_projections && !eq(surface_reads[j].name,name)) ++j;
        int slot=j<surface_projections ? surface_reads[j].slot : surface_slots++;
        surface_reads[surface_projections].name=name;
        surface_reads[surface_projections].slot=slot;
        surface_reads[surface_projections++].shape=result-RECORD;
        provider_reads[i]=format("model.surface[%d]",slot);
        pending_reads[i]=failed_reads[i]="0";
    } else if (eq(id,"exactSurface")) {
        if (meter_used || !take("\"meter\"")) fail("unknown or duplicate surface");
        result = provider_result();
        provider_shape(result,"Seen",1);
        provider_field(result,"zoom",NUMBER);
        meter_used = true;
        provider_reads[i] = "meter_record(model.zoom)";
    } else if (scene>=0) {
        result=reflow_provider(scene,i);
    }else if(eq(id,"photos") || (album_used && (eq(id,"rows") || eq(id,"cards") || eq(id,"tasks")))) {
        int kind=eq(id,"photos")?0:eq(id,"rows")?1:eq(id,"cards")?2:3;
        result=provider_result();
        need("[");need("]");
        album_used=true;
        Shape *s=&shapes[result-RECORD];
        if(kind<2){
            provider_shape(result,"Photo",5);
            provider_field(result,"asset",STRING);
            s->rows=12;
        }else if(kind==2){
            provider_shape(result,"Card",4);s->rows=3;
        }else{
            provider_shape(result,"Task",3);s->rows=5;
        }
        provider_field(result,"id",STRING);
        result|=ARRAY;
        provider_reads[i]=format("&selections[%d]",kind);
    }else if(eq(id,"loadWindow")) {
        result=window_provider(i);
    } else if(live_list && eq(id,"events")) {
        result=feed_provider(i);
    } else if(live_list && eq(id,"socketMode")) {
        need(")");need("as");need("shape");need("string");need("else");need("empty");need("(");need(")");need("transient");
        --provider_count;
        bind(binding,(Expr){STRING,"(LIVE_URL[0]?\"socket\":\"fixture\")"},false);
        next();return;
    } else if(eq(id,"history")) {
        result=history_provider(i);
    } else if(service_type(id,false)!=NUMBER) {
        int slot=service_call(id,-1);
        result=provider_result();
        if(result!=service_type(id,false)) fail("wrong service result shape");
        provider_reads[i]=format("service_value(&services[%d])",slot);
    } else if(eq(id,"settings")) {
        char *count=as(expression(0),STRING);
        need(",");
        char *errors=as(expression(0),STRING);
        result=provider_result();
        provider_shape(result,"Settings",2);
        provider_field(result,"count",NUMBER);
        provider_field(result,"errors",NUMBER);
        provider_reads[i]=format("storm_settings(%s,%s)",count,errors);
        storm_used=true;
    } else if(eq(id,"counters") && storm_used) {
        result=provider_result();
        provider_shape(result,"Counters",2);
        provider_field(result,"emitted",NUMBER);
        provider_field(result,"accepted",NUMBER);
        storm_counter=binding;
        provider_reads[i]="storm_counters(&model.storm)";
    } else if(eq(id,"completion") && storm_used) {
        char *wave=as(expression(0),NUMBER);
        need(",");
        int lane=integer();
        if(lane>=128) fail("lane index exceeds 127");
        need(",");
        char *count=as(expression(0),NUMBER);
        need(",");
        char *active=as(expression(0),BOOL);
        result=provider_result();
        provider_shape(result,"Reply",4);
        provider_field(result,"wave",NUMBER);
        provider_field(result,"lane",NUMBER);
        provider_field(result,"ok",BOOL);
        provider_field(result,"message",STRING);
        provider_reads[i]=format("storm_lane(%d,%s,%s,%s)",lane,wave,count,active);
        pending_reads[i]=format("(lanes[%d].token!=0)",lane);
    } else if(eq(id,"exactActivities")) {
        result=provider_result();
        provider_shape(result,"Activities",caltrain?3:2);
        provider_field(result,"linked",BOOL);
        Shape *s=&shapes[result-RECORD];
        Type row=NUMBER;
        for(int j=0;j<s->count;++j) if(eq(s->fields[j],"activities")) row=s->types[j];
        if(!(row&ARRAY) || (row&OPTIONAL)) fail("expected ActivityFact[]");
        row=(Type)(row&~ARRAY);
        provider_shape(row,"ActivityFact",caltrain?5:4);
        provider_field(row,"id",STRING);
        provider_field(row,"kind",STRING);
        if(!caltrain)provider_field(row,"promoted",BOOL);
        provider_field(row,"activityState",STRING);
        activities_used=true;
        provider_reads[i]="activity_records(&model.activities)";
    } else if(eq(id,"exactTime")) {
        if (web_target && !caltrain) {
            result=browser_clock();
            wall_source[i]=device_fact[i]=true;
            pending_reads[i]=failed_reads[i]="0";
        } else {
            result=provider_result();
            provider_field(result,"epochAtZero",NUMBER);
        }
        clock_used=true;
        provider_reads[i]="clock_record(model.epoch)";
    } else if (eq(id,"exactViewport")) {
        need(")");
        char *active=web_target && take("when") ? as(expression(0),BOOL) : NULL;
        result=provider_shape_result();
        Shape *s=&shapes[result-RECORD];
        bool topology=false;
        for (int j=0;j<s->count;++j) {
            char *key=s->fields[j];
            Type t=s->types[j];
            if ((eq(key,"width") || eq(key,"height")) && t==NUMBER) continue;
            if (eq(key,"prefersReducedTransparency") && t==BOOL) { transparency_used=true; continue; }
            if (eq(key,"prefersReducedMotion") && t==BOOL) continue;
            if (web_target && eq(key,"prefersContrast") && t==STRING) {
                viewport_contrast=true;
                continue;
            }
            if (web_target && eq(key,"prefersColorScheme") && t==STRING) {
                viewport_scheme=true;
                continue;
            }
            if (eq(key,"pointer") && t==STRING) continue;
            if (web_target && eq(key,"devicePixelRatio") && (t==NUMBER || t==(NUMBER|OPTIONAL))) {
                topology=viewport_density=true;
                continue;
            }
            if ((web_target || native_model_target) && eq(key,"devicePosture") && t==STRING) {
                topology=viewport_posture=true;
                continue;
            }
            if ((web_target || native_model_target) && t==NUMBER &&
                (eq(key,"horizontalViewportSegments") || eq(key,"verticalViewportSegments"))) {
                topology=viewport_segments=true;
                continue;
            }
            fail("unsupported viewport property '%s'",key);
        }
        viewport_used=true;
        device_fact[i]=true;
        pending_reads[i]=failed_reads[i]="0";
        provider_reads[i]=topology ? "segmented_viewport(&model.viewport,&model.segments)" :
                                     "viewport_record(&model.viewport)";
        if (active && topology) {
            int gate=segment_gates++;
            provider_reads[i]=format("gated_segments(&model.segment_gates[%d],&segment_fields[%d],"
                                     "&model.viewport,&model.segments,%s)",gate,gate,active);
        } else if (active) {
            int gate=viewport_gates++;
            provider_reads[i]=format("gated_viewport(&model.gates[%d],&gate_fields[%d],&model.viewport,%s)",
                                     gate,gate,active);
        }
    } else if (fixture_location && eq(id,"watchPosition")) {
        result=provider_result();
        provider_shape(result,"GeolocationPosition",1);
        provider_reads[i]="NULL";
        pending_reads[i]="1";
        failed_reads[i]="0";
    } else if ((geo_import || fixture_location) && eq(id, "geolocationStatus")) {
        pending_reads[i]=failed_reads[i]="0";
        result = provider_result();
        if (result != geo_type) fail("expected GeolocationStatus");
        geo_used = true;
        provider_reads[i] = "geo_status_record(&model.geo)";
    } else if (geo_import && eq(id, "here")) {
        char *asked = as(expression(0), NUMBER);
        result = provider_result();
        provider_shape(result, "Spot", 1);
        provider_field(result, "text", STRING);
        geo_used = true;
        provider_reads[i] = format("geo_position_record(&model.geo,%s)", asked);
    } else if (fence_import && eq(id,"geofencingStatus")) {
        result=provider_result();
        if(result!=fence_status_type) fail("expected GeofencingStatus");
        provider_reads[i]="fence_status_record(&model.fences)";
    } else if (fence_import && eq(id,"geofences")) {
        result=provider_result();
        if(result!=fence_type) fail("expected Geofence");
        need("[");
        need("]");
        if(take("else")) { need("empty");need("(");need(")"); }
        result=(Type)(result|ARRAY);
        provider_reads[i]="fence_records(&model.fences)";
    } else if (eq(id,"rustConstants")) {
        result=provider_result();
        provider_shape(result,"Constants",2);
        provider_field(result,"label",STRING);
        provider_field(result,"multiplier",NUMBER);
        ProbeConfig values=probe_config(0);
        provider_reads[i]=format("probe_constants(%s,%s)",values.version,values.multiplier);
    } else if (eq(id, "sceneGeometry")) {
        if(flow_used) fail("expected a single geometry source");
        flow_used=true;
        char *scene=as(expression(0),STRING);
        need(",");
        char *elapsed=as(expression(0),NUMBER);
        need(",");
        char *width=as(expression(0),NUMBER);
        result=provider_result();
        need("[");
        need("]");
        provider_shape(result,"Part",8);
        const char *fields[]={"id","outline","clip","color","x","y","w","h"};
        for (int j=0;j<8;++j) provider_field(result,fields[j],j<4?STRING:NUMBER);
        shapes[result-RECORD].rows=14;
        result=(Type)(result|ARRAY);
        provider_reads[i]=format("scene_geometry(%s,%s,%s)",scene,elapsed,width);
    } else if (eq(id, "screen")) {
        char *mode=as(expression(0),STRING);
        need(",");
        char *track=as(expression(0),STRING);
        result=provider_result();
        provider_shape(result,"Feed",2);
        provider_field(result,"live",BOOL);
        provider_field(result,"failed",STRING);
        provider_reads[i]=format("feed_record(&model.feeds[%d],%s,%s)",stream_count++,mode,track);
    } else if ((eq(id,"cards") || eq(id,"posts")) && (!test_oracle || p[strspn(p," \t")]!=')')) {
        if(i>=32) fail("too many providers before card sequence");
        bool posts=eq(id,"posts");
        char *n=as(expression(0),NUMBER);
        result=provider_result();
        need("[");
        need("]");
        Type card=result;
        if(posts) {
            provider_shape(result,"Post",4);
            provider_field(result,"id",STRING);
            provider_field(result,"n",NUMBER);
            provider_field(result,"kind",STRING);
            Shape *s=&shapes[result-RECORD];
            s->period=35;
            for(int j=0;j<s->count;++j) if(eq(s->fields[j],"cards")) card=(Type)(s->types[j]&~ARRAY);
            provider_field(result,"cards",(Type)(card|ARRAY));
            if(card<RECORD || (card&OPTIONAL)) fail("expected nested cards");
        }
        provider_shape(card,"Card",5);
        provider_field(card,"id",STRING);
        provider_field(card,"n",NUMBER);
        provider_field(card,"width",NUMBER);
        provider_field(card,"color",STRING);
        provider_field(card,"label",STRING);
        shapes[card-RECORD].period=5;
        result=(Type)(result|ARRAY);
        provider_reads[i]=format("card_sequence(%d,%d,%s)",i,posts,n);
    } else if (eq(id, "coins") && (!android_worker() || p[strspn(p," \t")]!=')')) {
        char *version=as(expression(0),NUMBER);
        result=provider_result();
        need("[");
        need("]");
        provider_shape(result,"Coin",11);
        const char *fields[]={"id","name","ticker","letter","color","price","change","points"};
        for (int k=0; k<8; ++k) provider_field(result,fields[k],STRING);
        provider_field(result,"up",BOOL);
        provider_field(result,"lastX",NUMBER);
        provider_field(result,"lastY",NUMBER);
        if (shapes[result-RECORD].rows) fail("expected a single market series");
        shapes[result-RECORD].rows=EX_COINS;
        result=(Type)(result|ARRAY);
        provider_reads[i]=format("coins_record(%s)",version);
    } else if (eq(id, "echo")) {
        Expr payload=expression(0);
        // The runner in contract/cli/tests/it/records.rs answers a single
        // record with that same record. A live listener takes three inputs.
        if (test_oracle && payload.type>=RECORD && payload.type<ARRAY) {
            result=provider_result();
            provider_reads[i]=as(payload,result);
        } else if (android_worker() && payload.type>=RECORD && payload.type<ARRAY) {
            result=worker_decl(i,id,&payload);
        } else {
            if (listen_used) fail("only one local listener supported");
            char *path = as(payload, STRING);
            need(",");
            char *on = as(expression(0), BOOL);
            need(",");
            char *takeover = as(expression(0), BOOL);
            result = provider_result();
            provider_shape(result, "Echo", 4);
            provider_field(result, "status", STRING);
            provider_field(result, "supported", BOOL);
            provider_field(result, "waiting", NUMBER);
            Shape *s = &shapes[result - RECORD];
            Type row = NUMBER;
            for (int j = 0; j < s->count; ++j)
                if (eq(s->fields[j], "lines")) row = s->types[j];
            if (!(row & ARRAY) || (row & OPTIONAL) || (row & ~ARRAY) < RECORD) fail("expected echo lines");
            row = (Type)(row & ~ARRAY);
            provider_shape(row, "Line", 2);
            shapes[row-RECORD].rows=EX_ECHO_ROWS;
            provider_field(row, "key", STRING);
            provider_field(row, "text", STRING);
            listen_used = true;
            provider_reads[i] = format("echo_record(&model.listener,%s,%s,%s)", path, on, takeover);
        }
    } else if (test_oracle)
        result=oracle_decl(i,id);
    else if (android_worker())
        result=worker_decl(i,id,NULL);
    else
        fail("unsupported data provider '%s'", id);
    Expr reading=project(result,format("provider%d",i));
    if (result==BOOLS) reading.code=format("number_array(%s)",reading.code);
    bind(binding,reading,false);
    next();
}
static void emit_providers(void) {
    check_visible_keys();
    if (reporter) {
        if (!clock_used) fail("reporter requires a clock");
        puts("#define EX_SENTRY 1");
    }
    if (capture_screens) puts("#define EX_KOMA 1");
    if(storm_used) {
        if(resource_count) fail("cannot combine loopback and HTTPS sources");
        puts("#define EX_STORM 1");
    }
    if (activities_used) {
        puts("#define EX_ACTIVITIES 1");
        if (mutation_count) puts("#define EX_ACTIVITY_SEND 1");
    }
    if(clock_used) puts("#define EX_CLOCK 1");
    if (fence_import) puts("#define EX_FENCES 1");
    if (flow_used || reflow_used) puts("#define EX_FLOW 1");
    if (stream_count) printf("#define EX_STREAMS %d\n",stream_count);
    if (viewport_used) puts("#define EX_VIEWPORT 1");
    if (viewport_gates) printf("static ViewportFields gate_fields[%d];\n",viewport_gates);
    if (segment_gates) printf("static SegmentFields segment_fields[%d];\n",segment_gates);
    if (online_used) puts("#define EX_PAGE_ONLINE 1");
    if (geo_used) puts("#define EX_GEO 1");
    if (listen_used) puts("#define EX_LISTEN 1");
    if (focus_used) puts("#define EX_FOCUS 1");
    for (int i = 0; i < provider_count; ++i)
        printf("static const Json *provider%d;\n", i);
}
