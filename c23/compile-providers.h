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
#include "compile-worker.h"
static bool provider_has_field(Type t, const char *key, Type expected) {
    const Type *field=worker_field(worker_record(t),key);
    return field && *field==expected;
}
static void provider_field(Type t, const char *key, Type expected) {
    if (!worker_record(t)) fail("provider requires a record result");
    if (!provider_has_field(t,key,expected)) fail("provider requires field %s.%s", shapes[t-RECORD].name, key);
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
// An application worker can export the same operation as a local provider.
// Match the typed call and its reply before allocating any local storage.
static bool provider_arguments(const WorkerRead *read, int count, const Type *params) {
    if (read->gate || read->call.count != count) return false;
    for (int j = 0; j < count; ++j)
        if (!worker_compatible(read->call.params[j], params[j])) return false;
    return true;
}

typedef struct {
    const char *name;
    Type type;
} ProviderField;
static bool provider_fields(Type result, const ProviderField *fields) {
    const Shape *record = worker_record(result);
    if (!record) return false;
    for (int j = 0; j < record->count; ++j)
        if (!fields[j].name || !provider_has_field(result, fields[j].name, fields[j].type))
            return false;
    return !fields[record->count].name;
}
#define RETURNS_FIELDS(t, ...) provider_fields(t, (const ProviderField[]){__VA_ARGS__, {0}})

static Type provider_row(Type result, const char *key, int fields, int columns) {
    const Shape *record=worker_record(result);
    const Type *rows=worker_field(record,key);
    if (!rows || !(*rows&ARRAY) || record->count!=fields) return 0;
    Type item=*rows&~ARRAY;
    const Shape *row=worker_record(item);
    return row && row->count==columns ? item : 0;
}
#include "compile-history.h"
#include "compile-live-list.h"
#include "compile-activities.h"
#include "compile-oracle.h"

static int file_reads, file_pages;
static char *word_buffer(void);
static bool directory_source(const WorkerRead *read) {
    static const Type params[]={STRING,NUMBER,STRING,BOOL,BOOL,NUMBER,STRING};
    if (read->call.count!=(int)(sizeof params/sizeof *params)) return false;
    for (int j=0;j<read->call.count;++j)
        if (!worker_compatible(params[j],read->call.params[j])) return false;
    Type dir=read->call.result, item=provider_row(dir,"entries",8,9);
    return item && RETURNS_FIELDS(dir,{"location",STRING},{"up",STRING},{"term",STRING},
           {"page",NUMBER},{"total",NUMBER},{"more",BOOL},{"skipped",NUMBER},{"entries",item|ARRAY}) &&
           RETURNS_FIELDS(item,{"id",STRING},{"name",STRING},{"folder",BOOL},{"file",BOOL},
           {"size",NUMBER},{"modified",NUMBER},{"index",NUMBER},{"line",NUMBER},{"excerpt",STRING});
}
static bool picture_source(Type result) {
    return RETURNS_FIELDS(result,{"source",STRING},{"width",NUMBER},{"height",NUMBER});
}
static void file_read(int i, const char *gate, char *call, char *closed) {
    files_app=true;
    int slot=file_reads++;
    provider_reads[i]=gate ? format("(%s)?%s:%s",gate,call,closed) : call;
    pending_reads[i]=format("file_pending(%d)",slot);
    failed_reads[i]=format("file_failed(%d)",slot);
}

#include "compile-origin.h"
#include "compile-identity.h"
static struct {
    const char *binding, *inputs[4], *edits, *committed, *draft, *discard;
    Type note;
} notes;
static bool note_state(Expr value) {
    for (int i=0;i<bound;++i)
        if (bindings[i].writable && eq(bindings[i].value.code,value.code)) return true;
    return false;
}
static bool note_source(const WorkerRead *read) {
    static const Type params[]={STRING,STRING,NUMBER,NUMBER};
    if (!provider_arguments(read,4,params)) return false;
    Type result=read->call.result, note=provider_row(result,"rows",7,8);
    if (!note || !RETURNS_FIELDS(result, {"rows",note|ARRAY}, {"detail",note}, {"total",NUMBER},
                                 {"page",NUMBER}, {"lastPage",NUMBER}, {"counts",NUMBERS},
                                 {"generation",NUMBER}) ||
        !RETURNS_FIELDS(note, {"id",NUMBER}, {"revision",NUMBER}, {"title",STRING}, {"body",STRING},
                        {"folder",STRING}, {"tags",STRING}, {"pinned",BOOL}, {"done",BOOL})) return false;
    for (int j=0;j<4;++j) if (!note_state(read->args[j])) return false;
    bool editor=false;
    for (int j=0;j<bound;++j)
        if (bindings[j].writable && bindings[j].value.type==(note|OPTIONAL)) editor=true;
    if (!editor) return false;
    if (fieldbook) fail("duplicate note store");
    notes.note=note;
    for (int j=0;j<4;++j) notes.inputs[j]=read->args[j].code;
    return true;
}
static void note_checkpoint(const char *arg);

static int playlist_reads;
static bool playlist_source(const WorkerRead *read) {
    Type result=read->call.result, track=provider_row(result,"tracks",2,4);
    return provider_arguments(read,0,NULL) && track && provider_has_field(result,"seed",NUMBER) &&
           RETURNS_FIELDS(track, {"id",STRING}, {"name",STRING}, {"title",STRING}, {"format",STRING});
}
#include "compile-mutations.h"

#include "compile-reflow.h"

static bool project_input(const char *file);
static const char *const album_assets[] = {
    "assets/north-shore.jpg", "assets/ochre-dunes.jpg", "assets/alpine-water.jpg",
    "assets/winter-ridge.jpg", "assets/glasshouse.jpg", "assets/last-light.jpg", NULL,
};

static bool album_read(int i, const WorkerRead *read) {
    Type result = read->call.result;
    if (!(result & ARRAY) || !provider_arguments(read, 0, NULL)) return false;
    const char *id = read->call.id;
    Type row = result & ~ARRAY;
    int slot, rows;
    if (eq(id, "photos") || (album_used && eq(id, "rows"))) {
        if (!RETURNS_FIELDS(row, {"id", STRING}, {"n", NUMBER}, {"asset", STRING},
                            {"title", STRING}, {"tone", STRING})) return false;
        if (!album_used && android_worker())
            for (int j = 0; album_assets[j]; ++j)
                if (!project_input(album_assets[j])) return false;
        slot = eq(id, "photos") ? 0 : 1;
        rows = 12;
    } else if (album_used && eq(id, "cards")) {
        if (!RETURNS_FIELDS(row, {"id", STRING}, {"title", STRING}, {"body", STRING},
                            {"color", STRING})) return false;
        slot = 2;
        rows = 3;
    } else if (album_used && eq(id, "tasks")) {
        if (!RETURNS_FIELDS(row, {"id", STRING}, {"bit", NUMBER}, {"label", STRING})) return false;
        slot = 3;
        rows = 5;
    } else return false;
    album_used = true;
    shapes[row - RECORD].rows = rows;
    provider_reads[i] = format("&selections[%d]", slot);
    return true;
}

static bool sequence_read(int i, const WorkerRead *read) {
    Type result = read->call.result;
    if (!(result & ARRAY) || !provider_arguments(read, 1, (Type[]){NUMBER})) return false;
    Type row = result & ~ARRAY;
    bool posts = eq(read->call.id, "posts");
    Type card = posts ? provider_row(row, "cards", 4, 5) : row;
    if (posts && !RETURNS_FIELDS(row, {"id", STRING}, {"n", NUMBER}, {"kind", STRING},
                                 {"cards", ARRAY | card})) return false;
    if (!RETURNS_FIELDS(card, {"id", STRING}, {"n", NUMBER}, {"width", NUMBER},
                        {"color", STRING}, {"label", STRING})) return false;
    if (i >= 32) fail("too many providers before card sequence");
    if (posts) shapes[row - RECORD].period = 35;
    shapes[card - RECORD].period = 5;
    provider_reads[i] = format("card_sequence(%d,%d,%s)", i, posts, read->args[0].code);
    return true;
}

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
static int sheet_slots[MAX_PROVIDERS];
static Type sheet_rows, sheet_cell_type;
static void select_sheet_storage(Type edits);

static bool sheet_calculation_read(const WorkerRead *read) {
    const Type *args=read->call.params;
    if (read->call.count!=5 || args[0]!=STRING || !(args[1]&ARRAY) ||
        args[2]!=BOOL || !(args[3]&ARRAY) || args[4]!=NUMBER) return false;
    Type edit=args[1]&~ARRAY, row=args[3]&~ARRAY, output=read->call.result;
    const Type *cells=worker_field(worker_record(row),"cells");
    if (!cells || !(*cells&ARRAY)) return false;
    Type cell=*cells&~ARRAY;
    return provider_has_field(edit,"row",NUMBER) && worker_record(edit)->count==6 &&
           provider_has_field(edit,"column",NUMBER) &&
           provider_has_field(edit,"text",STRING) && provider_has_field(edit,"fill",STRING) &&
           provider_has_field(edit,"height",NUMBER) && provider_has_field(edit,"width",NUMBER) &&
           provider_has_field(row,"index",NUMBER) && provider_has_field(cell,"source",STRING) &&
           provider_has_field(cell,"result",STRING) && provider_has_field(cell,"address",STRING) &&
           provider_has_field(cell,"issue",BOOL) && provider_has_field(cell,"numeric",BOOL) &&
           provider_has_field(cell,"sourceBytes",NUMBER) && provider_has_field(cell,"valueBytes",NUMBER) &&
           provider_has_field(output,"rows",args[3]) && provider_has_field(output,"start",NUMBER) &&
           provider_has_field(output,"columns",LIST);
}

static Expr primary(void);
static Expr record_slice(Expr list);
static void bind_iteration(char *,Expr,char *,char *);
static void add_numeric_helper(char *);
// Stream the requested keys directly into the worker arguments. A table
// can have more rows than fit in a list of column labels.
static char *sheet_sort_argument(int slot) {
    Expr rows=primary();
    while (rows.type>=RECORD && rows.type<ARRAY) {
        need(".");
        rows=record_member(rows);
    }
    if (rows.type!=sheet_rows) fail("expected calculated rows to sort");
    need(".");
    while (take("slice")) {
        rows=record_slice(rows);
        need(".");
    }
    need("map"); need("(");
    bool pair=take("(");
    char *item=name(), *index=pair && take(",") ? name() : NULL;
    if (pair) need(")");
    need("=>");
    int outer=bound;
    bind_iteration(item,(Expr){sheet_rows&~ARRAY,"row"},index,"((double)idx)");
    char *key=as(expression(0),STRING);
    bound=outer;
    need(")"); need(")");
    add_numeric_helper(format(
        "static const char *sheet_key%d(const Json *row,int idx){(void)row;(void)idx;return %s;}",
        slot,key));
    return format("sheet_order(%s,sheet_key%d)",rows.code,slot);
}

static void sheet_read(int i, int slot, char *active, char *args) {
    sheet_slots[i]=slot+1;
    provider_reads[i]=active ? format("sheet_source(%d,%s,(%s)?%s:NULL)",slot,active,active,args)
                             : format("sheet_source(%d,1,%s)",slot,args);
    pending_reads[i]=format("sheet_pending(%d)",slot);
    failed_reads[i]=format("sheet_failed(%d)",slot);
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
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        if (result == NUMBER && provider_arguments(&read, 1, (Type[]){STRING})) {
            if (builder_count >= 256) fail("too many data providers");
            provider_reads[i] = format("count_letters(&objects[%d].root,%s)", builder_count++, read.args[0].code);
        } else emit_worker_read(i, &read);
    } else if (eq(id,"tableText")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (!read.call.count && !read.gate && provider_has_field(result,"text",STRING) &&
            provider_has_field(result,"csv",BOOL) && worker_record(result)->count==2) {
            sheet_app=true;
            sheet_read(i,0,NULL,"\"[]\"");
        } else emit_worker_read(i,&read);
    } else if (eq(id,"calculate")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (sheet_calculation_read(&read)) {
            const Expr *a=read.args;
            sheet_app=true;
            sheet_rows=a[3].type;
            sheet_cell_type=*worker_field(worker_record(sheet_rows&~ARRAY),"cells")&~ARRAY;
            select_sheet_storage(a[1].type);
            sheet_read(i,1,read.gate,format("sheet_calculation(%s,%s,%s,%s,%s)",
                       a[0].code,a[1].code,a[2].code,a[3].code,a[4].code));
        } else emit_worker_read(i,&read);
    } else if (sheet_rows && eq(id,"sortRows")) {
        char *args=sheet_sort_argument(i);
        char *active=take("when") ? as(expression(0),BOOL) : NULL;
        result=provider_shape_result();
        provider_field(result,"ascending",STRING);
        provider_field(result,"descending",STRING);
        sheet_read(i,2,active,args);
    } else if (eq(id,"folder") || eq(id,"folderNames") || eq(id,"fileText") ||
               eq(id,"filePicture") || eq(id,"thumbnails")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        const Expr *a=read.args;
        int slot=file_reads, n=read.call.count;
        if (eq(id,"folder") && directory_source(&read)) {
            char *call=format("files_directory(%d,%d,%s,%s,%s,%s,%s,%s,%s)",slot,file_pages++,
                              a[0].code,a[1].code,a[2].code,a[3].code,a[4].code,a[5].code,a[6].code);
            file_read(i,read.gate,call,format("file_close(%d)",slot));
        } else if (eq(id,"folderNames") && n==4 && string_type(a[0].type) &&
                   string_type(a[1].type) && a[2].type==BOOL && a[3].type==NUMBER && result==LIST) {
            char *out=word_buffer();
            char *call=format("files_names(%d,%s,%s,%s,%s,%s)",slot,out,
                              a[0].code,a[1].code,a[2].code,a[3].code);
            file_read(i,read.gate,call,format("files_names_close(%d,%s)",slot,out));
            bind(binding,(Expr){WORDS,format("(%s)",out)},false);
            next();return;
        } else if (eq(id,"thumbnails") && n==1 && (a[0].type==LIST || a[0].type==WORDS) && result==LIST) {
            provider_reads[i]="NULL";
            pending_reads[i]=failed_reads[i]="0";
            Expr items=a[0];
            if (read.gate) items.code=format("((%s)?%s:%s)",read.gate,items.code,
                                             items.type==WORDS ? word_buffer() : list_buffer());
            bind(binding,items,false);
            next();return;
        } else if (n==1 && string_type(a[0].type) &&
                   ((eq(id,"fileText") && result==STRING) || (eq(id,"filePicture") && picture_source(result)))) {
            char *call=format("files_preview(%d,%d,%s)",slot,result==STRING?1:2,a[0].code);
            file_read(i,read.gate,call,format("file_close(%d)",slot));
        } else emit_worker_read(i,&read);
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
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (note_source(&read)) {
            fieldbook=true;
            notes.binding=binding;
            provider_reads[page_focus_slot]="book_page()";
            provider_reads[i]=format("book_list(%s,%s,%s,%s)",notes.inputs[0],notes.inputs[1],
                                     notes.inputs[2],notes.inputs[3]);
            pending_reads[i]=failed_reads[i]="0";
        } else emit_worker_read(i,&read);
    } else if (fieldbook && eq(id,"writingStats")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (read.gate && read.call.count==1 && read.args[0].type==STRING &&
            RETURNS_FIELDS(result, {"words",NUMBER}, {"minutes",NUMBER}, {"characters",NUMBER})) {
            provider_reads[i]=format("((%s)?book_stats(%s):NULL)",read.gate,read.args[0].code);
            pending_reads[i]=failed_reads[i]="0";
        } else emit_worker_read(i,&read);
    } else if (eq(id,"playlist")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (playlist_source(&read)) {
            player=true;
            provider_reads[i]="player_queue";
            failed_reads[i]="!player_queue";
            pending_reads[i]="0";
        } else emit_worker_read(i,&read);
    } else if (eq(id,"conversationText")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (!read.call.count && !read.gate && result==STRING) {
            // Resolve the source after its consumers have been checked.
            conversation_input[i]=true;
            worker_read_slot[i]=-1;
            pending_reads[i]="0";
            failed_reads[i]=format("!provider%d",i);
        } else emit_worker_read(i,&read);
    } else if (eq(id,"history")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (!document_history_read(i,&read) && !synthetic_history(i,&read)) emit_worker_read(i,&read);
    } else if (chat_history && eq(id,"embeddedPicture")) {
        WorkerRead read=worker_read_decl(id,NULL);
        result=read.call.result;
        if (read.gate && read.call.count==1 && read.args[0].type==STRING && picture_source(result)) {
            provider_reads[i]=format("((%s)?document_picture(%s):NULL)",read.gate,read.args[0].code);
            failed_reads[i]=format("!provider%d",i);
            pending_reads[i]="0";
        } else emit_worker_read(i,&read);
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
    } else if (eq(id, "photos") || (album_used && (eq(id, "rows") || eq(id, "tasks")))) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        if (!album_read(i, &read)) emit_worker_read(i, &read);
    } else if (eq(id,"loadWindow")) {
        result=window_provider(i,id);
    } else if(live_list && eq(id,"events")) {
        result=feed_provider(i);
    } else if(live_list && eq(id,"socketMode")) {
        need(")");need("as");need("shape");need("string");need("else");need("empty");need("(");need(")");need("transient");
        --provider_count;
        bind(binding,(Expr){STRING,"(LIVE_URL[0]?\"socket\":\"fixture\")"},false);
        next();return;
    } else if(service_type(id,false)!=NUMBER) {
        int slot=service_call(id,-1);
        result=provider_result();
        if(result!=service_type(id,false)) fail("wrong service result shape");
        provider_reads[i]=format("service_value(&services[%d])",slot);
    } else if (eq(id, "settings")) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        if (provider_arguments(&read, 2, (Type[]){STRING, STRING}) &&
            RETURNS_FIELDS(result, {"count", NUMBER}, {"errors", NUMBER})) {
            provider_reads[i] = format("storm_settings(%s,%s)", read.args[0].code, read.args[1].code);
            storm_used = true;
        } else emit_worker_read(i, &read);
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
    } else if (eq(id, "rustConstants")) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        if (provider_arguments(&read, 0, NULL) &&
            RETURNS_FIELDS(result, {"label", STRING}, {"multiplier", NUMBER}) &&
            (!android_worker() || project_input("data/src/probe.rs"))) {
            ProbeConfig values = probe_config(0);
            provider_reads[i] = format("probe_constants(%s,%s)", values.version, values.multiplier);
        } else emit_worker_read(i, &read);
    } else if (eq(id, "sceneGeometry")) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        Type row = result & ~ARRAY;
        if (provider_arguments(&read, 3, (Type[]){STRING, NUMBER, NUMBER}) && (result & ARRAY) &&
            RETURNS_FIELDS(row, {"id", STRING}, {"outline", STRING}, {"clip", STRING}, {"color", STRING},
                           {"x", NUMBER}, {"y", NUMBER}, {"w", NUMBER}, {"h", NUMBER})) {
            if (flow_used) fail("expected a single geometry source");
            flow_used = true;
            shapes[row - RECORD].rows = 14;
            provider_reads[i] = format("scene_geometry(%s,%s,%s)", read.args[0].code,
                                       read.args[1].code, read.args[2].code);
        } else emit_worker_read(i, &read);
    } else if (eq(id, "screen")) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        if (provider_arguments(&read, 2, (Type[]){STRING, STRING}) &&
            RETURNS_FIELDS(result, {"live", BOOL}, {"failed", STRING})) {
            provider_reads[i] = format("feed_record(&model.feeds[%d],%s,%s)", stream_count++,
                                       read.args[0].code, read.args[1].code);
        } else emit_worker_read(i, &read);
    } else if ((eq(id, "cards") || eq(id, "posts")) && (!test_oracle || p[strspn(p, " \t")] != ')')) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        if (!album_read(i, &read) && !sequence_read(i, &read)) emit_worker_read(i, &read);
    } else if (eq(id, "coins")) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        Type row = result & ~ARRAY;
        if (provider_arguments(&read, 1, (Type[]){NUMBER}) && (result & ARRAY) &&
            RETURNS_FIELDS(row, {"id", STRING}, {"name", STRING}, {"ticker", STRING}, {"letter", STRING},
                           {"color", STRING}, {"price", STRING}, {"change", STRING}, {"points", STRING},
                           {"up", BOOL}, {"lastX", NUMBER}, {"lastY", NUMBER})) {
            if (shapes[row - RECORD].rows) fail("expected a single market series");
            shapes[row - RECORD].rows = EX_COINS;
            provider_reads[i] = format("coins_record(%s)", read.args[0].code);
        } else emit_worker_read(i, &read);
    } else if (eq(id, "echo")) {
        WorkerRead read = worker_read_decl(id, NULL);
        result = read.call.result;
        Type row = provider_row(result, "lines", 4, 2);
        // The records test oracle echoes a single record unchanged.
        if (test_oracle && read.call.count == 1 && worker_record(read.args[0].type)) {
            provider_reads[i] = as(read.args[0], result);
        } else if (provider_arguments(&read, 3, (Type[]){STRING, BOOL, BOOL}) &&
                   RETURNS_FIELDS(result, {"status", STRING}, {"supported", BOOL}, {"waiting", NUMBER},
                                  {"lines", ARRAY | row}) &&
                   RETURNS_FIELDS(row, {"key", STRING}, {"text", STRING})) {
            if (listen_used) fail("only one local listener supported");
            shapes[row - RECORD].rows = EX_ECHO_ROWS;
            listen_used = true;
            provider_reads[i] = format("echo_record(&model.listener,%s,%s,%s)", read.args[0].code,
                                       read.args[1].code, read.args[2].code);
        } else emit_worker_read(i, &read);
    } else if (test_oracle)
        result=oracle_decl(i,id);
    else if (android_worker())
        result=worker_decl(i,id,NULL);
    else
        fail("unsupported data provider '%s'", id);
    bind(binding,project(result,format("provider%d",i)),false);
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
    if (reflow_used && scroll_action) puts("#define EX_REFLOW_SCROLL 1");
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
