[[maybe_unused]] static const Json empty_records={.kind=J_ARRAY};
// An ID arrives as a number in JSON, but a local record constructor
// already holds the canonical text. Never read its unused numeric slot.
[[maybe_unused]] static const char *record_id(char *out,const Json *v) {
    return v && v->kind==J_STRING ? json_text(v) : decimal(out,json_num(v));
}
[[maybe_unused]] static const List *record_ids(List *out,const Json *values) {
    out->count=0;
    for (const Json *v=values ? values->first : NULL; v; v=v->next) {
        char number[32];
        if (!list_push(out,record_id(number,v))) break;
    }
    return out;
}
[[maybe_unused]] static const Json *record_id_option(Json *slot,char *out,const Json *v) {
    if (!v || v->kind!=J_NUMBER) return v;
    *slot=(Json){.kind=J_STRING,.text=decimal(out,v->number)};
    return slot;
}
#if defined(EX_HTTP_PAYLOAD) || defined(EX_PERSIST_ID) || defined(EX_SURFACE_CALLS) || defined(EX_WORKER_READS)
// Rebuild a typed JSON number. Even a malformed stored value cannot
// contribute literal JSON to the body. Reject noncanonical spellings
// (including padded string IDs) before a request or persisted write.
static Json id_number_field(const char *key,const char *text) {
    double n;
    char canonical[32];
    if (text && parse_decimal(text,&n) && equal(decimal(canonical,n),text))
        return (Json){.key=key,.kind=J_NUMBER,.number=n};
    overflow=1;
    return (Json){.key=key,.kind=J_NULL};
}
[[maybe_unused]] static Json id_number_list(const char *key,ObjectStorage *o,const List *ids) {
    Json field=strings_field(key,o,ids);
    for (int i=0;i<field.count;++i) {
        Json value=id_number_field(NULL,o->cells[i].text);
        value.next=o->cells[i].next;
        o->cells[i]=value;
    }
    return field;
}
[[maybe_unused]] static Json id_option_field(const char *key,const Json *v) {
    if (!v) return (Json){.key=key,.kind=J_NULL};
    return id_number_field(key,json_text(v));
}
#endif
[[maybe_unused]] static bool strings_equal(const List *a, const List *b) {
    if (a->count!=b->count) return false;
    for (int i=0;i<a->count;++i)
        if (!equal(list_text(a,i),list_text(b,i))) return false;
    return true;
}

#ifndef EX_SORTED_ROWS
#define EX_SORTED_ROWS 64
#endif
#ifdef EX_RECORD_MAPS
#ifndef EX_MAP_INPUT_VALUES
#define EX_MAP_INPUT_VALUES 0
#define EX_MAP_INPUT_BYTES 0
#endif
enum {
    MAP_NODES = EX_MAP_INPUT_VALUES > 8192 ? EX_MAP_INPUT_VALUES : 8192,
    MAP_BYTES = EX_MAP_INPUT_BYTES > 65536 ? EX_MAP_INPUT_BYTES : 65536
};
typedef struct {
    Json root, *last, values[MAP_NODES];
    char text[MAP_BYTES];
    int used, bytes;
} RecordMap;
[[maybe_unused]] static int record_range(double count) {
    if (count>=0 && count<=MAP_NODES && (int)count==count) return (int)count;
    overflow=1;
    return 0;
}
static void record_begin(RecordMap *m) {
    m->root=(Json){.kind=J_ARRAY};
    m->last=NULL;
    m->used=m->bytes=0;
}
// Field names belong to the input document or to the generated schema.
// Values, by contrast, may be ephemeral even for a single scalar field.
static Json *record_copy(RecordMap *m, const Json *src, int depth) {
    if (!src || m->used==MAP_NODES || depth>=JSON_DEPTH) {
        overflow=1;
        return NULL;
    }
    Json *copy=&m->values[m->used++];
    *copy=*src;
    copy->next=NULL;
    if (src->text) {
        copy->text=m->text+m->bytes;
        const char *p=src->text;
        do {
            if (m->bytes==(int)sizeof m->text) {
                overflow=1;
                return NULL;
            }
            m->text[m->bytes++]=*p;
        } while (*p++);
    }
    Json **link=&copy->first;
    *link=NULL;
    for (const Json *child=src->first;child;child=child->next) {
        *link=record_copy(m,child,depth+1);
        if (!*link) return NULL;
        link=&(*link)->next;
    }
    return copy;
}
static void record_push(RecordMap *m, const Json *row) {
    if (overflow) return;
    Json *v=record_copy(m,row,0);
    if (!v) return;
    v->key=NULL;
    if (m->last) m->last->next=v;
    else m->root.first=v;
    m->last=v;
    m->root.count++;
}
#endif

// Stable index order for bounded sortBy projections. Rust core-eval's
// lists.rs normalizes NaN and both signed zeros to a single key.
[[maybe_unused]] static void list_order(int *order, int count, double *numbers,
                                        const char (*strings)[CAP], bool desc) {
    for (int i=0;i<count;++i) {
        if (numbers && numbers[i]!=numbers[i]) numbers[i]=0;
        int j=i;
        while (j>0) {
            int k=order[j-1];
            int relation=strings ? compare(strings[k],strings[i]) :
                         (numbers[k]>numbers[i])-(numbers[k]<numbers[i]);
            if (desc ? relation>=0 : relation<=0) break;
            order[j--]=k;
        }
        order[j]=i;
    }
}

// Each concat expression owns its links. The records may borrow fields
// until the end of the current action or render.
typedef struct {
#ifdef EX_SHEET
    Json root, rows[4096];
#elif defined(EX_FILES)
    Json root, rows[256];
#else
    Json root, rows[JSON_VALUES];
#endif
} ArrayJoin;
[[maybe_unused]] static const Json *join_rows(ArrayJoin *out, const Json *a, const Json *b) {
    int n = 0;
    for (int i = 0; i < 2; ++i) {
        const Json *list = i ? b : a;
        for (const Json *v = list ? list->first : NULL; v; v = v->next) {
            if (n == (int)(sizeof out->rows/sizeof out->rows[0])) {
                overflow = 1;
                return NULL;
            }
            out->rows[n] = *v;
            out->rows[n].next = NULL;
            if (n) out->rows[n - 1].next = &out->rows[n];
            ++n;
        }
    }
    out->root = (Json){.kind=J_ARRAY, .count=n, .first=n ? out->rows : NULL};
    return &out->root;
}
// A later page can reuse its source document. Own both the nested values
// and their strings, preserving the previous snapshot until commit succeeds.
[[maybe_unused]] static const Json *save_rows(Document storage[2], const Json *current, const Json *list) {
    if (!list) return NULL;
    Document *dest = &storage[current == storage[0].values];
    JsonWriter w = {.out=dest->bytes, .cap=JSON_BYTES};
    json_encode(&w,list,0);
    if (overflow) return NULL;
    const Json *value = json_read(dest,dest->bytes,w.n);
    if (!value) overflow=1;
    return value;
}

// An action can edit a record through several calls. The new value may
// borrow strings from the pending document, so serialize it separately
// before replacing that document. Never overwrite the committed snapshot.
[[maybe_unused]] static const Json *save_patch(Document storage[2], const Json *current, const Json *record) {
    static char bytes[JSON_BYTES];
    JsonWriter w = {.out = bytes, .cap = JSON_BYTES};
    json_encode(&w, record, 0);
    if (overflow) return NULL;
    Document *dest = &storage[current == storage[0].values];
    const Json *value = json_read(dest, bytes, w.n);
    if (!value) overflow = 1;
    return value;
}

[[maybe_unused]] static const Json *slice_rows(ArrayJoin *dst, const Json *list, double start, double end) {
    int count=json_count(list), n=0;
    int begin=offset(start,count), limit=offset(end,count);
    int j=0;
    for (const Json *row=list?list->first:NULL; row && j<limit; row=row->next,++j) {
        if (j<begin) continue;
        if (n==(int)(sizeof dst->rows/sizeof dst->rows[0])) { overflow=1; return NULL; }
        dst->rows[n]=*row;
        dst->rows[n].next=NULL;
        if (n) dst->rows[n-1].next=&dst->rows[n];
        ++n;
    }
    dst->root=(Json){.kind=J_ARRAY,.count=n,.first=n?dst->rows:NULL};
    return &dst->root;
}

#ifndef EX_NUMBER_CAP
#define EX_NUMBER_CAP EX_ROWS
#endif
// Keep one intermediate concatenation before a bounded slice. Values are
// copied into the pending model, independently of the current action.
typedef struct {
    int count;
#ifdef EX_SHEET
    double items[6144];
#elif defined(EX_FILES)
    double items[12289];
#elif defined(EX_CHAT_HISTORY)
    double items[4096];
#else
    double items[2*EX_NUMBER_CAP];
#endif
} Numbers;
static Json number_cells(const char *key, Json *cells, int capacity, Numbers values, bool flags) {
    int n=values.count;
    if (n<0 || n>capacity || n>(int)(sizeof values.items/sizeof values.items[0])) {
        overflow=1;
        return (Json){0};
    }
    for(int i=0;i<n;++i)
        cells[i]=(Json){.kind=flags?J_BOOL:J_NUMBER,.number=values.items[i],
                        .next=i+1<n?&cells[i+1]:NULL};
    return (Json){.kind=J_ARRAY,.key=key,.first=n?cells:NULL,.count=n};
}
[[maybe_unused]] static Json numbers_field(const char *key,ObjectStorage *o,Numbers values,bool flags) {
    return number_cells(key, o->cells, EX_OBJECT_FIELDS, values, flags);
}
[[maybe_unused]] static const Json *nested_rows(ObjectStorage *o,const Json *rows,int count) {
    if (count>(int)(sizeof o->cells/sizeof *o->cells)) { overflow=1;return NULL; }
    for (int i=0;i<count;++i) {
        o->cells[i]=rows[i];
        o->cells[i].next=i+1<count ? o->cells+i+1 : NULL;
    }
    o->root=(Json){.kind=J_ARRAY,.count=count,.first=count?o->cells:NULL};
    return &o->root;
}
[[maybe_unused]] static const Json *flat_rows(ArrayJoin *out,const Json *xs) {
    int n=0;
    for (const Json *group=xs?xs->first:NULL;group;group=group->next)
        for (const Json *child=group->first;child;child=child->next) {
            if (n==(int)(sizeof out->rows/sizeof *out->rows)) { overflow=1;return NULL; }
            out->rows[n]=*child;
            out->rows[n].next=NULL;
            if (n) out->rows[n-1].next=out->rows+n;
            n++;
        }
    out->root=(Json){.kind=J_ARRAY,.count=n,.first=n?out->rows:NULL};
    return &out->root;
}
[[maybe_unused]] static const List *flat_text(List *out,const Json *xs) {
    out->count=0;
    for (const Json *row=xs?xs->first:NULL;row;row=row->next)
        for (const Json *v=row->first;v;v=v->next) {
            if (out->count==LIST_ROWS) { overflow=1;return out; }
            list_push(out,json_text(v));
        }
    return out;
}
[[maybe_unused]] static Numbers flat_numbers(const Json *rows) {
    Numbers out={0};
    for (const Json *xs=rows?rows->first:NULL;xs;xs=xs->next) {
        for (const Json *v=xs->first;v;v=v->next) {
            if (out.count==(int)(sizeof out.items/sizeof *out.items)) {
                overflow=1;
                return (Numbers){0};
            }
            out.items[out.count++]=json_num(v);
        }
    }
    return out;
}
[[maybe_unused]] static bool numbers_equal(Numbers a, Numbers b) {
    if (a.count != b.count) return false;
    for (int i = 0; i < a.count; ++i)
        if (a.items[i] != b.items[i]) return false;
    return true;
}
#ifdef EX_EDITOR_ROWS
// Preserve the slot of the nth occurrence of each key. Unchanged lists
// require only one pass, including when another resource replies.
typedef struct {
    int count,slot[EX_EDITOR_ROWS];
    double items[EX_EDITOR_ROWS];
    char keys[EX_EDITOR_ROWS][32];
} EditorRows;
static int editor_row,editor_slot;
static void editor_keys(EditorRows *rows,Numbers values,bool *fresh) {
    int count=values.count;
    if (count>EX_EDITOR_ROWS) { overflow=1; return; }
    int same=0;
    while (same<count && same<rows->count && values.items[same]==rows->items[same]) ++same;
    if (same==count && count==rows->count) return;
    bool used[EX_EDITOR_ROWS]={0};
    int slots[EX_EDITOR_ROWS];
    for (int i=0;i<count;++i) {
        slots[i]=-1;
        for (int j=0;j<rows->count;++j) {
            int slot=rows->slot[j];
            if (!used[slot] && values.items[i]==rows->items[j]) {
                slots[i]=slot;
                used[slot]=true;
                break;
            }
        }
    }
    rows->count=count;
    for (int i=0,next=0;i<count;++i) {
        if (slots[i]<0) {
            while (used[next]) ++next;
            slots[i]=next++;
            fresh[i]=true;
        }
        rows->items[i]=values.items[i];
        decimal(rows->keys[i],values.items[i]);
        rows->slot[i]=slots[i];
    }
}
#endif
[[maybe_unused]] static Numbers number_array(const Json *list) {
    Numbers result={0};
    for(const Json *v=list?list->first:NULL;v;v=v->next) {
        if(result.count==(int)(sizeof result.items/sizeof result.items[0])){overflow=1;break;}
        result.items[result.count++]=json_num(v);
    }
    return result;
}
#ifdef EX_SELECTION_INDEX
// Keep one slot per distinct selection. Signed zeroes and all NaNs
// share a slot, matching the includes comparison below.
[[maybe_unused]] static int selection_count(Numbers visible, Numbers selected) {
    enum { slots=2*(sizeof selected.items / sizeof *selected.items)+1 };
    int index[slots]={0}, count=0;
    for (int lookup=0;lookup<=1;++lookup) {
        const Numbers *list=lookup ? &visible : &selected;
        for (int i=0;i<list->count;++i) {
            double value=list->items[i];
            unsigned long long bits=(value==0 || value!=value) ? 0 : (Binary64){.value=value}.bits;
            int at=(int)((bits^(bits>>32)^(bits>>21))%slots);
            while (index[at]) {
                double item=selected.items[index[at]-1];
                if (item==value || (item!=item && value!=value)) break;
                if (++at==slots) at=0;
            }
            if (lookup) count+=index[at]!=0;
            else index[at]=i+1;
        }
    }
    return count;
}
#endif
// includes uses SameValueZero, while indexOf never finds NaN.
[[maybe_unused]] static int number_index(Numbers list, double value, bool includes) {
    for (int i = 0; i < list.count; ++i) {
        double item = list.items[i];
        if (item == value || (includes && item != item && value != value)) return i;
    }
    return -1;
}
// Fuse a capped prepend/toggle with its slice. Even a full list can
// accept a new front item when the last one is discarded in that step.
[[maybe_unused]] static const List *edit_list(List *out,const List *xs,const char *item,
                                               int cap,bool append,bool toggle) {
    int capacity=LIST_ROWS;
    bool remove=toggle && list_index(xs,item)>=0;
    out->count=0;
    if (!append && !remove) list_push(out,item);
    for (int i=0;i<xs->count && out->count<cap;++i) {
        if (remove && equal(list_text(xs,i),item)) continue;
        append_list(out,xs,i,i+1);
    }
    if (append) {
        if (out->count==capacity) overflow=1;
        else list_push(out,item);
    }
    return out;
}
[[maybe_unused]] static Numbers edit_numbers(Numbers xs,double item,int cap,bool append,bool toggle) {
    int capacity=(int)(sizeof xs.items/sizeof xs.items[0]);
    bool remove=toggle && number_index(xs,item,true)>=0;
    Numbers out={0};
    if (!append && !remove) out.items[out.count++]=item;
    for (int i=0;i<xs.count && out.count<cap;++i) {
        if (remove && xs.items[i]==item) continue;
        if (out.count==capacity) { overflow=1; return out; }
        out.items[out.count++]=xs.items[i];
    }
    if (append) {
        if (out.count==capacity) overflow=1;
        else out.items[out.count++]=item;
    }
    return out;
}
[[maybe_unused]] static const Json *number_at(Json *slot, Numbers list, double position, bool boolean) {
    int index = list_position(position);
    if (index < 0) index += list.count;
    if (index < 0 || index >= list.count) return NULL;
    *slot = (Json){.kind=boolean ? J_BOOL : J_NUMBER, .number=list.items[index]};
    return slot;
}
[[maybe_unused]] static const Json *list_at(Json *slot, const List *list, double position) {
    int index = list_position(position);
#if defined(EX_SHEET) || defined(EX_CHAT_HISTORY) || defined(EX_FILES)
    if (list->source) return json_at(list->source, index);
#endif
    if (index < 0) index += list->count;
    if (index < 0 || index >= list->count) return NULL;
    *slot = (Json){.kind=J_STRING, .text=list_text(list,index)};
    return slot;
}
[[maybe_unused]] static Numbers join_numbers(Numbers a, Numbers b) {
    if (a.count+b.count>(int)(sizeof a.items/sizeof a.items[0])) { overflow=1; return a; }
    for (int i=0;i<b.count;++i) a.items[a.count++]=b.items[i];
    return a;
}
[[maybe_unused]] static Numbers slice_numbers(Numbers list, double start, double end) {
    int a=offset(start,list.count), b=offset(end,list.count);
    Numbers out={0};
    for (int i=a;i<b;++i) out.items[out.count++]=list.items[i];
    return out;
}
[[maybe_unused]] static Numbers without_number(Numbers list, double value) {
    Numbers out={0};
    for (int i=0;i<list.count;++i)
        if (list.items[i]!=value) out.items[out.count++]=list.items[i];
    return out;
}
