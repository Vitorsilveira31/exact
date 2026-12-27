// Typed fields and call arguments for the contacts and calendar interfaces.
// Providers receive object literals and return ordinary JSON projections.
static bool contacts_import, calendar_import;
static Type info_type, page_type, selection_type, people_status, calendar_status, calendar_list,
    event_page, event_type, editor_type;
static void import_contacts(void) {
    contacts_import = true;
    people_status = imported_shape((Shape){.name = "ContactsStatus",
                                           .fields = {"available", "state", "access"},
                                           .types = {BOOL, STRING, STRING},
                                           .count = 3});
    info_type = imported_shape((Shape){.name = "ContactInfo",
                                       .fields = {"name", "email", "id"},
                                       .types = {LIST | OPTIONAL, LIST | OPTIONAL, STRING | OPTIONAL},
                                       .count = 3});
    page_type = imported_shape((Shape){.name = "ContactPage",
                                       .fields = {"contacts", "next"},
                                       .types = {info_type | ARRAY, STRING | OPTIONAL},
                                       .count = 2});
    selection_type = imported_shape((Shape){
        .name = "ContactSelection", .fields = {"contacts"}, .types = {info_type | ARRAY}, .count = 1});
}
static void import_calendar(void) {
    calendar_import = true;
    calendar_status = imported_shape((Shape){.name = "CalendarStatus",
                                             .fields = {"available", "state", "access", "editor"},
                                             .types = {BOOL, STRING, STRING, BOOL},
                                             .count = 4});
    Type calendar = imported_shape((Shape){
        .name = "CalendarInfo", .fields = {"id", "title"}, .types = {STRING, STRING}, .count = 2});
    calendar_list = imported_shape((Shape){
        .name = "CalendarList", .fields = {"calendars"}, .types = {calendar | ARRAY}, .count = 1});
    Type apple = imported_shape((Shape){.name = "AppleCalendarEvent"});
    event_type = imported_shape((Shape){
        .name = "CalendarEvent",
        .fields = {"id", "uid", "calendarId", "title", "description", "start", "timeZone", "duration",
                   "showWithoutTime", "location", "url", "status", "freeBusyStatus", "recurrenceId",
                   "utcStart", "utcEnd", "apple"},
        .types = {STRING | OPTIONAL, STRING | OPTIONAL, STRING | OPTIONAL, STRING, STRING | OPTIONAL,
                  STRING, STRING | OPTIONAL, STRING, BOOL, STRING | OPTIONAL, STRING | OPTIONAL, STRING,
                  STRING, STRING | OPTIONAL, NUMBER | OPTIONAL, NUMBER | OPTIONAL, apple | OPTIONAL},
        .count = 17});
    event_page = imported_shape((Shape){.name = "EventPage",
                                        .fields = {"events", "next"},
                                        .types = {event_type | ARRAY, STRING | OPTIONAL},
                                        .count = 2});
    editor_type = imported_shape(
        (Shape){.name = "EventEditorResult", .fields = {"action"}, .types = {STRING}, .count = 1});
}
static int builder_count;
static char *object_call(char *entries, int count) {
    if (count > 24 || builder_count == 256) fail("record constructor capacity exceeded");
    return format("build_object(&objects[%d],(Json[]){%s{0}},%d)", builder_count++, entries, count);
}
static char *field_init(const char *key, Type t) {
    bool optional = t & OPTIONAL;
    if (optional) {
        if (take("none")) return format("{.key=\"%s\",.kind=J_NULL},", key);
        if(!take("some")) {
            if (!web_target && (t&~OPTIONAL)<RECORD) fail("expected optional scalar literal");
            // Optional members and state already have the tagged Json
            // representation. Keep null distinct from a missing argument.
            return format("nested_object(\"%s\",%s),",key,as(expression(0),t));
        }
        need("(");
        t = (Type)(t & ~OPTIONAL);
    }
    bool numbers=t==NUMBERS || t==BOOLS;
    char *v = numbers && take("[]") ? "((Numbers){0})" :
              (t&ARRAY) && take("[]") ? "NULL" : as(expression(0), t);
    if (optional) need(")");
    if (t == NUMBER || t == BOOL)
        return format("{.key=\"%s\",.kind=%s,.number=%s},", key, t == BOOL ? "J_BOOL" : "J_NUMBER", v);
    if (string_type(t)) return format("{.key=\"%s\",.kind=J_STRING,.text=%s},", key, v);
    if (numbers) {
        if (builder_count==256) fail("too many number arrays");
        return format("numbers_field(\"%s\",&objects[%d],%s,%d),",key,builder_count++,v,t==BOOLS);
    }
    if (t == LIST) {
        if (builder_count==256) fail("too many string arrays");
        return format("strings_field(\"%s\",&objects[%d],%s),",key,builder_count++,v);
    }
    if (t >= RECORD) return format("nested_object(\"%s\",%s),", key, v);
    fail("unsupported record field '%s'", key);
}
static Expr construct_record(Type t) {
    Shape *s = &shapes[t - RECORD];
    if (s->vocabulary) fail("expected a string literal for '%s'", s->name);
    bool seen[MAX_FIELDS] = {0};
    char *entries = "";
    for (int j = 0; j < s->count; ++j) {
        if (j) need(",");
        char *key = name();
        int k = 0;
        while (k < s->count && !eq(key, s->fields[k]))
            ++k;
        if (k == s->count || seen[k]) fail("unknown or duplicate field '%s'", key);
        seen[k] = true;
        need("=");
        entries = format("%s%s", entries, field_init(key, s->types[k]));
    }
    need(")");
    return (Expr){t, object_call(entries, s->count)};
}
static struct {
    char *name, *args, *when;
    int mutation;
} services[32];
static int service_count;
static Type stock_type, crop_type;
static bool frame_module, camera_module, label_module, paste_module;
static bool reporter;
static Type location_permission;
static Type service_type(const char *id, bool action) {
    if (action && location_permission && eq(id,"geolocationPermission")) return location_permission;
    if (reporter && action) {
        if (eq(id,"checkoutDisplayed")) return BOOL;
        if (eq(id,"sendFeedback") || eq(id,"applyCoupon") || eq(id,"sendMessage")) return STRING;
    }
    if(action && frame_module && eq(id,"enable")) return STRING;
    if(action && crop_type && eq(id,"edit")) return crop_type;
    if(action && stock_type && eq(id,"tally")) return stock_type;
    if(action && camera_module && eq(id,"requestCamera")) return BOOL;
    if(action && paste_module && eq(id,"copyLabel")) return BOOL;
    if (contacts_import) {
        if (action && eq(id, "selectContacts")) return selection_type;
        if (!action && eq(id, "contactsStatus")) return people_status;
        if (!action && eq(id, "queryContacts")) return page_type;
    }
    if (calendar_import) {
        if (action && eq(id, "saveEvent")) return event_type;
        if (action && eq(id, "showEventEditor")) return editor_type;
        if (action && eq(id, "requestFullCalendarAccess")) return calendar_status;
        if (!action && eq(id, "calendarStatus")) return calendar_status;
        if (!action && eq(id, "calendars")) return calendar_list;
        if (!action && eq(id, "calendarEvents")) return event_page;
    }
    return NUMBER;
}
static int service_call(char *id, int mutation) {
    if (service_count == 32) fail("too many service sites");
    int slot = service_count++;
    services[slot].name = id;
    services[slot].mutation = mutation;
    char *entries = "";
    int count = 0;
    if (eq(id,"checkoutDisplayed")) {
        const char *keys[]={"epochAtZero","initialAt","fullAt"};
        for (int j=0; j<3; ++j) {
            if (j) need(",");
            entries=format("%s%s",entries,field_init(keys[j],NUMBER));
        }
        count=3;
    } else if (eq(id,"sendFeedback")) {
        char *event=field_init("eventId",STRING);
        need(",");
        entries=format("%s%s",event,field_init("message",STRING));
        count=2;
    } else if (eq(id,"tally")) {
        need("code");need("=");
        char *code=field_init("code",STRING);
        need(",");need("change");need("=");
        entries=format("%s%s",code,field_init("change",STRING));
        count=2;
    } else if(eq(id,"copyLabel")) {
        need("text");need("=");
        entries=field_init("text",STRING);
        count=1;
    } else if (eq(id, "queryContacts") || eq(id, "selectContacts")) {
        need("properties");
        need("=");
        char *list = as(expression(0), LIST);
        entries = format("strings_field(\"properties\",&objects[%d],%s),", builder_count++, list);
        if (builder_count >= 256) fail("too many record constructors");
        count = 1;
        if (take(",")) {
            need("multiple");
            need("=");
            entries = format("%s%s", entries, field_init("multiple", BOOL));
            ++count;
        }
    } else if (eq(id, "saveEvent") || eq(id, "showEventEditor")) {
        need("event");
        need("=");
        entries = field_init("event", event_type);
        count = 1;
    } else if (eq(id, "calendarEvents")) {
        for (int j = 0; j < 2; ++j) {
            if (j) need(",");
            char *key = j ? "end" : "start";
            need(key);
            need("=");
            space();
            char *begin = p;
            while (digit(*p))
                ++p;
            if (begin == p || p - begin > 15) fail("expected integral epoch in milliseconds");
            entries = format("%s{.kind=J_NUMBER,.key=\"%s\",.number=%.*s.0},", entries, key,
                             (int)(p - begin), begin);
        }
        count = 2;
    }
    services[slot].args = object_call(entries, count);
    return slot;
}
static void emit_services(void) {
    if (builder_count) printf("static ObjectStorage objects[%d];\n", builder_count);
    if (!service_count) return;
    if(contacts_import||calendar_import) puts("#define EX_CONTACTS 1");
    printf("#define EX_SERVICES %d\nstatic Service services[EX_SERVICES];\n",
           service_count);
    for (int j = 0; j < service_count; ++j)
        if (services[j].mutation >= 0) {
            puts("#define EX_SERVICE_RESULTS 1");
            break;
        }
}
static void init_services(void) {
    for (int j = 0; j < service_count; ++j) {
        printf("service_init(&services[%d],\"%s\",%d);\n", j, services[j].name, services[j].mutation);
        if (services[j].mutation < 0 && !services[j].when)
            printf("service_start(&model.calls[%d],%s);\n", j, services[j].args);
    }
}
static char *row_maps[256];
static bool row_matches[256];
static bool row_numbers[256], mapped_list[256], list_join[256];
static bool row_sort[256], row_text[256], row_sums[256], row_indices[256];
static int row_map_count;
// A map, every or some over an immutable sequence can use a helper
// per expression. Nested maps finish their own traversal before the
// surrounding callback consumes the value.
static bool predicate_words[256], predicate_rows[256], predicate_every[256];
static Expr sequence_op(Expr input,bool mapping,bool every) {
    need("(");
    bool pair=take("(");
    char *element=name(), *index=pair && take(",")?name():NULL;
    if (pair)need(")");
    need("=>");
    int saved=bound;
    bool rows=input.type&ARRAY;
    bool words=input.type==WORDS;
    bind(element,(Expr){rows?input.type&~ARRAY:STRING,rows?"row":words?"xs->word[idx]":"xs->item[idx]"},false);
    if (index)bind(index,(Expr){NUMBER,"idx"},false);
    Expr body=expression(0);
    bound=saved;need(")");
    if (row_map_count==256)fail("too many sequence operations");
    int n=row_map_count++;
    row_maps[n]=body.code;
    if(!mapping) {
        as(body,BOOL);
        predicate_rows[n]=rows;
        predicate_words[n]=words;
        predicate_every[n]=every;
        return (Expr){BOOL,format("predicate%d(%s)",n,input.code)};
    }
    if (body.type==BOOL) {
        row_numbers[n]=true;
        mapped_list[n]=!rows;
        return (Expr){NUMBERS,format("flags%d(%s)",n,input.code)};
    }
    as(body,STRING);
    mapped_list[n]=true;
    if (take(".")) {
        need("join");need("(");char *sep=as(expression(0),STRING);need(")");
        list_join[n]=true;
        return (Expr){STRING,format("map_labels%d(%s,%s,%s)",n,buffer(),input.code,sep)};
    }
    return (Expr){LIST,format("map_labels%d(%s,%s)",n,list_buffer(),input.code)};
}
// Scalar maps immediately joined to a string never materialize a list.
static Expr map_join(Expr list) {
    if (row_map_count == 256) fail("too many string maps");
    need("(");
    bool wrapped = take("(");
    char *key = name();
    if (wrapped) need(")");
    need("=>");
    int before = bound;
    bind(key, (Expr){(Type)(list.type & ~ARRAY), "row"}, false);
    Expr mapped=expression(0);
    bound = before;
    need(")");
    if (mapped.type==NUMBER) {
        int i=row_map_count++;
        row_sums[i]=true;
        row_maps[i]=mapped.code;
        return (Expr){NUMBER,format("map_sum%d(%s)",i,list.code)};
    }
    if (mapped.type==STRING && !take(".")) {
        int i=row_map_count++;
        row_text[i]=true;
        row_maps[i]=mapped.code;
        return (Expr){LIST,format("map_strings%d(%s,%s)",i,list_buffer(),list.code)};
    }
    if (mapped.type==BOOL)need(".");
    if (mapped.type==BOOL && take("includes")) {
        need("(");
        char *want=as(expression(0),BOOL);
        need(")");
        int i=row_map_count++;
        row_matches[i]=true;
        row_maps[i]=mapped.code;
        return (Expr){BOOL,format("map_contains%d(%s,%s)",i,list.code,want)};
    }
    char *value=as(mapped,STRING);
    if (take("indexOf")) {
        need("(");char *target=as(expression(0),STRING);need(")");
        int i=row_map_count++;
        row_indices[i]=true;
        row_maps[i]=value;
        return (Expr){NUMBER,format("row_index%d(%s,%s)",i,list.code,target)};
    }
    need("join");
    need("(");
    char *sep = as(expression(0), STRING);
    need(")");
    int i = row_map_count++;
    row_maps[i] = value;
    return (Expr){STRING, format("map_join%d(%s,%s)", i, list.code, sep)};
}
static void emit_maps(void) {
    for (int i = 0; i < row_map_count; ++i) {
        if(predicate_rows[i] || predicate_words[i]) {
            printf("static int predicate%d(const %s *xs){",i,predicate_rows[i]?"Json":"Words");
            if (predicate_words[i])printf("for(int idx=0;idx<xs->count;++idx){");
            else printf("int idx=0;for(const Json *row=xs?xs->first:NULL;row;row=row->next,++idx){(void)idx;");
            printf("if((!!(%s))!=%d)return %d;}return %d;}\n",row_maps[i],predicate_every[i],
                !predicate_every[i],predicate_every[i]);
            continue;
        }
        if(row_numbers[i]) {
            printf("static Numbers flags%d(const %s *xs){Numbers flags={0};",i,mapped_list[i]?"List":"Json");
            if(mapped_list[i])printf("for(int idx=0;idx<xs->count;++idx){");
            else printf("for(const Json *row=xs?xs->first:NULL;row;row=row->next){");
            printf("if(flags.count==(int)(sizeof flags.items/sizeof flags.items[0])){overflow=1;break;}"
                   "flags.items[flags.count++]=!!(%s);}return flags;}\n",row_maps[i]);
            continue;
        }
        if(mapped_list[i]) {
            if(list_join[i])
                printf("static const char *map_labels%d(char *out,const List *xs,const char *sep){int n=0;"
                    "for(int idx=0;idx<xs->count;++idx){if(idx)n=append_text(out,CAP,n,sep);"
                    "n=append_text(out,CAP,n,%s);}out[n]=0;return out;}\n",i,row_maps[i]);
            else
                printf("static const List *map_labels%d(List *out,const List *xs){out->count=xs->count;"
                    "for(int idx=0;idx<xs->count;++idx){int n=append_text(out->item[idx],sizeof out->item[idx],0,%s);"
                    "out->item[idx][n]=0;}return out;}\n",i,row_maps[i]);
            continue;
        }
        if (row_sort[i]) {
            printf("static const Json *sort_page%d(const Json *list){static FilePage page;"
                   "int n=0;for(const Json *row=list?list->first:NULL;row;row=row->next)"
                   "file_insert(&page,n++,row,%s);return file_link(&page,n);}\n",i,row_maps[i]);
            continue;
        }
        if (row_text[i]) {
            printf("static const List *map_strings%d(List *out,const Json *list){out->count=0;"
                   "for(const Json *row=list?list->first:NULL;row;row=row->next){"
                   "if(out->count>=(int)(sizeof out->item/sizeof out->item[0])){overflow=1;break;}"
                   "int n=append_text(out->item[out->count],256,0,%s);out->item[out->count++][n]=0;}"
                   "return out;}\n",i,row_maps[i]);
            continue;
        }
        if (row_indices[i]) {
            printf("static int row_index%d(const Json *list,const char *wanted){int n=0;"
                   "for (const Json *row=list?list->first:NULL;row;row=row->next,++n){"
                   "if (equal(%s,wanted))return n;}return -1;}\n",i,row_maps[i]);
            continue;
        }
        if (row_sums[i]) {
            printf("static double map_sum%d(const Json *list){double total=0;"
                   "for(const Json *row=list?list->first:NULL;row;row=row->next){"
                   "total+=%s;}return total;}\n",i,row_maps[i]);
            continue;
        }
        if (row_matches[i]) {
            printf("static int map_contains%d(const Json *list,int want){"
                   "for (const Json *row=list?list->first:NULL;row;row=row->next){"
                   "if (!!(%s)==!!want) return 1;}return 0;}\n",i,row_maps[i]);
            continue;
        }
        printf("static const char *map_join%d(const Json *list,const char *sep){static char "
               "out[" , i);
        printf("%s];\n",sheet_app?"2*CAP":"JSON_BYTES*2");

        puts("int n=0; for(const Json *row=list?list->first:NULL;row;row=row->next){"
             "if(row!=list->first)n=append_text(out,sizeof out,n,sep);");
        printf("n=append_text(out,sizeof out,n,%s);if(overflow)break;}out[n]=0;return out;}\n",
               row_maps[i]);
    }
}
