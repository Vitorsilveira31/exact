// Pure numeric and string operations used by responsive layouts.
[[maybe_unused]] static double ordered_sum(Numbers list) {
    double total = 0;
    for (int i = 0; i < list.count; ++i) total += list.items[i];
    return total;
}
typedef struct {
    double offsetX, offsetY;
    bool shiftKey, ctrlKey, altKey, metaKey, repeat;
    int detail;
} DeviceEvent;
#ifdef EX_WEB_CLICK
static DeviceEvent click_event;
#endif
typedef struct {
    int width, height, reduced, pointer;
#ifdef EX_CONTRAST
    int contrast;
#endif
#ifdef EX_COLOR_SCHEME
    bool dark;
#endif
#ifdef EX_TRANSPARENCY
    int transparency;
#endif
} Viewport;
[[maybe_unused]] static const Json *page_online_record(bool online) {
    static Json field,record;
    field=(Json){.key="onLine",.kind=J_BOOL,.number=online};
    record=provider_object(&field,1);
    return &record;
}
#ifdef EX_PAGE_FOCUS
static const Json *page_focus_record(bool focused) {
    static Json field,record;
    field=(Json){.key="hasFocus",.kind=J_BOOL,.number=focused};
    record=provider_object(&field,1);
    return &record;
}
#endif
typedef struct { Json fields[7],record; } ViewportFields;
static const Json *viewport_fields(const Viewport *v,ViewportFields *out) {
    static const char *ptr[] = {"fine", "coarse", "none"};
    Json *fields=out->fields;
    fields[0] = (Json){.key = "width", .kind = J_NUMBER, .number = v->width};
    fields[1] = (Json){.key = "height", .kind = J_NUMBER, .number = v->height};
    fields[2] = (Json){.key = "prefersReducedMotion", .kind = J_BOOL, .number = v->reduced};
    fields[3] = (Json){.key = "pointer", .kind = J_STRING, .text = ptr[v->pointer]};
    int count=4;
#ifdef EX_TRANSPARENCY
    fields[count++] = (Json){.key = "prefersReducedTransparency", .kind = J_BOOL, .number = v->transparency};
#endif
#ifdef EX_COLOR_SCHEME
    fields[count++] = (Json){.key = "prefersColorScheme", .kind = J_STRING, .text = v->dark?"dark":"light"};
#endif
#ifdef EX_CONTRAST
    static const char *values[]={"no-preference","custom","less","more"};
    fields[count++]=(Json){.key="prefersContrast",.kind=J_STRING,.text=values[v->contrast]};
#endif
    out->record=provider_object(fields,count);
    return &out->record;
}
[[maybe_unused]] static const Json *viewport_record(const Viewport *v) {
    static ViewportFields out;
    return viewport_fields(v,&out);
}
typedef struct { Viewport last; bool known, active; } ViewportGate;
static bool sample_viewport(ViewportGate *gate,const Viewport *v,bool active) {
    // A live subscription receives the resize that closes its gate.
    // Keep this sample in the model so a refused update rolls it back.
    bool sample=gate->active || active;
    if (sample) {
        gate->last=*v;
        gate->known=true;
    }
    gate->active=active;
    return sample;
}
[[maybe_unused]] static const Json *gated_viewport(ViewportGate *gate,ViewportFields *out,
                                                  const Viewport *v,bool active) {
    sample_viewport(gate,v,active);
    return gate->known ? viewport_fields(&gate->last,out) : NULL;
}
#ifdef EX_BOX_COUNT
// Snapshot action geometry before dispatch. A missing element has a
// distinct all-zero Geometry. Records stay alive through the entire action.
typedef struct {
    int node;
    Json record, fields[6];
#ifdef EX_DUO
    Json frame, region;
#endif
} ElementBox;
static ElementBox boxes[EX_BOX_COUNT][EX_BOX_READS==3 ? 2 : 1];
static int box_count;
static void set_box(ElementBox *b,int node,double x,double y,double w,double h) {
    b->node=node;
    b->fields[0]=(Json){.key="x",.kind=J_NUMBER,.number=x};
    b->fields[1]=(Json){.key="y",.kind=J_NUMBER,.number=y};
    b->fields[2]=(Json){.key="width",.kind=J_NUMBER,.number=w};
    b->fields[3]=(Json){.key="height",.kind=J_NUMBER,.number=h};
    b->fields[4]=(Json){.key="provisional",.kind=J_BOOL};
    b->fields[5]=(Json){.key="unavailable",.kind=J_BOOL,.number=node<0};
    b->record=provider_object(b->fields,6);
}
static int box_row(int i);
static int box_source;
EX_API(ex_read_boxes) int ex_read_boxes(int source) {
    box_source=box_row(source);
    box_count=0;
    return EX_BOX_READS;
}
EX_API(ex_box) void ex_box(int i,double x,double y,double w,double h,double natural_w,double natural_h) {
    if (!ex_visible(i) || !*ex_dom_id(i) || box_count>=EX_BOX_COUNT-1) return;
    ElementBox *b=boxes[++box_count];
    if (EX_BOX_READS&1) set_box(b,i,x,y,w,h);
    if (EX_BOX_READS&2) set_box(b+(EX_BOX_READS==3),i,x,y,natural_w,natural_h);
}
static ElementBox *element_box(const char *id,bool measure) {
    // Match the action's keyed row before enclosing rows. A global
    // fallback is valid only when the identifier identifies one element.
    for (int row=box_source;;row=box_row(ex_parent(row))) {
        ElementBox *match=NULL;
        for (int i=1;i<=box_count;++i) {
            ElementBox *b=boxes[i]+(EX_BOX_READS==3 && measure);
            if (!equal(id,ex_dom_id(b->node)) || (row>=0 && box_row(b->node)!=row)) continue;
            if (match) return NULL;
            match=b;
        }
        if (match) return match;
        if (row<0) break;
    }
    return NULL;
}
[[maybe_unused]] static const Json *element_geometry(const char *id,bool measure) {
    ElementBox *b=element_box(id,measure);
    if (b) return &b->record;
    set_box(boxes[0],-1,0,0,0,0);
    return &boxes[0]->record;
}
#endif
[[maybe_unused]] static double quotient(double a, double b) {
    if (b != 0) return a / b;
    if (a == 0 || a != a) return (Binary64){.bits = 0x7ff8000000000000ull}.value;
    uint64_t sign = ((Binary64){.value = a}.bits ^ (Binary64){.value = b}.bits) & (1ull << 63);
    return (Binary64){.bits = sign | (0x7ffull << 52)}.value;
}
[[maybe_unused]] static double integral(double x, bool ceiling) {
    if (!(x > -0x1p52 && x < 0x1p52) || x == 0) return x;
    double whole = (long long)x;
    if (ceiling && x < 0 && !whole) return -0.0;
    return whole + (ceiling ? (double)(whole < x) : -(double)(whole > x));
}
[[maybe_unused]] static int pixel_size(double n) {
    if (!(n >= 0 && n <= 1048576)) {
        overflow = 1;
        return 0;
    }
    return (int)(n + 0.5);
}
// Invalid ranges in a display binding unset that text alone. In state,
// derives and actions they still refuse the entire turn.
static bool rendering_text, refused_text;
// A range can remain a count until an operation needs its elements.
[[maybe_unused]] static int range_count(double n) {
    if (n >= 0 && n <= 65536 && (int)n == n) return (int)n;
    if (rendering_text) refused_text = true;
    else overflow = 1;
    return 0;
}
#ifdef EX_DERIVE_BUDGET
// The display binding owns one budget. Re-reading the same derive costs
// its calls again even when the callback captures a previously read value.
static int derive_calls;
static bool call_limit;
[[maybe_unused]] static void load_derive(void) {
    if (rendering_text && ++derive_calls > 65536) {
        call_limit=true;
        overflow=1;
    }
}
// Repeated reads can be unsequenced operands of a single C expression.
// A helper call sequences each write to this projection's input.
[[maybe_unused]] static int range_input(int *extent, int n, Numbers *out) {
    load_derive();
    *extent=n;
    if (out) out->count=0;
    return n;
}
#endif
[[maybe_unused]] static int range_size(double n) {
    if (rendering_text && !(n >= 0 && n <= 65536 && (int)n == n)) {
        refused_text = true;
        return 0;
    }
    if (!(n >= 0 && n <= EX_NUMBER_CAP && (int)n == n)) {
        overflow = 1;
        return 0;
    }
    return (int)n;
}
// A UTF-16 slice can keep half of an astral character. Emit one U+FFFD
// for that unit so every host still receives well-formed UTF-8.
[[maybe_unused]] static const char *text_slice(char *out, const char *s, double start, double stop) {
    int length = units(s);
    int first = offset(start, length), last = offset(stop, length);
    int n = 0;
    for (int i = 0; i < last && first < last && *s;) {
        int next = i + ((unsigned char)*s >= 0xf0 ? 2 : 1);
        const char *bytes = s;
        next_character(&s);
        if (next > first) {
            int size = (int)(s - bytes);
            if (i < first || next > last) {
                bytes = "\xef\xbf\xbd";
                size = 3;
            }
            if (size > CAP - 1 - n) {
                overflow = 1;
                break;
            }
            for (int j = 0; j < size; ++j) out[n++] = bytes[j];
        }
        i = next;
    }
    out[n] = 0;
    return out;
}
[[maybe_unused]] static Numbers number_range(double count) {
    Numbers out = {.count=range_size(count)};
    for (int i = 0; i < out.count; ++i) out.items[i] = i;
    return out;
}
[[maybe_unused]] static const char *numeric_join(char *out, Numbers xs, const char *sep, bool boolean) {
    int at = 0;
    for (int i = 0; i < xs.count && !overflow; ++i) {
        if (i) for (const char *s = sep; *s; ++s) at = nav_write(out, at, *s);
        char text[32];
        const char *s = boolean ? (xs.items[i] ? "true" : "false") : decimal(text, xs.items[i]);
        while (*s) at = nav_write(out, at, *s++);
    }
    out[at] = 0;
    return out;
}
[[maybe_unused]] static int join_count(double count) {
    if (!(count >= 0 && count < CAP && count == (int)count)) {
        overflow = 1;
        return 0;
    }
    return (int)count;
}
