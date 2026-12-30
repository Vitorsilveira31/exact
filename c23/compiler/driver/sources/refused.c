// contract/cli/src/sources/refused.rs
#include "../driver.h"

// Whether `e` is one of the refusals of `list`, as `Vec::contains` finds it.
static bool compile_error_in(struct compile_error_list list, const struct compile_error *e) {
    EACH (x, list) {
        if (compile_error_equal(x, e))
            return true;
    }
    return false;
}

// The refusals of a refused join: the data words, then the others that the data words do not name,
// capped. `later` holds the refusals of the result, empty when they are not kept.
static struct compile_error_list refused_joined_errors(const struct refused_refused *self, bool recovering,
                                                       struct compile_error_list later) {
    struct compile_error_list rest = {};
    EACH (e, self->errors) {
        if (!compile_error_in(self->data_words, e))
            PUSH(&rest, *e);
    }
    EACH (e, later) {
        bool kept = !recovering || (!refused_refused_hides(self, e) && !slice_is(e->id, "type-cannot-infer"));
        if (kept && !compile_error_in(self->data_words, e))
            PUSH(&rest, *e);
    }
    struct compile_error_list all = compile_error_list_clone(self->data_words);
    EXTEND(&all, excerpt_cap_diagnostics(rest));
    return all;
}

// refused.rs:31-52
bool refused_refused_join_ast_file(const struct refused_refused *self,
                                   struct ast_file_compile_error_list_result result, struct ast_file *out,
                                   struct compile_error_list *error) {
    bool recovering = self->errors.count > 0;
    if (!recovering && self->data_words.count == 0) {
        if (!result.ok) {
            *error = excerpt_cap_diagnostics(result.error);
            return false;
        }
        *out = result.value;
        return true;
    }
    struct compile_error_list later = {};
    if (!self->whole && !result.ok)
        later = result.error;
    *error = refused_joined_errors(self, recovering, later);
    return false;
}

// refused.rs:31-52
bool refused_refused_join_lowered_plan_source_map_option_pair(
    const struct refused_refused *self,
    struct lowered_plan_source_map_option_pair_compile_error_list_result result,
    struct lowered_plan_source_map_option_pair *out, struct compile_error_list *error) {
    bool recovering = self->errors.count > 0;
    if (!recovering && self->data_words.count == 0) {
        if (!result.ok) {
            *error = excerpt_cap_diagnostics(result.error);
            return false;
        }
        *out = result.value;
        return true;
    }
    struct compile_error_list later = {};
    if (!self->whole && !result.ok)
        later = result.error;
    *error = refused_joined_errors(self, recovering, later);
    return false;
}

// refused.rs:55-57
bool refused_refused_hides(const struct refused_refused *self, const struct compile_error *e) {
    EACH (hidden, self->hidden) {
        if (refused_caused(e, hidden->first, &hidden->second))
            return true;
    }
    return false;
}

// refused.rs:65-160
bool refused_caused(const struct compile_error *e, uint32_t source, const struct hidden *h) {
    bool passed = slice_in(e->id, "syntax-call-target", "analyze-unknown-action", "type-unknown-command");
    if (h->lines.some && !passed) {
        struct u32_u32_pair lines = h->lines.value;
        if (e->span.source_id != source || e->span.line < lines.first || e->span.line > lines.second)
            return false;
    }
    struct slice name = h->name;
    struct slice message = e->message;
    bool member = h->component.some;
    // A name declared at the top of the file (not a member), by one of the kinds or by a `use` line.
    bool use = slice_is(h->kind, "use");
    bool top = !member;
    bool callable =
        (top && (use || slice_in(h->kind, "fn", "source"))) || (member && slice_is(h->kind, "action"));
    if (slice_is(e->id, "contract-use-unknown")) {
        struct slice subject = {};
        return top
               && slice_split_once(
                   message, TEXT("` declares no component, shape, style, function, keyframes, or timeline "),
                   NULL, &subject)
               && slice_starts(subject, format("`{}`;", name));
    }
    if (slice_is(e->id, "type-unknown-name")) {
        bool declared = top && (use || slice_in(h->kind, "fn", "source", "shape", "type", "routes"));
        return (member || declared) && slice_starts(message, format("unknown name `{}`", name));
    }
    if (slice_is(e->id, "type-unknown")) {
        return top && (use || slice_in(h->kind, "shape", "type"))
               && slice_starts(message, format("unknown type `{}`", name));
    }
    if (slice_in(e->id, "syntax-unknown-component", "type-unknown-component", "analyze-unknown-component")) {
        return top && (use || slice_is(h->kind, "component"))
               && slice_starts(message, format("unknown component `{}`", name));
    }
    if (slice_is(e->id, "type-unknown-function")) {
        bool declared = top && (use || slice_in(h->kind, "shape", "type"));
        return ((callable || declared)
                && slice_starts(message, format("`{}` is not in the stdlib roster", name)))
               || (callable
                   && (slice_equal(message, format("declare `routes` to use `{}`", name))
                       || (slice_is(name, "empty")
                           && slice_equal(
                               message,
                               TEXT(
                                   "write `[]` for an empty list; `empty()` is only a resource's `else`")))));
    }
    if (slice_is(e->id, "lower-unknown-class")) {
        return top && (use || slice_is(h->kind, "style"))
               && slice_equal(message, format("`class={}`: no `style {}` in this file", name, name));
    }
    if (slice_is(e->id, "lower-animation-name")) {
        return top && (use || slice_is(h->kind, "keyframes"))
               && slice_equal(
                   message, format("`animation` names `{}`, and no `keyframes {}` is declared", name, name));
    }
    if (slice_in(e->id, "syntax-call-target", "analyze-unknown-action", "type-unknown-command")) {
        return (callable || member) && slice_starts(message, format("`{}` is ", name));
    }
    if (slice_is(e->id, "type-assign-not-state")) {
        return member && slice_in(h->kind, "state", "mutation")
               && slice_starts(message, format("`{}` is ", name));
    }
    if (slice_is(e->id, "type-send-not-mutation")) {
        return member && slice_is(h->kind, "mutation") && slice_starts(message, format("`{}` is ", name));
    }
    if (slice_in(e->id, "type-refresh-not-resource", "type-refreshes-not-resource",
                 "type-current-argument")) {
        return member && slice_is(h->kind, "resource") && slice_starts(message, format("`{}` is ", name));
    }
    if (slice_in(e->id, "type-pending-argument", "type-failed-argument", "type-failure-argument")) {
        return member && slice_in(h->kind, "resource", "mutation")
               && slice_starts(message, format("`{}` is ", name));
    }
    // `path()` is the intrinsic unless a `fn path` is declared; an action never replaces it. Every
    // `route-unknown` is the intrinsic's, some about the route table without naming `path`.
    if (slice_is(e->id, "route-unknown")) {
        return slice_is(name, "path") && top && (use || slice_is(h->kind, "fn"));
    }
    if (slice_is(e->id, "type-now-renamed")) {
        return callable && slice_is(name, "now") && slice_equal(message, NOW_REFUSED);
    }
    if (slice_is(e->id, "type-refused-idiom")) {
        struct slice_option why = idioms_refusal(name);
        return callable
               && ((why.some && slice_equal(message, why.value))
                   || (slice_is(name, "replace")
                       && slice_starts(message, TEXT("`replace(nav, location)` is the router's"))));
    }
    // The roster function of the same name checked the call instead.
    if (slice_is(e->id, "type-argument")) {
        return (slice_is(name, "path") && top && (use || slice_is(h->kind, "fn"))
                && slice_starts(message, TEXT("`path()` expects a string, number, or `Id<T>`, given `")))
               || (callable && slice_starts(message, TEXT("argument "))
                   && slice_contains(message, format(" of `{}` expects ", name)));
    }
    if (slice_is(e->id, "type-arity")) {
        return callable && slice_starts(message, format("`{}` takes ", name));
    }
    return false;
}

// refused.rs:164-183
bool loader_check_collection_count(const struct loader *self, struct sources_unit_ref_list units,
                                   struct compile_error_list *error) {
    struct collection_decl_ref_list declarations = {};
    EACH (unit, units) {
        struct collection_decl_list collections = ast_file_collections(&(*unit)->file);
        EACH (decl, collections) {
            PUSH(&declarations, decl);
        }
    }
    struct type_error_syntax_span_pair_option found = collections_collection_count_error(declarations);
    if (!found.some)
        return true;
    struct compile_error refusal = compile_error_from_type_error(found.value.first);
    struct syntax_span first = found.value.second;
    struct slice file = loader_shown(self, first.source_id);
    refusal.message = format("{} (first declared in `{}`)", refusal.message, file);
    struct related_location note = {.span = first, .note = TEXT("first collection declared here")};
    refusal.related = LIST_OF(struct related_location_list, note);
    *error = LIST_OF(struct compile_error_list, sources_sources_resolve(&self->sources, refusal));
    return false;
}
