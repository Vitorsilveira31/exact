// forma/src/check/scope.rs
#include "../forma.h"

// The checker's names as the folds read them, through the scope.
static bool scope_named(void *self, struct slice name, struct fold_named *out, struct fold_error *error) {
    return forma_scope_scope_named(self, name, out, error);
}

static bool scope_base(void *self, struct slice name) {
    return forma_scope_scope_base(self, name);
}

static struct fold_runtime_dial_option scope_runtime(void *self, struct slice name) {
    return forma_scope_scope_runtime(self, name);
}

static struct fold_error scope_runtime_use(void *self, size_t dial, bool mixed) {
    return forma_scope_scope_runtime_use(self, dial, mixed);
}

static struct fold_names scope_names(struct forma_scope_scope *scope) {
    return (struct fold_names){
        .self = scope,
        .named = scope_named,
        .base = scope_base,
        .runtime = scope_runtime,
        .runtime_use = scope_runtime_use,
    };
}

// scope.rs:9-34
struct forma_measure_value_fold_error_result_option forma_scope_scope_declared(struct forma_scope_scope *self,
                                                                               struct slice name) {
    struct check_checker *c = self->checker;
    struct size_option token = {};
    const size_t *found = slice_size_map_get(c->names, name);
    if (found) {
        token = (struct size_option){true, *found};
    } else {
        struct slice_slice_pair_option key = check_checker_role_key(c, name);
        if (key.some)
            token = check_lookup_size(c->names, TEXT(""), key.value.second);
    }
    if (token.some) {
        check_checker_note_token(c, token.value);
        struct forma_measure_value_option value = check_checker_value(c, token.value, self->tuple);
        struct forma_measure_value_fold_error_result result = {};
        result.ok = value.some;
        if (value.some)
            result.value = value.value;
        return (struct forma_measure_value_fold_error_result_option){true, result};
    }
    struct size_dial_value_pair *dial = slice_size_dial_value_pair_map_get(c->dials, name);
    if (!dial)
        return (struct forma_measure_value_fold_error_result_option){};
    const size_t *i = LAST(c->stack);
    if (i)
        size_set_add(&c->reads.at[*i], dial->first);
    struct forma_measure_value value = {};
    switch (dial->second.kind) {
    case DIAL_VALUE_INHERITED:
        value.kind = FORMA_MEASURE_VALUE_INHERITED;
        value.inherited = measure_kind_parse(dial_kind_name(dial->second.inherited)).value;
        break;
    case DIAL_VALUE_COLOR:
        value.kind = FORMA_MEASURE_VALUE_COLOR;
        value.color = fold_folded_clone(&dial->second.color);
        break;
    case DIAL_VALUE_NUMBER:
        value.kind = FORMA_MEASURE_VALUE_NUMBER;
        value.number = dial->second.number;
        break;
    case DIAL_VALUE_LENGTH:
        value.kind = FORMA_MEASURE_VALUE_LENGTH;
        value.length = (struct measure_length){.kind = MEASURE_LENGTH_PX, .px = dial->second.length};
        break;
    }
    struct forma_measure_value_fold_error_result result = {.ok = true, .value = value};
    return (struct forma_measure_value_fold_error_result_option){true, result};
}

// scope.rs:37-47
bool forma_scope_scope_base(struct forma_scope_scope *self, struct slice name) {
    struct check_checker *c = self->checker;
    bool base = false;
    EACH (b, c->bases) {
        if (slice_equal(*b, name)) {
            base = true;
            break;
        }
    }
    base = base && !slice_size_map_has(c->names, name);
    const size_t *i = LAST(c->stack);
    if (base && i) {
        check_checker_note_base(c, name);
        if (!slice_list_has(c->based.at[*i], name))
            PUSH(&c->based.at[*i], name);
    }
    return base;
}

// scope.rs:49-53
struct fold_runtime_dial_option forma_scope_scope_runtime(struct forma_scope_scope *self, struct slice name) {
    struct check_checker *c = self->checker;
    const size_t *i = LAST(c->stack);
    bool colour = i && c->kinds.at[*i] == MEASURE_KIND_COLOR;
    if (!colour)
        return (struct fold_runtime_dial_option){};
    return check_checker_runtime_dial(c, name);
}

// scope.rs:55-57
struct fold_error forma_scope_scope_runtime_use(const struct forma_scope_scope *self, size_t dial,
                                                bool mixed) {
    return check_checker_runtime_use(self->checker, dial, mixed);
}

// scope.rs:59-108
bool forma_scope_scope_named(struct forma_scope_scope *self, struct slice name, struct fold_named *out,
                             struct fold_error *error) {
    struct check_checker *c = self->checker;
    struct fold_runtime_dial_option dial = check_checker_runtime_dial(c, name);
    if (dial.some) {
        *error = check_checker_runtime_use(c, dial.value.index, false);
        return false;
    }
    if (forma_scope_scope_base(self, name)) {
        *error = (struct fold_error){
            TEXT("forma-base-expression"),
            format("`{}` is a base length, each platform's own: a length or a shadow's length names it "
                   "(`card.pad = {}`, `calc({} * 2)`, `0 {} 4px black`), but no other value can, unless the "
                   "design "
                   "sets it",
                   name, name, name, name),
        };
        return false;
    }
    struct forma_measure_value_fold_error_result_option declared = forma_scope_scope_declared(self, name);
    if (declared.some) {
        if (!declared.value.ok) {
            *error = declared.value.error;
            return false;
        }
        struct forma_measure_value v = declared.value.value;
        switch (v.kind) {
        case FORMA_MEASURE_VALUE_INHERITED:
            *error = inherit_computed(name);
            return false;
        case FORMA_MEASURE_VALUE_COLOR: {
            const size_t *i = LAST(c->stack);
            if (i && c->kinds.at[*i] != MEASURE_KIND_COLOR) {
                struct fold_names names = scope_names(self);
                if (!fold_folded_fixed(&v.color, &names, error))
                    return false;
            }
            *out = (struct fold_named){.kind = FOLD_NAMED_COLOR, .color = v.color};
            return true;
        }
        case FORMA_MEASURE_VALUE_LENGTH:
            *out = (struct fold_named){.kind = FOLD_NAMED_LENGTH, .length = v.length};
            return true;
        case FORMA_MEASURE_VALUE_NUMBER:
            *out = (struct fold_named){.kind = FOLD_NAMED_NUMBER, .number = v.number};
            return true;
        case FORMA_MEASURE_VALUE_SHADOW:
            *out = (struct fold_named){.kind = FOLD_NAMED_SHADOW, .shadow = v.shadow};
            return true;
        case FORMA_MEASURE_VALUE_DURATION:
            *out = (struct fold_named){.kind = FOLD_NAMED_DURATION, .duration = v.duration};
            return true;
        case FORMA_MEASURE_VALUE_EASING:
            *out = (struct fold_named){.kind = FOLD_NAMED_EASING, .easing = v.easing};
            return true;
        case FORMA_MEASURE_VALUE_TYPE:
            *out = (struct fold_named){.kind = FOLD_NAMED_TYPE, .type = v.type};
            return true;
        case FORMA_MEASURE_VALUE_FAMILY:
            *out = (struct fold_named){.kind = FOLD_NAMED_FAMILY, .family = v.family};
            return true;
        }
    }
    if (slice_set_has(c->refused_names, name) || slice_set_has(c->refused_names, slice_ascii_lower(name))) {
        *error = (struct fold_error){};
        return false;
    }
    if (slice_set_has(c->icons, name)) {
        *error = (struct fold_error){
            TEXT("forma-kind"),
            format("`{}` is an icon: a `symbol:` source names it, not a value", name),
        };
        return false;
    }
    struct slice_slice_pair_option role = check_lookup_slice_slice_pair(c->roles, TEXT(""), name);
    if (role.some) {
        *out = (struct fold_named){.kind = FOLD_NAMED_ROLE, .role = role.value.second};
        return true;
    }
    *out = (struct fold_named){.kind = FOLD_NAMED_UNKNOWN};
    return true;
}

// scope.rs:112-122
void check_checker_note_token(struct check_checker *self, size_t j) {
    const size_t *i = LAST(self->stack);
    if (!i)
        return;
    size_set_add(&self->refs.at[*i], j);
    const struct size_option *t = LAST(self->at);
    if (!t || !t->some)
        return;
    struct size_size_pair key = {*i, t->value};
    struct u32_list_slice_list_pair *entry =
        size_size_pair_u32_list_slice_list_pair_map_entry(&self->tuple_refs, key, nullptr);
    bool seen = false;
    EACH (r, entry->first)
        seen |= *r == (uint32_t)j;
    if (!seen)
        PUSH(&entry->first, (uint32_t)j);
}
