// contract/syntax/src/scope/dials.rs
#include "../syntax.h"

// dials.rs:59-61
struct slice dials_dial_slot(struct slice name) {
    return format("{}{}", DIAL_SLOT, name);
}

// dials.rs:64-67
struct slice dials_shown_state(struct slice name) {
    struct slice dial;
    if (slice_strip_prefix(name, DIAL_SLOT, &dial))
        return dials_dial_read(dial);
    return name;
}

// dials.rs:70-72
struct slice dials_dial_read(struct slice name) {
    return format("dial(\"{}\")", name);
}

// dials.rs:75-77
struct slice_option dials_dial_name(struct slice derive) {
    struct slice rest, name;
    if (!slice_strip_prefix(derive, TEXT("dial(\""), &rest))
        return (struct slice_option){};
    if (!slice_strip_suffix(rest, TEXT("\")"), &name))
        return (struct slice_option){};
    return (struct slice_option){true, name};
}

// dials.rs:80-82
bool dials_dial_word(struct slice name) {
    return slice_starts(name, DIAL_SLOT) || slice_starts(name, TEXT("dial(\""))
           || slice_starts(name, TEXT("setDial(\""));
}

// dials.rs:84-86
struct slice dials_dial_write(struct slice name) {
    return format("setDial(\"{}\")", name);
}

// dials.rs:125-127
void dials_words_at(struct dials_words *self, enum dials_place place) {
    self->place = place;
}

// dials.rs:129-132
void dials_words_enter(struct dials_words *self, struct slice component, bool root) {
    self->place = root ? DIALS_PLACE_ROOT : DIALS_PLACE_CHILD;
    self->component = component;
}

// dials.rs:135-141
void dials_words_states(struct dials_words *self, bool begin) {
    if (self->place == DIALS_PLACE_ROOT && begin)
        self->place = DIALS_PLACE_INITIAL;
    else if (self->place == DIALS_PLACE_INITIAL && !begin)
        self->place = DIALS_PLACE_ROOT;
}

// dials.rs:143-145
void dials_words_refuse(struct dials_words *self, struct slice id, struct slice message,
                        struct syntax_span span) {
    PUSH(&self->refused, {id, message, span});
}

// dials.rs:149-152
bool dials_words_own(const struct dials_words *self, struct slice name, struct syntax_span span) {
    if (span.source_id >= self->dials.own.count)
        return false;
    struct slice_option own = self->dials.own.at[span.source_id];
    return own.some && slice_equal(own.value, name);
}

// dials.rs:155-189
struct size_option dials_words_find(struct dials_words *self, struct slice name, struct syntax_span span) {
    for (size_t i = 0; i < self->dials.runtime.count; i++)
        if (slice_equal(self->dials.runtime.at[i].name, name))
            return (struct size_option){true, i};
    if (self->dials.unreadable) {
        PUSH(&self->dials.runtime, {name, 0, 0, 1, 1, false, span});
        return (struct size_option){true, self->dials.runtime.count - 1};
    }
    struct slice message;
    if (slice_list_has(self->dials.fixed, name)) {
        message =
            format("`{}` is fixed at build. Add `runtime` to its line to change it while the app runs", name);
    } else {
        struct builder has = {};
        if (!self->dials.runtime.count)
            put(&has, TEXT("no run-time dial"));
        for (size_t i = 0; i < self->dials.runtime.count; i++) {
            if (i + 1 == self->dials.runtime.count && i > 0)
                put(&has, TEXT(" and "));
            else if (i > 0)
                put(&has, TEXT(", "));
            put_format(&has, "`{}`", self->dials.runtime.at[i].name);
        }
        message = format("`{}` is not a run-time dial of the design. It has {}", name, built(&has));
    }
    dials_words_refuse(self, RUNTIME, message, span);
    return (struct size_option){};
}

// dials.rs:192-211
struct expr dials_words_value(struct dials_words *self, size_t i, struct syntax_span span) {
    const struct dials_runtime_dial *dial = &self->dials.runtime.at[i];
    struct slice name = dials_dial_read(dial->name);
    switch (self->place) {
    case DIALS_PLACE_FIXED:
        dials_words_refuse(
            self, RUNTIME,
            format("`{}` changes while the app runs, and this value is fixed at build. Read it in a "
                   "component and pass it on",
                   name),
            span);
        break;
    case DIALS_PLACE_INITIAL: {
        self->initial = true;
        struct expr value = {EXPR_IDENT, .ident = {dials_dial_slot(dial->name), span}};
        return dials_runtime_dial_rounded(dial, value, span);
    }
    case DIALS_PLACE_CHILD: {
        struct dials_uses *uses = slice_dials_uses_map_entry(&self->uses, self->component, nullptr);
        size_set_add(&uses->read, i);
        break;
    }
    case DIALS_PLACE_FUNCTION:
    case DIALS_PLACE_ROOT:
        break;
    }
    return (struct expr){EXPR_IDENT, .ident = {name, span}};
}

// dials.rs:215-251
bool dials_words_read(struct dials_words *self, struct expr *e, bool handler) {
    if (e->kind != EXPR_CALL)
        return false;
    struct slice name = e->call.name;
    struct expr_list *args = &e->call.args;
    struct syntax_span span = e->call.span;
    handler = handler && slice_is(name, "dial");
    bool own = handler || dials_words_own(self, name, span);
    if ((!slice_is(name, "dial") && !own)
        || (self->dials.runtime.count == 0 && (own || self->dials.declared)))
        return false;
    if (own) {
        struct slice what, place;
        if (handler) {
            place = format("`{}`", self->component);
            what = format("an action, prop or inject of {}", place);
        } else {
            what = TEXT("a `fn` or shape of the app");
            place = TEXT("the app");
        }
        struct slice message = format(
            "`dial()` names both the value of a run-time dial and {}. Rename the one in {}", what, place);
        dials_words_refuse(self, TEXT("syntax-call-ambiguous"), message, span);
        return true;
    }
    struct size_option found = {};
    if (args->count == 1 && args->at[0].kind == EXPR_STR) {
        struct slice dial = args->at[0].str.text;
        found = dials_words_find(self, dial, span);
    } else {
        dials_words_refuse(
            self, TEXT("type-dial"),
            TEXT("`dial` takes the name of a run-time dial of the design, in quotes: `dial(\"hue\")`"), span);
    }
    *e = found.some ? dials_words_value(self, found.value, span) : dials_number(0., span);
    return true;
}

// dials.rs:255-262
bool dials_words_written_as_value(struct dials_words *self, const struct expr *e) {
    if (self->dials.set_declared)
        return false;
    dials_words_refuse(
        self, TEXT("type-dial"),
        TEXT("`setDial` is a statement. Write it in an action of this component, and name that action "
             "here"),
        expr_span(e));
    return true;
}

// dials.rs:265-276
void dials_words_arguments(struct dials_words *self, struct slice name, struct expr_list *args,
                           struct syntax_span span) {
    const struct size_set *dials = slice_size_set_map_get(self->functions, name);
    if (!dials)
        return;
    const size_t *parameters = slice_size_map_get(self->parameters, name);
    if (!parameters)
        UNREACHABLE("a fn with dials has its parameter count");
    size_t takes = *parameters;
    size_t given = args->count;
    if (takes != given) {
        struct slice shown_name = calls_shown(name);
        struct slice message = format("`{}` takes {} argument(s), given {}", shown_name, takes, given);
        dials_words_refuse(self, TEXT("type-arity"), message, span);
        return;
    }
    EACH (i, *dials)
        PUSH(args, dials_words_value(self, *i, span));
}

// dials.rs:281-313
void dials_words_write(struct dials_words *self, struct slice *name, struct expr_list *args,
                       struct syntax_span span, bool declared) {
    if (!slice_is(*name, "setDial") || (declared && self->dials.runtime.count == 0))
        return;
    if (declared) {
        struct slice owner = self->component;
        struct slice message =
            format("`setDial()` names both the statement that sets a run-time dial and an action, "
                   "prop or inject of `{}`. Rename the one in `{}` and update its bindings",
                   owner, owner);
        dials_words_refuse(self, TEXT("syntax-call-ambiguous"), message, span);
        return;
    }
    if (args->count != 2 || args->at[0].kind != EXPR_STR || args->at[1].kind == EXPR_NAMED_ARG) {
        dials_words_refuse(self, TEXT("type-dial"),
                           TEXT("`setDial` takes the name of a run-time dial, in quotes, and a number: "
                                "`setDial(\"hue\", value)`"),
                           span);
        return;
    }
    struct slice dial = args->at[0].str.text;
    struct size_option i = dials_words_find(self, dial, span);
    if (!i.some)
        return;
    struct dials_uses *uses = slice_dials_uses_map_entry(&self->uses, self->component, nullptr);
    size_set_add(&uses->write, i.value);
    *name = dials_dial_write(dial);
    REMOVE(args, 0, 1);
}

// dials.rs:316-318
struct expr dials_number(double value, struct syntax_span span) {
    return (struct expr){EXPR_NUMBER, .number = {value, span}};
}
