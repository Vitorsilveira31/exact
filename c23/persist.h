#ifdef EX_PERSIST
// The host stages one JSON value per key and applies a complete batch
// before attaching views. Invalid slots leave their initial value intact.
static char persist_bytes[EX_PERSIST_BYTES];
static bool persist_loading, persist_staged;
char *ex_persist_buffer(void) { return persist_bytes; }
int ex_persist_count(void) { return EX_PERSIST; }
const char *ex_persist_key(int i) {
    return i >= 0 && i < EX_PERSIST ? persist_slots[i].key : "";
}

// The wire format stores records as ordered tuples. Restore the named
// fields expected by Contract only in scratch, before adopting the value.
static bool persist_decode(Json *v, const PersistType *t, bool item) {
    if (!item && t->optional && v->kind == J_NULL) return true;
    if (!item && t->bound) {
        if (v->kind != J_ARRAY || (t->bound > 0 && v->count > t->bound)) return false;
        bool nested = t->kind == J_ARRAY;
        for (Json *p = v->first; p; p = p->next)
            if (!persist_decode(p, nested ? t->fields : t, !nested)) return false;
        return true;
    }
#ifdef EX_PERSIST_RECORDS
    if (t->fields) {
        if (v->kind != J_ARRAY) return false;
        Json *p = v->first;
        for (const PersistType *f = t->fields; f->name; ++f) {
            if (!p || !persist_decode(p, f, false)) return false;
            p->key = f->name;
            p = p->next;
        }
        v->kind = J_OBJECT;
        return !p;
    }
#endif
#ifdef EX_PERSIST_ID
    if (t->kind==EX_PERSIST_ID) {
        if (v->kind!=J_NUMBER) return false;
        v->kind=EX_PERSIST_ID;
        return true;
    }
#endif
    if (v->kind != t->kind) return false;
    if (t->kind == J_NUMBER || t->kind == J_BOOL) return true;
    if (t->allowed) {
        const char *const *a = t->allowed;
        while (*a && !equal(*a, v->text)) ++a;
        if (!*a) return false;
    }
    // Optional strings live in a Document. save_rows enforces its byte limit.
    if (t->optional && !item) return true;
    int capacity = item ? LIST_WIDTH : CAP;
    for (int j = 0; j < capacity; ++j)
        if (!v->text[j]) return true;
    return false;
}

void ex_persist_begin(void) {
    pending = model;
    persist_loading = !overflow;
    persist_staged = false;
}

// Number-backed IDs share the in-memory List representation with text.
// Only the storage boundary translates their canonical spelling to JSON.
static bool persist_text_list(int kind) {
#ifdef EX_PERSIST_ID
    if (kind == EX_PERSIST_ID) return true;
#endif
    return kind == J_STRING;
}

int ex_persist_load(int i, const char *bytes, int size) {
    if (!persist_loading || i < 0 || i >= EX_PERSIST) return 0;
#if defined(EX_PERSIST_RECORDS) || defined(EX_PERSIST_NESTED)
    static Json values[JSON_VALUES > EX_PERSIST_VALUES ? JSON_VALUES : EX_PERSIST_VALUES];
#else
    Json values[EX_PERSIST_VALUES];
#endif
    if (!json_read_into(persist_bytes, EX_PERSIST_BYTES, values, sizeof values / sizeof *values, bytes, size))
        return 0;
    Json *v = values;
    const struct PersistSlot *s = &persist_slots[i];
    const PersistType *t = &s->type;
    if (s->shape) {
        if (v->kind != J_ARRAY || v->count != 2 || v->first->kind != J_STRING ||
            !equal(s->shape, v->first->text)) return 0;
        v = v->first->next;
    }
    if (!persist_decode(v, t, false)) return 0;
    if (s->storage) {
        const Json *current = *(const Json *const *)s->live;
        const Json *copy = v->kind == J_NULL ? NULL : save_rows(s->storage, current, v);
        if (overflow) {
            overflow = 0;
            return 0;
        }
        *(const Json **)s->edit = copy;
    } else if (t->bound) {
        if (persist_text_list(t->kind)) {
            if (v->count > LIST_ROWS) return 0;
            List *list = s->edit;
            list->count = 0;
            for (const Json *p = v->first; p; p = p->next) {
                const char *text = p->text;
#ifdef EX_PERSIST_ID
                char number[32];
                if (t->kind == EX_PERSIST_ID) text = decimal(number, p->number);
#endif
                if (!list_push(list, text)) { overflow = 0; return 0; }
            }
        } else *(Numbers *)s->edit = number_array(v);
    }
#ifdef EX_PERSIST_ID
    else if (t->kind==EX_PERSIST_ID) decimal(s->edit,v->number);
#endif
    else if (t->kind == J_STRING) copy_text(s->edit, v->text);
    else if (t->kind == J_BOOL) *(int *)s->edit = v->number != 0;
    else *(double *)s->edit = v->number;
    persist_staged = true;
    return 1;
}

int ex_persist_apply(void) {
    if (!persist_loading) return 0;
    persist_loading = false;
    return !persist_staged || commit();
}

static void persist_encode(JsonWriter *w, const Json *v, const PersistType *t, bool item) {
    if (!v && t->optional && !item) {
        json_raw(w, "null");
    } else if (!item && t->bound) {
        json_emit(w, '[');
        bool nested = t->kind == J_ARRAY;
        for (const Json *p = v ? v->first : NULL; p; p = p->next) {
            if (p != v->first) json_emit(w, ',');
            persist_encode(w, p, nested ? t->fields : t, !nested);
        }
        json_emit(w, ']');
#ifdef EX_PERSIST_RECORDS
    } else if (t->fields) {
        json_emit(w, '[');
        for (const PersistType *f = t->fields; f->name; ++f) {
            if (f != t->fields) json_emit(w, ',');
            persist_encode(w, json_member(v, f->name), f, false);
        }
        json_emit(w, ']');
#endif
#ifdef EX_PERSIST_ID
    } else if (t->kind==EX_PERSIST_ID && v && v->kind==J_STRING) {
        Json id=id_number_field(NULL,v->text);
        json_encode(w,&id,0);
#endif
    } else json_encode(w, v, 0);
}

const char *ex_persist_json(int i) {
    if (overflow || i < 0 || i >= EX_PERSIST) return "";
    const struct PersistSlot *s = &persist_slots[i];
    const PersistType *t = &s->type;
    JsonWriter w = {.out = persist_bytes, .cap = EX_PERSIST_BYTES};
    if (s->storage) {
        if (s->shape) {
            json_emit(&w, '[');
            json_quote(&w, s->shape);
            json_emit(&w, ',');
        }
        persist_encode(&w, *(const Json *const *)s->live, t, false);
        if (s->shape) json_emit(&w, ']');
    } else if (t->bound) {
        const List *text = s->live;
        const Numbers *numbers = s->live;
        bool strings = persist_text_list(t->kind);
        int n = strings ? text->count : numbers->count;
        json_emit(&w, '[');
        for (int j = 0; j < n; ++j) {
            if (j) json_emit(&w, ',');
            if (strings) persist_encode(&w, &(Json){.kind = J_STRING, .text = list_text(text,j)}, t, true);
            else json_encode(&w, &(Json){.kind = t->kind, .number = numbers->items[j]}, 0);
        }
        json_emit(&w, ']');
#ifdef EX_PERSIST_ID
    } else if (t->kind==EX_PERSIST_ID) {
        Json id=id_number_field(NULL,s->live);
        json_encode(&w,&id,0);
#endif
    } else if (t->kind == J_STRING) json_quote(&w, s->live);
    else {
        double value = t->kind == J_BOOL ? *(const int *)s->live : *(const double *)s->live;
        json_encode(&w, &(Json){.kind = t->kind, .number = value}, 0);
    }
    // A failed save must never poison the next user action.
    if (overflow) {
        overflow = 0;
        return "";
    }
    w.out[w.n] = 0;
    return w.out;
}
#endif
