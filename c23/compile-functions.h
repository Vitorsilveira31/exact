#include "zone-names.h"

// A generated numeric map receives its free variables as arguments, so
// callbacks can use action locals as well as state and derived values.
typedef struct NumericMap {
    struct NumericMap *outer;
    int first, count;
    bool track_loads, loads;
    Binding *captures[32];
    char *params, *args, *item, *first_capture, *direct_lookup;
} NumericMap;
static bool selection_index, component_derive, derive_budget;
static Expr component_argument(Expr value, Type t) {
    if (t==NUMBERS && value.type==RANGE) {
        lazy_ranges=true;
        return value;
    }
    return typed_argument(value,t);
}
static NumericMap *numeric_map;
static char *numeric_helpers[512];
static int numeric_count;
static void add_numeric_helper(char *body) {
    if (numeric_count == 512) fail("too many numeric helpers");
    numeric_helpers[numeric_count++] = body;
}
static Expr captured_value(NumericMap *map, Binding *binding) {
    if (!map || binding >= bindings + map->first) return binding->value;
    int i = 0;
    while (i < map->count && map->captures[i] != binding) ++i;
    if (i == map->count) {
        if (i == 32) fail("too many values captured by map");
        Expr arg = captured_value(map->outer, binding);
        const char *type = ctype_name(arg.type);
        if (!type) fail("unsupported map capture");
        map->captures[map->count++] = binding;
        map->params = format("%s,%s c%d", map->params, type, i);
        map->args = format("%s,%s", map->args, arg.code);
    }
    char *code=format("c%d",i);
    // Charge the read inside the callback, including short-circuiting and
    // conditional expressions. Capture by value alone would charge it once.
    if (map->track_loads && look_bindings[binding-bindings].name==binding->name) {
        code=format("(load_derive(),%s)",code);
        map->loads=derive_budget=lazy_ranges=true;
    }
    if (!i) map->first_capture=code;
    return (Expr){binding->value.type,code};
}
// A callback can reuse its object and text buffers on every iteration.
// Copy the full result before invoking it again, including nested arrays.
static int mapped_rows, projected_strings;
static bool record_maps, mapped_type[ARRAY], ordered_type[ARRAY], ordered_projection;
static bool nested_row(Type t) { return t==NUMBERS || t==LIST; }
static bool matrix_type(Type t) { return t==MATRIX || t==TEXT_ROWS; }
static char *row_field(Expr x) {
    if (builder_count>=256) fail("too many nested lists");
    int slot=builder_count++;
    if (text_list(x.type)) return format("strings_field(NULL,&objects[%d],%s)",slot,x.code);
    return format("numbers_field(NULL,&objects[%d],%s,0)",slot,as(x,NUMBERS));
}
static Expr map_records(Expr source, Expr value, NumericMap *map) {
    record_maps=true;
    if (web_target && source.type==RANGE && strspn(source.code,"0123456789")==strlen(source.code)) {
        int length=atoi(source.code);
        if (length>mapped_rows && length<=2048) mapped_rows=length;
    }
    Type result;
    if (nested_row(value.type)) {
        result=value.type==LIST ? TEXT_ROWS : MATRIX;
        char *field=row_field(value);
        int slot=builder_count-1;
        value.code=format("((objects[%d].root=%s),&objects[%d].root)",slot,field,slot);
    } else {
        mapped_type[value.type]=true;
        result=value.type|ARRAY;
    }
    int id=numeric_count;
    bool range=source.type==RANGE, records=(source.type&ARRAY) || matrix_type(source.type), strings=text_list(source.type);
    const char *param=range?"double":ctype_name(source.type);
    const char *size=range?"record_range(xs)":records?"json_count(xs)":strings?"xs->count":"xs.count";
    add_numeric_helper(format(
        "static const Json *records%d(%s xs%s){static RecordMap storage;"
        "int n=%s;record_begin(&storage);%s%s"
        "for(int i=0;i<n && !overflow;++i%s){record_push(&storage,%s);}"
        "return overflow?NULL:&storage.root;}",
        id,param,map->params,size,map->loads?"load_derive();":"",records?"const Json *row=xs?xs->first:NULL;":"",
        records?",row=row->next":"",value.code));
    // Empty inputs must not force captured expressions.
    if (map->count) {
        add_numeric_helper(format("static %s record_input%d;",param,id));
        const char *test=range?"record_input%d!=0":records?"json_count(record_input%d)":
                         strings?"record_input%d->count":"record_input%d.count";
        return (Expr){result,format(
            "((record_input%d=%s),%s?records%d(record_input%d%s):&empty_records)",
            id,source.code,format(test,id),id,id,map->args)};
    }
    return (Expr){result,format("records%d(%s)",id,source.code)};
}
// Arrow parameters and loop variables may shadow outer bindings. The
// body can still capture other values from that scope.
static void bind_iteration(char *item, Expr input, char *index, char *offset) {
    int outer=scope;
    scope=bound;
    bind(item,input,false);
    if (index) bind(index,(Expr){NUMBER,offset},false);
    scope=outer;
}
// A numeric range projection can be consumed as a list or just measured.
// A length read still evaluates the callback and observes any refusal, but
// it never stores the rows. Other consumers keep the concrete list bound.
static struct { char *materialized, *length; } range_maps[512];
static char *numeric_length(Expr x) {
    for (int i=0;i<numeric_count;++i)
        if (range_maps[i].materialized==x.code) return range_maps[i].length;
    return format("(%s).count",x.code);
}
static Expr range_projection(Expr source, Expr value, NumericMap *map, bool filter) {
    int k=numeric_count;
    derive_budget=lazy_ranges=true;
    char *guard=filter ? format("if(!(%s))continue;",as(value,BOOL)) : "";
    char *item=filter ? "((double)i)" : value.code;
    add_numeric_helper(format(
        "[[maybe_unused]] static Numbers output%d;"
        "[[maybe_unused]] static int extent%d;"
        "[[maybe_unused]] static int project%d(Numbers *out,int n%s){int kept=0;"
        "for(int i=0;i<n && !overflow;++i){%sdouble item=%s;"
        "if(out){if(kept>=EX_NUMBER_CAP){overflow=1;break;}out->items[kept]=item;}++kept;}"
        "if(out){out->count=kept;}return kept;}",
        k,k,k,map->params,guard,item));
    // Evaluate the input once. An empty range must not force captures.
    range_maps[k].length=format("(range_input(&extent%d,range_count(%s),NULL)?project%d(NULL,extent%d%s):0)",
                                 k,source.code,k,k,map->args);
    char *list=format("((void)(range_input(&extent%d,range_count(%s),&output%d)&&"
                      "project%d(&output%d,extent%d%s)),output%d)",k,source.code,k,k,k,k,map->args,k);
    range_maps[k].materialized=list;
    return (Expr){NUMBERS,list};
}
static Expr map_numbers(Expr source) {
    need("(");
    bool indexed = take("(");
    char *item = name(), *index = NULL;
    if (indexed) {
        need(",");
        index = name();
        need(")");
    }
    need("=>");
    bool range = source.type == RANGE;
    NumericMap map = {.outer=numeric_map, .first=bound, .params="", .args="",
                      .track_loads=range && component_derive};
    numeric_map = &map;
    bind_iteration(item,(Expr){NUMBER,range ? "((double)i)" : "xs.items[i]"},index,"((double)i)");
    Expr value = expression(0);
    numeric_map = map.outer;
    bound = map.first;
    need(")");
    int k = numeric_count;
    if (((value.type>=RECORD && value.type<ARRAY) || nested_row(value.type))) return map_records(source,value,&map);
    char *input = range ? "double count" : "Numbers xs";
    if (value.type == NUMBER) {
        if (map.track_loads) return range_projection(source,value,&map,false);
        char *init = range ? "Numbers xs = number_range(count);" : "";
        add_numeric_helper(format(
            "static Numbers project%d(%s%s){%s"
            "for(int i=0;i<xs.count;++i){xs.items[i]=%s;}return xs;}",
            k, input, map.params, init, value.code));
        // A callback's free variables can include refused expressions.
        // An empty input never enters the callback. Evaluate the input
        // exactly once before deciding whether to read those captures.
        if (map.count) {
            add_numeric_helper(format("static Numbers mapped_input%d;",k));
            char *xs = range ? format("number_range(%s)",source.code) : source.code;
            return (Expr){NUMBERS, format("((mapped_input%d=%s),mapped_input%d.count?"
                                           "project%d(mapped_input%d%s%s):mapped_input%d)",
                                           k,xs,k,k,k,range ? ".count" : "",map.args,k)};
        }
        return (Expr){NUMBERS, format("project%d(%s%s)", k, source.code, map.args)};
    }
    if (id_type(value.type)) {
        add_numeric_helper(format(
            "static const List *project%d(List *out,%s%s){out->count=0;%s"
            "for(int i=0;i<xs.count && !overflow;++i)list_push(out,%s);return out;}",
            k,input,map.params,range ? "Numbers xs=number_range(count);" : "",value.code));
        return (Expr){text_list_of(value.type),format("project%d(%s,%s%s)",k,list_buffer(),source.code,map.args)};
    }
    char *body = as(value, STRING);
    // A direct .join can stream into a single text buffer. Otherwise
    // retain each string before the callback reuses its scratch space.
    char *after=p;
    if (web_target && range && !(take(".") && take("join"))) {
        p=after;
        if (strspn(source.code,"0123456789")!=strlen(source.code) || atoi(source.code)>2048)
            fail("expected a literal string map size up to 2048");
        int n=atoi(source.code);
        if (!n) return (Expr){LIST,format("literal_list(%s,(const char *[]){0})",list_buffer())};
        if (n>projected_strings) projected_strings=n;
        add_numeric_helper(format(
            "static const List *project%d(List *out%s){out->count=0;"
            "for(int i=0;i<%d && !overflow;++i){"
            "if(out->count==LIST_ROWS){overflow=1;break;}"
            "list_push(out,%s);}return out;}",
            k,map.params,n,body));
        return (Expr){LIST,format("project%d(%s%s)",k,list_buffer(),map.args)};
    }
    p=after;
    need("."); need("join"); need("(");
    char *separator = as(expression(0), STRING);
    need(")");
    k = numeric_count;
    char *count = range ? "join_count(count)" : "xs.count";
    add_numeric_helper(format(
        "static const char *project%d(char *out,%s,const char *sep%s){"
        "int n=%s,at=0;%sfor(int i=0;i<n && !overflow;++i){"
        "if(i) for(const char *s=sep;*s;++s) at=nav_write(out,at,*s);"
        "for(const char *s=%s;*s;++s) at=nav_write(out,at,*s);}"
        "out[at]=0;return out;}", k, input, map.params, count, map.loads?"load_derive();":"", body));
    return (Expr){STRING, format("project%d(%s,%s,%s%s)", k, buffer(), source.code, separator, map.args)};
}

// Evaluate each key once. A text key may use a scratch buffer shared by
// every iteration, so retain its bytes until the order has been computed.
static Expr sort_items(Expr source, Expr key, char *params, char *args, bool desc) {
    bool records=source.type&ARRAY, strings=text_list(source.type);
    int id=numeric_count;
    if (records) ordered_type[source.type&~ARRAY]=true;
    char *key_setup, *project, *keys;
    if (key.type==NUMBER) {
        key_setup="double weights[capacity];";
        project=format("weights[i]=%s;",key.code);
        keys="weights,NULL";
    } else {
        key_setup="static char labels[capacity][CAP];";
        project=format("copy_text(labels[i],%s);",as(key,STRING));
        keys="NULL,labels";
    }
    char *begin=records ? "int n=json_count(xs);const Json *rows[capacity],*row=xs?xs->first:NULL;" :
                strings ? "int n=xs->count;" : "int n=xs.count;";
    char *copy=records ? "rows[i]=row;row=row->next;" : "";
    char *finish=records ?
        "static Json out,items[capacity];out=(Json){.kind=J_ARRAY,.count=n,.first=n?items:NULL};"
        "for(int i=0;i<n;++i){items[i]=*rows[order[i]];items[i].next=i+1<n?items+i+1:NULL;}return &out;" :
        strings ? "out->count=0;for(int i=0;i<n;++i)append_list(out,xs,order[i],order[i]+1);return out;" :
        "Numbers out={.count=n};for(int i=0;i<n;++i)out.items[i]=xs.items[order[i]];return out;";
    add_numeric_helper(format(
        "static %s ordered%d(%s%s){enum {capacity=%s};%s%sint order[capacity];if(n>capacity){overflow=1;n=0;}"
        "for(int i=0;i<n;++i){%s%s}list_order(order,n,%s,%d);%s}",
        ctype_name(source.type),id,strings?"List *out,":"",params,records?"EX_SORTED_ROWS":"64",
        begin,key_setup,project,copy,keys,desc,finish));
    return (Expr){source.type,format("ordered%d(%s%s)",id,strings?format("%s,",list_buffer()):"",args)};
}

// Capture parameters like numeric maps, including outer callback variables.
// A scalar map produces a typed list. A later join/length/filter consumes it.
static Expr sequence_callback(Expr source, bool filter, bool sort) {
    bool records=source.type&ARRAY, strings=text_list(source.type);
    bool matrix=matrix_type(source.type);
    if (matrix) records=true;
    Type element=matrix ? (source.type==MATRIX ? NUMBERS : LIST) :
                 records ? source.type&~ARRAY : strings ? list_item(source.type) : source.type==BOOLS ? BOOL : NUMBER;
    if (!sort) need("(");
    bool pair=take("(");
    char *item=name(), *index=pair && take(",") ? name() : NULL;
    if (pair) need(")");
    need("=>");
    bool range=source.type==RANGE;
    NumericMap map={.outer=numeric_map,.first=bound,.params="",.args="",.track_loads=range};
    numeric_map=&map;
    Expr input={element,range ? "((double)i)" : records ? "row" : strings ? "list_text(xs,i)" : "xs.items[i]"};
    if (matrix) input=project(element,"row");
    map.item=input.code;
    bind_iteration(item,input,index,"((double)i)");
    Expr value=expression(0);
    numeric_map=map.outer;
    bound=map.first;
    bool desc=false;
    if (sort && take(",")) {
        desc=take("\"desc\"");
        if (!desc) need("\"asc\"");
    }
    need(")");
    if (range) return range_projection(source,value,&map,true);
    // Only the exact predicate selected.includes(item) can reuse a
    // selection index. Looking up an index or a computed key still scans.
    if (filter && source.type==NUMBERS && map.count==1 && map.direct_lookup==value.code) {
        char *start=p;
        if (take(".") && take("length")) {
            selection_index=true;
            return (Expr){NUMBER,format("selection_count(%s%s)",source.code,map.args)};
        }
        p=start;
    }
    char *test="";
    if (filter) {
        test=format("if (!(%s)) continue;",as(value,BOOL));
        value=input;
    }
    int id=numeric_count;
    const char *loop=records ? "int i=0;for(const Json *row=xs?xs->first:NULL;row;row=row->next,++i){(void)i;" :
                     strings ? "for(int i=0;i<xs->count;++i){" : "for(int i=0;i<xs.count;++i){";
    char *params=format("%s xs%s",ctype_name(source.type),map.params);
    char *args=format("%s%s",source.code,map.args);
    if (sort) return sort_items(source,value,params,args,desc);
    if (!filter && ((value.type>=RECORD && value.type<ARRAY) || nested_row(value.type))) return map_records(source,value,&map);
    if (value.type==NUMBER || value.type==BOOL) {
        add_numeric_helper(format(
            "static Numbers collect%d(%s){Numbers out={0};%s%s"
            "if(out.count==(int)(sizeof out.items/sizeof *out.items)){overflow=1;break;}"
            "out.items[out.count++]=%s;}return out;}",id,params,loop,test,value.code));
        return (Expr){value.type==BOOL ? BOOLS : NUMBERS,format("collect%d(%s)",id,args)};
    }
    if (records && filter) {
        add_numeric_helper(format(
            "static const Json *collect%d(%s){static Json out,items[EX_SORTED_ROWS];out=(Json){.kind=J_ARRAY};%s%s"
            "if (out.count==EX_SORTED_ROWS){overflow=1;return NULL;}Json *v=&items[out.count++];*v=*row;v->next=NULL;"
            "if(out.count==1)out.first=v;else v[-1].next=v;}return &out;}",id,params,loop,test));
        return (Expr){source.type,format("collect%d(%s)",id,args)};
    }
    char *body=key_text(value);
    add_numeric_helper(format(
        "static const List *collect%d(List *out,%s){out->count=0;%s%s"
        "if(out->count==LIST_ROWS){overflow=1;break;}"
        "list_push(out,%s);}return out;}",id,params,loop,test,body));
    return (Expr){text_list_of(value.type),format("collect%d(%s,%s)",id,list_buffer(),args)};
}
static Expr project_items(Expr source, bool filter) {
    return sequence_callback(source,filter,false);
}
// Contract's parser lowers these methods to filter/first, map/includes
// and a bounded concatenation. Keep the receiver and item single-use.
static char *lookup_item(Expr value, Type item) {
    if (id_type(item) && value.type!=item) fail("type-argument: expected %s",id_label(item));
    return as(value,item);
}
// A member read is still legal when a record field and function share a
// name. Only method calls and the built-in length property are ambiguous.
static void check_method_name(void) {
    char *start=p;
    for (int i=0;i<function_count;++i) {
        Function *f=&functions[i];
        if (f->owner==path && take(f->name) && (eq(f->name,"length") || take("(")))
            fail("syntax-method-shadowed: rename function '%s'",f->name);
        p=start;
    }
}
static bool scalar_method(Expr *x) {
    if (!text_list(x->type) && x->type!=NUMBERS && x->type!=BOOLS) return false;
    Type item=text_list(x->type) ? list_item(x->type) : x->type==NUMBERS ? NUMBER : BOOL;
    bool every=take("every");
    if (every || take("some")) {
        Expr tests=project_items(*x,false);
        if (tests.type!=BOOLS) fail("a list predicate must return bool");
        *x=(Expr){BOOL,format("(number_index(%s,%d,1)%s0)",tests.code,!every,every?"<":">=")};
        return true;
    }
    if (take("find")) {
        Expr matches=project_items(*x,true);
        if (builder_count==256) fail("too many array projections");
        char *slot=format("&objects[%d].root",builder_count++);
        *x=(Expr){OPTIONAL|item,stored_text(item) ? format("list_at(%s,%s,0)",slot,matches.code)
                                                : format("number_at(%s,%s,0,%d)",slot,matches.code,item==BOOL)};
        return true;
    }
    bool append=take("append"), toggle=!append && take("toggle");
    if (!append && !toggle && !take("prepend")) return false;
    need("(");
    Expr arg=expression(0);
    int cap=INT_MAX;
    if (!append && take(",")) {
        space();
        if (!digit(*p)) fail("expected a positive integer literal for the list capacity");
        double n=strtod(number_literal(),NULL);
        if (n<1 || (n<0x1p52 && (long long)n!=n)) fail("invalid list capacity");
        if (n<INT_MAX) cap=(int)n;
    }
    need(")");
    if (stored_text(item)) {
        if (!toggle && open_list(*x) && id_type(arg.type)) item=arg.type;
        if (!toggle) item=joined_id(item,arg.type);
        char *value=toggle ? lookup_item(arg,item) : as(arg,item);
        x->type=text_list_of(item);
        x->code=format("edit_list(%s,%s,%s,%d,%d,%d)",list_buffer(),x->code,value,cap,append,toggle);
    } else x->code=format("edit_numbers(%s,%s,%d,%d,%d)",x->code,as(arg,item),cap,append,toggle);
    return true;
}
static Expr concat_text_lists(Expr x, Expr rhs) {
    bool left=open_list(x), right=open_list(rhs);
    if (left && id_list(rhs.type)) x.type=rhs.type;
    if (right && id_list(x.type)) rhs.type=x.type;
    x.type=joined_id(x.type,rhs.type);
    x.code=format("concat_list(%s,%s,%s)",list_buffer(),x.code,as(rhs,x.type));
    if (left && right) track_list(x,NULL,0,true);
    return x;
}
static Expr typed_empty(Expr x, Type expected) {
    if (empty_literal(x)) {
        if (empty_for(x,expected)) return (Expr){expected,x.code};
        if (x.type!=LIST) return x;
        if ((expected&ARRAY) && !(expected&OPTIONAL)) return (Expr){expected,"&empty_records"};
        if (expected==NUMBERS || expected==BOOLS) return (Expr){expected,"((Numbers){0})"};
    }
    return x;
}

// A final if in a function returns the selected branch. Emit a C
// conditional so an unused arm cannot write buffers or cause a refusal.
static Expr function_result(Type expected) {
    if (!take("if")) return typed_empty(expression(0),expected);
    enter();
    char *condition=as(expression(0),BOOL);
    need(":");
    Expr yes=function_result(expected);
    need("else");
    need(":");
    Expr no=function_result(expected);
    --depth;
    return (Expr){expected,format("(%s?%s:%s)",condition,as(yes,expected),as(no,expected))};
}

static bool dates_used;
static const char *date_style(bool range) {
    if (take("\"medium\"")) return "DATE_MEDIUM";
    if (take("\"month-year\"")) return "DATE_MONTH_YEAR";
    if (take("\"month-day\"")) return "DATE_MONTH_DAY";
    if (!range) {
        if (take("\"iso\"")) return "DATE_ISO";
        if (take("\"full\"")) return "DATE_FULL";
        if (take("\"month\"")) return "DATE_MONTH";
        if (take("\"month-short\"")) return "DATE_MONTH_SHORT";
        if (take("\"weekday\"")) return "DATE_WEEKDAY";
        if (take("\"weekday-short\"")) return "DATE_WEEKDAY_SHORT";
        if (take("\"weekday-narrow\"")) return "DATE_WEEKDAY_NARROW";
    }
    fail("expected a date format");
}
static Expr date_call(char *id) {
    dates_used = true;
    Expr first = expression(0);
    need(",");
    Expr second = expression(0);
    need(",");
    if (eq(id, "calendarAdd") || eq(id, "calendarDiff")) {
        bool add = eq(id, "calendarAdd");
        char *a = as(first, STRING), *b = as(second, add ? NUMBER : STRING);
        const char *unit = take("\"years\"") ? "DATE_YEARS" : take("\"months\"") ? "DATE_MONTHS" :
                           take("\"days\"") ? "DATE_DAYS" : NULL;
        if (!unit) fail("expected a calendar unit");
        need(")");
        if (builder_count >= 256) fail("too many calendar values");
        int i = builder_count++;
        if (add) return (Expr){STRING | OPTIONAL,
            format("calendar_add(&objects[%d].root,%s,%s,%s,%s)",i,buffer(),a,b,unit)};
        return (Expr){NUMBER | OPTIONAL,format("calendar_diff(&objects[%d].root,%s,%s,%s)",i,a,b,unit)};
    }
    if (eq(id, "formatDateRange")) {
        const char *style = date_style(true);
        need(")");
        return (Expr){STRING,format("calendar_range(%s,%s,%s,%s)",buffer(),as(first,STRING),as(second,STRING),style)};
    }
    char *offset = as(second, NUMBER);
    if (eq(id, "formatDate")) {
        bool key = string_type(first.type);
        const char *style = date_style(false);
        need(")");
        return (Expr){STRING,format("calendar_date(%s,%s(%s,%s),%s)",buffer(),
            key ? "calendar_key" : "calendar_wall",as(first,key ? STRING : NUMBER),offset,style)};
    }
    char *stamp = as(first, NUMBER);
    if (eq(id, "formatTime")) {
        bool padded = take("\"2-digit\"");
        if (!padded) need("\"short\"");
        need(")");
        return (Expr){STRING,format("calendar_time(%s,calendar_wall(%s,%s),%d)",buffer(),stamp,offset,padded)};
    }
    char *now = offset;
    offset = as(expression(0), NUMBER);
    need(",");
    const char *mode = take("\"day\"") ? "DAY_LABEL" : take("\"day-time\"") ? "DAY_TIME" :
                       take("\"section\"") ? "DAY_SECTION" : take("\"list\"") ? "DAY_LIST" : NULL;
    if (!mode) fail("expected a day format");
    need(")");
    return (Expr){STRING,format("calendar_day(%s,%s,%s,%s,%s)",buffer(),stamp,now,offset,mode)};
}

static bool number_formats,styled_numbers;
static char *optional_id(char *field) {
    if (builder_count==256) fail("too many optional ID projections");
    return format("record_id_option(&objects[%d].root,%s,%s)",builder_count++,buffer(),field);
}
static Expr number_format_call(void) {
    char *arg = as(expression(0), NUMBER);
    need(",");
    const char *style = "FMT_DECIMAL", *symbol = "\"\"";
    int minimum = 0, maximum = 0, currency = -1;
    if (take("\"compact\"")) style = "FMT_COMPACT";
    else if (take("\"file\"")) style = "FMT_FILE";
    else if (take("\"currency\"")) {
        // Resolve ISO 4217 literals here so an app links only its symbols.
        // Alphabetic symbols are followed by a non-breaking space.
        static const struct { const char *code, *symbol; int digits; } currencies[] = {
            {"USD","$",2}, {"EUR","€",2}, {"GBP","£",2}, {"JPY","¥",0},
            {"CNY","CN¥",2}, {"INR","₹",2}, {"CAD","CA$",2}, {"AUD","A$",2},
            {"NZD","NZ$",2}, {"HKD","HK$",2}, {"SGD","SGD\xc2\xa0",2}, {"CHF","CHF\xc2\xa0",2},
            {"SEK","SEK\xc2\xa0",2}, {"NOK","NOK\xc2\xa0",2}, {"DKK","DKK\xc2\xa0",2},
            {"PLN","PLN\xc2\xa0",2}, {"MXN","MX$",2}, {"BRL","R$",2}, {"KRW","₩",0},
            {"ZAR","ZAR\xc2\xa0",2}, {"TWD","NT$",2}, {"ILS","₪",2}, {"PHP","₱",2}, {"VND","₫",0}
        };
        need(",");
        char *code = string();
        size_t i = 0, total = sizeof currencies / sizeof currencies[0];
        while (i < total && !eq(code, data_string(currencies[i].code, 3))) ++i;
        if (i == total) fail("unsupported currency code");
        currency = (int)i;
        symbol = data_string(currencies[i].symbol, (int)strlen(currencies[i].symbol));
        minimum = maximum = currencies[i].digits;
    } else {
        if (take("\"percent\"")) style = "FMT_PERCENT";
        else { need("\"decimal\""); maximum = 3; }
        if (take(",")) minimum = maximum = decimal_places(100);
    }
    need(")");
    number_formats = styled_numbers = true;
    if (language_count)
        return (Expr){STRING,format("local_number(%s,%s,%s,%d,%d,%d)",buffer(),arg,style,minimum,maximum,currency)};
    return (Expr){STRING,format("format_number(%s,%s,%s,%d,%d,%s)",buffer(),arg,style,minimum,maximum,symbol)};
}

static bool geometry_action(void);
#include "compile-unicode.h"
#include "compile-elapsed.h"
static bool trig_used,real_math;
// The host prepares measurements before dispatch. Grouping parentheses
// leave a literal ID unchanged, but a computed string is too late.
static char *measure_id(void) {
    int groups = 0;
    while (take("(")) ++groups;
    if (*p != '"') fail("measure requires a literal string ID");
    char *id = string();
    for (int i = 0; i < groups; ++i)
        if (!take(")")) fail("measure requires a literal string ID");
    space();
    if (*p != ')') fail("measure requires a literal string ID");
    return id;
}
static Expr call(char *id) {
    if (eq(id,"t")) return translated_text();
    if (eq(id,"formatDuration") || eq(id,"relativeTime")) return elapsed_call(eq(id,"relativeTime"));
    if (web_target && eq(id,"timestampAt")) return timestamp_call();
    if (eq(id, "sin") || eq(id, "cos")) {
        char *arg = as(expression(0), NUMBER);
        need(")");
        trig_used = true;
        return (Expr){NUMBER, format("trig(%s,%d)", arg, eq(id, "cos"))};
    }
    if (eq(id,"sqrt") || eq(id,"cbrt") || eq(id,"log") || eq(id,"exp") ||
        eq(id,"atan2") || eq(id,"pow")) {
        char *x=as(expression(0),NUMBER), *y="";
        if (eq(id,"pow") || eq(id,"atan2")) {
            need(",");
            y=format(",%s",as(expression(0),NUMBER));
        }
        need(")");
        real_math=trig_used=true;
        return (Expr){NUMBER,format("real_%s(%s%s)",id,x,y)};
    }
    if(duo && eq(id,"frame")) {
        char *key=string();need(")");
        for(int k=0;k<shape_count;++k)
            if(eq(shapes[k].name,"Frame"))return (Expr){RECORD+k,format("duo_frame(%s)",key)};
        fail("missing Frame");
    }
    if ((web_target || native_model_target) && (eq(id,"frame") || eq(id,"measure"))) {
        bool measure=eq(id,"measure");
        if (!geometry_action()) fail("%s requires an action",id);
        char *target=measure ? measure_id() : as(expression(0),STRING);
        need(")");
        if (measure) read_measure=true;
        else read_frame=true;
        return (Expr){geometry_shape(),format("element_geometry(%s,%d)",target,measure)};
    }
    if (eq(id,"encodeRouteSegment")) {
        char *s=as(expression(0),STRING);need(")");
        return (Expr){STRING,format("%s(%s,%s)",web_target?"web_encode_segment":"nav_encode_segment",buffer(),s)};
    }
    if (eq(id,"escapeHtml")) {
        char *value=as(expression(0),STRING);
        need(")");
        return (Expr){STRING,format("escape_html(%s,%s)",buffer(),value)};
    }
    if (eq(id, "encodeURIComponent")) {
        char *s=as(expression(0),STRING);need(")");
        return (Expr){STRING,format("encode_uri_component(%s,%s)",buffer(),s)};
    }
    if(shop_app && (eq(id,"collectionTitle") || eq(id,"valueOf"))) {
        Expr item=expression(0);
        need(",");char *value=as(expression(0),STRING);need(")");
        return (Expr){STRING,format("%s(%s,%s)",eq(id,"valueOf")?"shop_option":"shop_title",item.code,value)};
    }
    if (eq(id, "formatDate") || eq(id, "formatTime") || eq(id, "formatDay") ||
        eq(id, "formatDateRange") || eq(id, "calendarAdd") || eq(id, "calendarDiff"))
        return date_call(id);
    if (eq(id,"sortBy")) {
        Expr list=expression(0);
        if (!files_app && !chat_history && !player) {
            if (list.type!=NUMBERS && !text_list(list.type) && !(list.type&ARRAY && !(list.type&OPTIONAL)))
                fail("sortBy expects a list");
            need(",");
            return sequence_callback(list,false,true);
        }
        if (list.type&ARRAY) {
            need(",");
            if (files_app) {
                if (row_map_count>=256)fail("too many sorting expressions");
                int saved=bound;
                char *arg=name();need("=>");
                bind(arg,(Expr){list.type&~ARRAY,"row"},false);
                char *key=as(expression(0),NUMBER);
                bound=saved;
                need(",");need("\"desc\"");need(")");
                int i=row_map_count++;
                row_sort[i]=true;row_maps[i]=key;
                return (Expr){list.type,format("sort_page%d(%s)",i,list.code)};
            }
            return transform(list,true);
        }
        char *xs=as(list,NUMBERS);
        need(","); char *item=name();need("=>");need(item);need(")");
        return (Expr){NUMBERS,format("sort_numbers(%s)",xs)};
    }
    if (eq(id,"sum")) {
        char *start = p;
        if (take("[") && take("]") && take(")")) return (Expr){NUMBER, "0.0"};
        p = start;
        Expr values = expression(0);
        need(")");
        if (values.type == RANGE) values = (Expr){NUMBERS, format("number_range(%s)", values.code)};
        if (values.type == NUMBERS) return (Expr){NUMBER, format("ordered_sum(%s)", values.code)};
        // Existing record-array projections sum their numeric results in place.
        if (values.type == NUMBER && !strncmp(values.code, "map_sum", 7)) return values;
        fail("sum expects a number list");
    }
    if (eq(id,"formatId")) {
        Expr value=expression(0);
        if (!id_type(value.type)) fail("type-argument: formatId expects an ID");
        need(")");
        return (Expr){STRING,value.code};
    }
    if (eq(id,"searchParam") || (oracle_entry && eq(id,"sharedFiles"))) {
        Expr entry=expression(0);
        need(",");
        char *key=as(expression(0),STRING);
        need(")");
        if (eq(id,"sharedFiles")) return oracle_shared_files(entry,key);
        if (oracle_entry && entry.type==oracle_entry)
            return (Expr){STRING,format("oracle_search(%s,%s,%s)",buffer(),entry.code,key)};
        return (Expr){STRING,location_string(format("nav_query(%s,%s,%s)",buffer(),as(entry,ENTRY),key))};
    }
    if (eq(id, "formatNumber")) return number_format_call();
    if (eq(id, "formatDecimal")) {
        char *arg = as(expression(0), NUMBER);
        need(",");
        int places = decimal_places(20);
        need(")");
        return (Expr){STRING, format("decimal_fixed(%s,%s,%d,true)", buffer(), arg, places)};
    }
    if (eq(id,"parseNumber")) {
        char *arg = as(expression(0), STRING);
        need(")");
        if (builder_count == 256) fail("too many number parses");
        return (Expr){NUMBER | OPTIONAL,format("parse_numeric_into(&objects[%d].root,%s)", builder_count++, arg)};
    }
    if (eq(id,"first")) {
        Expr list=expression(0);
        if (list.type==NUMBERS || list.type==BOOLS || text_list(list.type)) {
            need(")");
            if (builder_count==256) fail("too many array projections");
            if (text_list(list.type))
                return (Expr){OPTIONAL|list_item(list.type),format("list_at(&objects[%d].root,%s,0)",builder_count++,list.code)};
            return (Expr){OPTIONAL|(list.type==BOOLS?BOOL:NUMBER),
                format("number_at(&objects[%d].root,%s,0,%d)",builder_count++,list.code,list.type==BOOLS)};
        }
        if(!(list.type&ARRAY) || (list.type&OPTIONAL)) fail("first expects a list");
        need(")");
        return (Expr){(Type)((list.type&~ARRAY)|OPTIONAL),format("json_item(%s,0)",list.code)};
    }
    if(router && eq(id,"params")){
        need(router);need(",");char *route=as(expression(0),STRING);need(")");
        return (Expr){LIST,format("nav_params(%s,%s,%s)",list_buffer(),active_stack,route)};
    }
    if (router && eq(id,"path")) return route_path();
    if (web_target && eq(id,"utcOffsetAt")) {
        char *ms=as(expression(0),NUMBER);
        need(",");
        char *zone=as(expression(0),STRING);
        need(")");
        char literal[CAP];
        if (decoded_bytes(zone,literal)) {
            if (!known_zone(literal))
                return (Expr){NUMBER|OPTIONAL,format("((void)(%s),(const Json *)NULL)",ms)};
        } else dynamic_zones=true;
        if (builder_count>=256) fail("too many calendar values");
        utc_offsets=true;
        return (Expr){NUMBER|OPTIONAL,format("utc_offset_at(&objects[%d].root,%s,%s)",builder_count++,ms,zone)};
    }
    if (eq(id,"performanceNow")) {
        need(")");
        add_read(id, 0, CLOCK_READ);
        performance_used = true;
        return (Expr){NUMBER,"clock_ms"};
    }
    // Normalize literal counts before non-integer spellings become C hex
    // constants. Expressions still use the runtime range checks.
    if (web_target && eq(id,"range")) {
        char *start=p;
        bool negative=take("-");
        space();
        if (digit(*p)) {
            double value=strtod(number_literal(),NULL);
            if (take(")")) {
                if ((negative && value!=0) || value>INT_MAX || (int)value!=value)
                    fail("range requires a nonnegative whole number");
                note_number_extent((int)value);
                return (Expr){RANGE,format("%d",(int)value)};
            }
        }
        p=start;
    }
    if (eq(id,"ceil") || eq(id,"floor") || eq(id,"range")) {
        char *n=as(expression(0),NUMBER);
        need(")");
        if (eq(id,"range")) return (Expr){RANGE,n};
        return (Expr){NUMBER,format("integral(%s,%d)",n,eq(id,"ceil"))};
    }
    if (eq(id, "round")) {
        char *n = as(expression(0), NUMBER);
        need(")");
        return (Expr){NUMBER, format("nearest(%s)", n)};
    }
    if(live_list && (eq(id,"failed") || eq(id,"current"))) {
        char *saved=p;
        char *target=name();
        for(int j=0;j<provider_count;++j) if(eq(provider_names[j],target) && (j==live_feed || j==live_window)){
            need(")");
            bool ok=eq(id,"current");
            return (Expr){BOOL,j==live_feed?(ok?"(channel.open && !channel.failed)":"channel.failed"):
                              (ok?"(!live_page.failed)":"live_page.failed")};
        }
        p=saved;
    }
    if (profile_binding && eq(id,"current")) {
        char *saved=p;
        if (take(profile_binding)) {
            need(")");
            return (Expr){BOOL,"account_identity.current"};
        }
        p=saved;
    }
    if (android_worker() && eq(id,"current")) {
        char *saved=p,*key=name();
        for (int i=provider_count-1;i>=0;--i) if (worker_read_slot[i] && eq(provider_names[i],key)) {
            need(")");
            return (Expr){BOOL,format("(provider%d!=NULL)",i)};
        }
        p=saved;
    }
    if (test_oracle && eq(id,"current")) {
        char *saved=p;
        int slot=oracle_index(name());
        if (slot>=0) {
            need(")");
            return (Expr){BOOL,format("oracle[%d].current",slot)};
        }
        p=saved;
    }
    if(eq(id,"failure")) return failure_projection();
    if(eq(id,"failed") || eq(id,"pending")) {
        char *saved=p;
        char *target=name();
        if (origin.name && eq(target,origin.name)) {
            need(")");
            return (Expr){BOOL,eq(id,"pending")?"(!origin_opened && !origin_failed)":"origin_failed"};
        }
        int receipt=origin_receipt(target);
        if (receipt>=0) {
            need(")");
            return (Expr){BOOL,format("model.origin.receipts[%d].%s",receipt,id)};
        }
        if (device_binding(target)) { need(")"); return (Expr){BOOL,"0"}; }
        int j=mutation_index(target);
        if (j<mutation_count) {
            need(")");
            return (Expr){BOOL,format("model.replies[%d].%s",j,eq(id,"failed")?"failed":"pending")};
        }
        if(eq(id,"failed") && history_site>=0 && eq(target,provider_names[history_site])) {
            need(")");
            return (Expr){BOOL,"transcript.failed"};
        }
        if (eq(id,"failed")) for (int j=0; j<provider_count; ++j)
            if (failed_reads[j] && eq(provider_names[j],target)) {
                need(")");
                return (Expr){BOOL,failed_reads[j]};
            }
        if(eq(id,"pending")) for(int j=0;j<provider_count;++j)
            if(pending_reads[j] && eq(provider_names[j],target)) {
                need(")");
                return (Expr){BOOL,pending_reads[j]};
            }
        // A gate can read a synchronous status before the source declaration.
        bool forward=test_oracle;
        for (int j=0;j<resource_count;++j) if (eq(target,resources[j].name)) forward=false;
        if (forward) {
            need(")");
            if (oracle_forwards==MAX_PROVIDERS) fail("too many forward status references");
            oracle_forward[oracle_forwards++]=target;
            return (Expr){BOOL,"0"};
        }
        p=saved;
    }
    if (eq(id, "current") || eq(id, "failed") || eq(id,"pending") || eq(id,"pendingMore") ||
        eq(id,"failedMore") || eq(id,"hasMore") || eq(id,"capped")) return resource_status(id);
    if (router && eq(id,"splitCollapsed")) {
        need(router); need(",");
        RouteDecl *route=named_route(string());
        need(")");
        if (!route->width) fail("expected a split route");
        return (Expr){BOOL,format("(!%s)",split_condition(route))};
    }
    if (router && (eq(id, "top") || eq(id, "depth") || eq(id, "stack") || eq(id, "fragment")))
        return route_call(id);
    if (eq(id, "min") || eq(id, "max")) {
        char *a = as(expression(0), NUMBER);
        need(",");
        char *b = as(expression(0), NUMBER);
        need(")");
        return (Expr){NUMBER, format("choose(%s,%s,%d)", a, b, eq(id, "min"))};
    }
    LocalName ref = resolve_local(id);
    for (int k = 0; k < shape_count; ++k)
        if ((!shapes[k].owner || shapes[k].owner == ref.owner) && eq(ref.name, shapes[k].name))
            return construct_record((Type)(RECORD + k));
    Function *f = NULL;
    for (int i = 0; i < function_count; ++i)
        if (functions[i].owner == ref.owner && eq(ref.name, functions[i].name)) f = &functions[i];
    if (!f) return unicode_call(id);
    if (f->active) fail("recursive call to '%s'", id);
    Expr args[MAX_ARGS];
    for (int i = 0; i < f->count; ++i) {
        if (i) need(",");
        args[i] = expression(0);
        if (i==0 && ((sheet_app && eq(id,"textAt")) || (files_app && eq(id,"sourceAt"))) && args[i].type==WORDS) {
            need(",");char *n=as(expression(0),NUMBER);need(")");
            return (Expr){STRING,format("row_word(&(%s)->indices,%s)",args[i].code,n)};
        }
        args[i] = typed_argument(args[i], f->types[i]);
    }
    need(")");
    // Lower the multi-row reductions and indexed cell lookup to bounded
    // loops. Expanding readCell at each use grows exponentially in a grid.
    if (sheet_app) {
        if(eq(id,"readCell"))
            return (Expr){f->result,format("sheet_cell(%s,%s,%s)",args[0].code,args[1].code,args[2].code)};
        if(eq(id,"displayed"))
            return (Expr){STRING,format("sheet_display(%s)",args[0].code)};
        if(eq(id,"selectionSummary"))
            return (Expr){STRING,format("sheet_summary(%s,%s,%s,%s)",buffer(),args[0].code,args[1].code,args[2].code)};
        if(eq(id,"matchingCells"))
            return (Expr){NUMBERS,format("sheet_find(%s,%s,%s,%s)",args[0].code,args[1].code,args[2].code,args[3].code)};
        if(eq(id,"jump"))
            return (Expr){NUMBER,format("sheet_jump(%s,%s,%s)",args[0].code,args[1].code,args[2].code)};
    }
    // Emitting one C helper per pure numeric function avoids duplicating
    // the full expression tree at every use of a parameter. In particular,
    // successive calls to stir in the random-draws recipe grow exponentially
    // if they are substituted into both halves of the next computation.
    bool numeric = f->result == NUMBER && f->count;
    for (int i = 0; i < f->count; ++i) numeric &= f->types[i] == NUMBER;
    char *invoke = NULL, *params = "", *unused = "";
    if (numeric) {
        char *actual = "";
        for (int i = 0; i < f->count; ++i)
            actual = format("%s%s%s", actual, i ? "," : "", args[i].code);
        invoke = format("numeric%td(%s)", f - functions, actual);
        if (f->emitted) {
            if (property_path || function_reads[f-functions]) add_read(id, function_reads[f-functions], CALL_READ);
            return (Expr){NUMBER, invoke};
        }
        for (int i = 0; i < f->count; ++i) {
            args[i].code = format("arg%d", i);
            params = format("%s%sdouble arg%d", params, i ? "," : "", i);
            unused = format("%s(void)arg%d;", unused, i);
        }
    }
    // Function bodies have their own dependencies. Arguments were read in the caller.
    int *caller_reads = record_look;
    int reads = 0;
    // A numeric helper is emitted only once. Save its clock dependency
    // even if its first use was outside a derive or task.
    if (property_path || numeric) record_look = &reads;
    // Expand a pure function with only its parameters in scope.
    const char *caller = path;
    path = f->owner;
    char *saved_p = p;
    int saved_line = line, saved_scope = scope;
    scope = bound;
    for (int i = 0; i < f->count; ++i)
        bind(f->params[i], args[i], false);
    f->active = true;
    for (int j=0;j<f->local_count;++j) {
        p=f->locals[j];
        char *key=name();
        need("=");
        Expr value=expression(0);
        if (!end()) fail("unexpected binding suffix %.40s",p);
        bind(key,value,false);
    }
    p = f->rhs;
    line = f->line;
    Expr result = function_result(f->result);
    if (!(f->result==LIST && result.type==WORDS)) as(result, f->result);
    if (vocabulary(f->result) || id_value(f->result)) result.type = f->result;
    if (!end()) fail("unexpected function body near %.40s", p);
    if (property_path || numeric) {
        record_look = caller_reads;
        function_reads[f-functions] = reads;
        if (property_path || reads) add_read(id, reads, CALL_READ);
    }
    f->active = false;
    path = caller;
    p = saved_p;
    line = saved_line;
    bound = scope;
    scope = saved_scope;
    if (numeric) {
        add_numeric_helper(format("[[maybe_unused]] static double numeric%td(%s){%sreturn %s;}",
                                  f - functions, params, unused, result.code));
        f->emitted = true;
        result.code = invoke;
    }
    return result;
}
