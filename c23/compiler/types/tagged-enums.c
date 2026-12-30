// contract/types/src/tagged_enums.rs
#include "types.h"

static bool tagged_enums_check_cycles(const struct ast_file *file, const struct types_shapes *shapes,
                                      struct type_error *error);

// The enum named `name`, the last one declared with it.
static const struct ast_enum_decl *tagged_enums_enum_named(const struct ast_file *file, struct slice name) {
    const struct ast_enum_decl *found = nullptr;
    EACH (decl, file->enums)
        if (slice_equal(decl->name, name))
            found = decl;
    return found;
}

// The shape named `name`, the last one declared with it.
static const struct ast_shape_decl *tagged_enums_shape_named(const struct ast_file *file, struct slice name) {
    const struct ast_shape_decl *found = nullptr;
    EACH (decl, file->shapes)
        if (slice_equal(decl->name, name))
            found = decl;
    return found;
}

// tagged_enums.rs:11-44
// Records one declared name; a second declaration of it is refused.
static bool tagged_enums_declare_name(struct slice_syntax_span_map *declared, struct slice name,
                                      struct syntax_span span, struct type_error *error) {
    bool fresh;
    struct syntax_span *slot = slice_syntax_span_map_entry(declared, name, &fresh);
    if (fresh) {
        *slot = span;
        return true;
    }
    struct syntax_span other = *slot;
    *slot = span;
    bool other_first = syntax_span_compare(other, span) <= 0;
    struct syntax_span first = other_first ? other : span, second = other_first ? span : other;
    return sink_err(
        TEXT("type-duplicate-enum"),
        format("`{}` is declared twice, first at {}: types and enums share one set of names; rename one",
               name, syntax_span_text(first)),
        second, error);
}

// tagged_enums.rs:11-44
bool tagged_enums_register_names(const struct ast_file *file, struct types_shapes *shapes,
                                 struct type_error *error) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    struct slice_syntax_span_map declared = {};
    if (vnext)
        EACH (vocab, vnext->enum_vocabs)
            slice_syntax_span_map_put(&declared, vocab->key, vocab->value.span);
    if (!declared.count && !file->enums.count)
        return true;
    EACH (decl, file->shapes)
        TRY(tagged_enums_declare_name(&declared, decl->name, decl->span, error));
    EACH (decl, file->enums)
        TRY(tagged_enums_declare_name(&declared, decl->name, decl->span, error));
    EACH (decl, file->enums) {
        if (slice_slice_types_ty_pair_list_map_has(shapes->map, decl->name))
            return sink_err(
                TEXT("type-duplicate-enum"),
                format("`{}` is a shape the compiler declares; name the enum another way", decl->name),
                decl->span, error);
        slice_slice_slice_types_ty_pair_list_pair_list_map_put(
            &shapes->tagged_enums, decl->name, (struct slice_slice_types_ty_pair_list_pair_list){});
    }
    return true;
}

// tagged_enums.rs:47-63
bool tagged_enums_declare(const struct ast_file *file, struct types_shapes *shapes,
                          struct type_error *error) {
    TRY(tagged_enums_check_cycles(file, shapes, error));
    EACH (decl, file->enums) {
        struct slice_slice_types_ty_pair_list_pair_list variants = {};
        EACH (variant, decl->variants) {
            struct slice_types_ty_pair_list fields = {};
            EACH (field, variant->fields) {
                struct slice holder = format("field `{}` of `{}.{}`", field->name, decl->name, variant->name);
                struct types_ty ty = {};
                TRY(types_shapes_resolve_value(shapes, &field->ty, holder, &ty, error));
                PUSH(&fields, {field->name, ty});
            }
            PUSH(&variants, {variant->name, fields});
        }
        slice_slice_slice_types_ty_pair_list_pair_list_map_put(&shapes->tagged_enums, decl->name, variants);
    }
    return true;
}

// Walks the fields of the declaration `name` as the order of the Rust loop meets them; see
// tagged_enums_follow.
static bool tagged_enums_visit(const struct ast_file *file, const struct types_shapes *shapes,
                               struct slice_size_map *state, struct slice_list *path, struct slice name,
                               struct type_error *error);

// A field's named type, once its lists and options are peeled, leads to the next declaration to walk.
static bool tagged_enums_follow(const struct ast_file *file, const struct types_shapes *shapes,
                                struct slice_size_map *state, struct slice_list *path,
                                const struct ast_field *field, struct type_error *error) {
    const struct type_expr *leaf = &field->ty;
    for (;;) {
        if (leaf->kind == TYPE_EXPR_OPTION)
            leaf = leaf->option.item;
        else if (leaf->kind == TYPE_EXPR_LIST)
            leaf = leaf->list.item;
        else if (leaf->kind == TYPE_EXPR_BOUNDED_LIST)
            leaf = leaf->bounded_list.item;
        else
            break;
    }
    struct slice next;
    if (leaf->kind == TYPE_EXPR_NAMED)
        next = leaf->named.name;
    else if (leaf->kind == TYPE_EXPR_ACTION && !leaf->action.params.some)
        next = TEXT("action");
    else
        return true;
    // Primitive names may also be declared. Follow only actual record or enum references.
    if (!tagged_enums_enum_named(file, next) && !tagged_enums_shape_named(file, next))
        return true;
    struct types_ty resolved = {};
    struct type_error ignored = {};
    if (!types_shapes_resolve_unbounded(shapes, leaf, &resolved, &ignored))
        return true;
    if (resolved.kind != TYPES_TY_RECORD && resolved.kind != TYPES_TY_TAGGED_ENUM)
        return true;
    size_t *mark = slice_size_map_get(*state, next);
    if (!mark) {
        slice_size_map_put(state, next, 1);
        PUSH(path, next);
        TRY(tagged_enums_visit(file, shapes, state, path, next, error));
        (void)POP(path);
        slice_size_map_put(state, next, 2);
        return true;
    }
    if (*mark != 1)
        return true;
    uint32_t start = 0;
    while (!slice_equal(path->at[start], next))
        start++;
    struct slice_list cycle = {};
    EXTEND(&cycle, SUBLIST(*path, start, path->count));
    PUSH(&cycle, next);
    return sink_err(TEXT("type-enum-recursive"),
                    format("field `{}` makes a recursive type cycle ({}); plan values are finite trees",
                           field->name, slice_join(cycle, TEXT(" -> "))),
                    field->span, error);
}

static bool tagged_enums_visit(const struct ast_file *file, const struct types_shapes *shapes,
                               struct slice_size_map *state, struct slice_list *path, struct slice name,
                               struct type_error *error) {
    const struct ast_enum_decl *decl = tagged_enums_enum_named(file, name);
    if (decl) {
        EACH (variant, decl->variants)
            EACH (field, variant->fields)
                TRY(tagged_enums_follow(file, shapes, state, path, field, error));
        return true;
    }
    const struct ast_shape_decl *shape = tagged_enums_shape_named(file, name);
    EACH (field, shape->fields)
        TRY(tagged_enums_follow(file, shapes, state, path, field, error));
    return true;
}

// tagged_enums.rs:66-138
// Reject recursive cycles through shapes and tagged enums.
static bool tagged_enums_check_cycles(const struct ast_file *file, const struct types_shapes *shapes,
                                      struct type_error *error) {
    // Shape-only cycles have already been checked by check_shape_cycles.
    if (!file->enums.count)
        return true;
    // Registration rejects duplicate names across both kinds of declaration.
    struct slice_size_map state = {};
    struct slice_list path = {};
    EACH (decl, file->enums) {
        if (slice_size_map_has(state, decl->name))
            continue;
        slice_size_map_put(&state, decl->name, 1);
        PUSH(&path, decl->name);
        TRY(tagged_enums_visit(file, shapes, &state, &path, decl->name, error));
        (void)POP(&path);
        slice_size_map_put(&state, decl->name, 2);
    }
    return true;
}

// tagged_enums.rs:141-203
bool tagged_enums_infer_variant(struct slice enum_name, struct slice variant, struct expr_list args,
                                struct syntax_span span, const struct types_scope *scope,
                                const struct types_shapes *shapes, struct types_ty *out,
                                struct type_error *error) {
    struct slice_slice_types_ty_pair_list_pair_list *variants =
        slice_slice_slice_types_ty_pair_list_pair_list_map_get(shapes->tagged_enums, enum_name);
    if (!variants)
        return sink_err(TEXT("type-unknown-enum"), format("unknown enum `{}`", enum_name), span, error);
    struct slice_types_ty_pair_list fields = {};
    bool found = false;
    EACH (candidate, *variants) {
        if (slice_equal(candidate->first, variant)) {
            fields = candidate->second;
            found = true;
            break;
        }
    }
    if (!found) {
        struct slice_list choices = {};
        EACH (candidate, *variants)
            PUSH(&choices, format("`{}`", candidate->first));
        return sink_err(TEXT("type-unknown-variant"),
                        format("`{}` has no variant `{}`; declared variants: {}", enum_name, variant,
                               slice_join(choices, TEXT(", "))),
                        span, error);
    }
    if (args.count != fields.count) {
        struct slice_list sig = {};
        EACH (field, fields)
            PUSH(&sig, format("{}: {}", field->first, types_ty_text(&field->second)));
        struct slice form = fields.count
                                ? format("`{}.{}({})`", enum_name, variant, slice_join(sig, TEXT(", ")))
                                : format("`{}.{}`", enum_name, variant);
        return sink_err(TEXT("type-arity"),
                        format("`{}.{}` takes {} argument(s), given {}; expected {}", enum_name, variant,
                               fields.count, args.count, form),
                        span, error);
    }
    for (uint32_t i = 0; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        const struct slice_types_ty_pair *field = &fields.at[i];
        struct types_ty have = {};
        TRY(inference_infer(arg, scope, shapes, &have, error));
        if (!enums_accepts_expr(&field->second, arg, &have, scope, shapes))
            return sink_err(TEXT("type-argument"),
                            format("field `{}` of `{}.{}` expects `{}`, given `{}`{}", field->first,
                                   enum_name, variant, types_ty_text(&field->second), types_ty_text(&have),
                                   ids_mismatch_hint(&field->second, &have)),
                            expr_span(arg), error);
    }
    *out = (struct types_ty){.kind = TYPES_TY_TAGGED_ENUM, .tagged_enum = enum_name};
    return true;
}

// tagged_enums.rs:209-220
struct slice_types_ty_pair_list_option types_shapes_enum_record_fields(const struct types_shapes *self,
                                                                       struct slice enum_name) {
    struct slice_slice_types_ty_pair_list_pair_list *variants =
        slice_slice_slice_types_ty_pair_list_pair_list_map_get(self->tagged_enums, enum_name);
    if (!variants)
        return (struct slice_types_ty_pair_list_option){};
    struct slice_list tags = {};
    EACH (variant, *variants)
        PUSH(&tags, variant->first);
    struct types_ty tag_type = {.kind = TYPES_TY_ENUM, .enum_ = tags};
    struct slice_types_ty_pair_list out = {};
    PUSH(&out, {TEXT("$"), tag_type});
    EACH (variant, *variants)
        EACH (field, variant->second)
            PUSH(&out, {format("{}__{}", variant->first, field->first), types_ty_clone(&field->second)});
    return (struct slice_types_ty_pair_list_option){true, out};
}

// tagged_enums.rs:224-234
struct size_option types_shapes_enum_variant_offset(const struct types_shapes *self, struct slice enum_name,
                                                    struct slice variant) {
    struct slice_slice_types_ty_pair_list_pair_list *variants =
        slice_slice_slice_types_ty_pair_list_pair_list_map_get(self->tagged_enums, enum_name);
    if (!variants)
        return (struct size_option){};
    size_t offset = 1;
    EACH (entry, *variants) {
        if (slice_equal(entry->first, variant))
            return (struct size_option){true, offset};
        offset += entry->second.count;
    }
    return (struct size_option){};
}
