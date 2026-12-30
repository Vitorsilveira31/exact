// contract/cli/src/sources/helpers.rs
#include "../driver.h"

// helpers.rs:10-14
struct slice_set helpers_builtin_types(void) {
    struct ast_file file = {};
    struct types_shapes shapes = {};
    struct type_error error = {};
    struct slice_set out = {};
    if (types_check_declarations(&file, NULL, &shapes, &error)) {
        EACH (e, shapes.map)
            slice_set_add(&out, e->key);
    }
    return out;
}

// helpers.rs:17-21
bool helpers_compiler_call(struct slice name) {
    return stdlib_from_name(name).some || slice_list_has(STATUS_CALLS, name)
           || slice_in(name, "path", "t", "formatId", "localId");
}

// helpers.rs:24-45
struct scope_kind_slice_pair_list helpers_declarations(const struct ast_file *file) {
    struct scope_kind_slice_pair_list out = {};
    EACH (c, file->components)
        PUSH(&out, {SCOPE_KIND_COMPONENT, c->name});
    EACH (s, file->shapes)
        PUSH(&out, {SCOPE_KIND_CALL, s->name});
    EACH (e, file->enums)
        PUSH(&out, {SCOPE_KIND_CALL, e->name});
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (vnext) {
        EACH (e, vnext->enum_vocabs)
            PUSH(&out, {SCOPE_KIND_CALL, e->key});
        EACH (d, vnext->data_decls)
            PUSH(&out, {SCOPE_KIND_CALL, d->name});
    }
    EACH (f, file->fns)
        PUSH(&out, {SCOPE_KIND_CALL, f->name});
    EACH (m, file->modules)
        PUSH(&out, {SCOPE_KIND_CALL, m->name});
    EACH (s, file->styles)
        PUSH(&out, {SCOPE_KIND_STYLE, s->name});
    EACH (d, file->decorations)
        PUSH(&out, {SCOPE_KIND_DECORATION, d->name});
    EACH (a, file->atoms)
        PUSH(&out, {SCOPE_KIND_ATOM, a->name});
    EACH (k, file->keyframes)
        PUSH(&out, {SCOPE_KIND_KEYFRAMES, k->name});
    EACH (t, file->timelines)
        PUSH(&out, {SCOPE_KIND_TIMELINE, t->name});
    return out;
}

// helpers.rs:48-56
struct slice helpers_described(const struct use_decl *u) {
    struct slice_list names = {};
    EACH (n, u->names)
        PUSH(&names, n->name);
    return format("`use {} from \"{}\"`", slice_join(names, TEXT(", ")), u->path);
}

// helpers.rs:58-93
struct compile_error helpers_unknown(const struct use_decl *u, const struct use_name *n,
                                     struct syntax_scope_scope *from) {
    static const struct kind_label {
        enum scope_kind kind;
        struct slice label;
    } KINDS[] = {
        {SCOPE_KIND_COMPONENT, TEXT("components")}, {SCOPE_KIND_CALL, TEXT("shapes and functions")},
        {SCOPE_KIND_STYLE, TEXT("styles")},         {SCOPE_KIND_DECORATION, TEXT("decorations")},
        {SCOPE_KIND_ATOM, TEXT("atoms")},           {SCOPE_KIND_KEYFRAMES, TEXT("keyframes")},
        {SCOPE_KIND_TIMELINE, TEXT("timelines")},
    };
    struct slice_list choices = {};
    for (uint32_t k = 0; k < sizeof KINDS / sizeof KINDS[0]; k++) {
        struct slice_list names = {};
        EACH (e, from->names) {
            if (e->key.first == KINDS[k].kind)
                PUSH(&names, format("`{}`", e->key.second));
        }
        SORT(&names, slice_order);
        if (names.count)
            PUSH(&choices, format("{}: {}", KINDS[k].label, slice_join(names, TEXT(", "))));
    }
    struct slice available = choices.count ? format("available {}", slice_join(choices, TEXT("; ")))
                                           : TEXT("this file declares nothing that can be used");
    return helpers_name_error(
        TEXT("contract-use-unknown"),
        format("`{}` declares no component, shape, style, function, keyframes, or timeline `{}`; {}", u->path,
               n->name, available),
        n->span);
}

// helpers.rs:96-105
struct compile_error helpers_unreadable_target(struct compile_error error, struct slice_option target) {
    if (target.some) {
        struct related_location_list related = {};
        PUSH(&related, {syntax_span_at(1, 1, 1, error.span.source_id),
                        {true, target.value},
                        TEXT("the referenced file is unreadable")});
        error.related = related;
    }
    return error;
}

// helpers.rs:107-116
struct compile_error helpers_name_error(struct slice id, struct slice message, struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("use"), .id = id, .message = message, .span = span};
}

// helpers.rs:118-120
struct compile_error helpers_use_error(struct slice id, struct slice message, const struct use_decl *u) {
    return helpers_name_error(id, message, u->span);
}
