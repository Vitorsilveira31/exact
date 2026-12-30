// contract/syntax/src/scope/calls.rs
#include "../syntax.h"

struct local_test {
    const struct rewriter *self;
    struct slice name;
};

static bool call_is_local(void *context) {
    const struct local_test *test = context;
    return rewriter_local(test->self, test->name);
}

// calls.rs:10-12
bool calls_record_call(struct expr_list args, bool file_fn, bool (*bound)(void *context), void *context) {
    return !file_fn && (args.count > 0 || !bound(context));
}

// calls.rs:51-83
void calls_fill_shape_field_defaults(struct ast_file *file) {
    const struct v_next_syntax *vn = ast_file_vnext(file);
    if (!vn || !vn->field_defaults.count)
        return;
    struct defaults defaults = {};
    EACH (e, vn->field_defaults) {
        struct slice_field_default_pair_list *list =
            slice_slice_field_default_pair_list_map_entry(&defaults.fields, e->key.first, nullptr);
        PUSH(list, {e->key.second, field_default_clone(&e->value)});
    }
    EACH (f, file->fns)
        slice_set_add(&defaults.functions, f->name);
    if (file->names.collections) {
        struct collection_syntax *collections = file->names.collections;
        EACH (entry, collections->writes) {
            if (entry->value.op != COLLECTION_OP_ADD)
                continue;
            EACH (decl, collections->declarations)
                if (slice_equal(decl->name, entry->value.target)) {
                    syntax_span_slice_map_put(&defaults.generated_keys, entry->key, decl->key);
                    break;
                }
        }
    }
    struct syntax_scope_scope scope = syntax_scope_scope_default();
    struct rewriter rewriter = rewriter_new(&scope, nullptr);
    rewriter.defaults = &defaults;
    struct syntax_error error = {};
    if (!scope_walk(file, rewriter, &error))
        UNREACHABLE("an empty scope refuses nothing");
}

// calls.rs:86-149
bool rewriter_call(struct rewriter *self, struct slice *name, struct expr_list *args, struct syntax_span span,
                   struct syntax_span_option command, struct syntax_error *error) {
    bool private_target;
    if (!rewriter_reads_private_target(self, *name, *args, &private_target, error))
        return false;
    if (private_target)
        return true;
    if (self->defaults) {
        if (!rewriter_exprs(self, args, error))
            return false;
        const struct slice_field_default_pair_list *fields =
            slice_slice_field_default_pair_list_map_get(self->defaults->fields, *name);
        if (fields
            && calls_record_call(*args, slice_set_has(self->defaults->functions, *name), call_is_local,
                                 &(struct local_test){self, *name})) {
            struct slice_option key = {};
            if (command.some) {
                const struct slice *generated =
                    syntax_span_slice_map_get(self->defaults->generated_keys, command.value);
                if (generated)
                    key = (struct slice_option){true, *generated};
            }
            calls_fill(args, span, *fields, key);
        }
        return true;
    }
    if (self->dials) {
        if (!rewriter_exprs(self, args, error))
            return false;
        dials_words_arguments(self->dials, *name, args, span);
        return true;
    }
    struct slice_option array = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, TEXT("Array"));
    if (slice_equal(*name, ARRAY_FROM_LENGTH) && array.some) {
        *error = (struct syntax_error){
            TEXT("syntax-method-call"),
            TEXT("A declaration shadows `Array`. Rename it to use `Array.from(text).length`."),
            span,
        };
        return false;
    }
    if (self->seen)
        slice_set_add(&self->seen->called, *name);
    // Resolve an empty call before replacing a shape alias with its
    // program-wide name. A local handler keeps its own spelling.
    struct slice_option target = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, *name);
    if (target.some && slice_set_has(*self->scope->shapes, target.value)
        && !calls_record_call(*args, false, call_is_local, &(struct local_test){self, *name}))
        return true;
    bool declared = target.some;
    bool roster = self->scope->roster && self->scope->roster(*name);
    // `pending` and `failed` are read before any `fn`, and `t`
    // before any but an action or prop of its name.
    bool routing =
        slice_is(*name, "path") && (!target.some || slice_set_has(*self->scope->shapes, target.value));
    // `t` is the strings intrinsic unless a `fn t` is in the
    // program (this file's, renamed with it) or an action, prop or
    // inject of the name is the innermost binding.
    bool intrinsic = routing || slice_is(*name, "formatId") || slice_list_has(STATUS_CALLS, *name)
                     || (slice_is(*name, "t") && !declared && !rewriter_callable(self, TEXT("t")));
    if (!intrinsic && (declared || !(rewriter_local(self, *name) || roster))) {
        if (!syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, name, span, error))
            return false;
    }
    return rewriter_exprs(self, args, error);
}

// calls.rs:152-173
void calls_fill(struct expr_list *args, struct syntax_span span, struct slice_field_default_pair_list fields,
                struct slice_option generated_key) {
    // An add supplies its own key. An explicitly written key still reaches the type checker.
    struct slice_set present = {};
    if (generated_key.some)
        slice_set_add(&present, generated_key.value);
    EACH (arg, *args) {
        if (arg->kind != EXPR_NAMED_ARG)
            return;
        slice_set_add(&present, arg->named_arg.name);
    }
    EACH (field, fields)
        if (!slice_set_has(present, field->first))
            PUSH(args, ((struct expr){EXPR_NAMED_ARG,
                                      .named_arg = {field->first,
                                                    BOX(field_default_expression(&field->second)), span}}));
}
