// contract/types/src/collections.rs
#include "types.h"

static bool collections_check_windows(const struct collections *self, const struct ast_file *file,
                                      struct type_error *error);

// Whether a field type is a string, number or bool.
static bool flat_ty(const struct types_ty *ty) {
    return ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_BOOL;
}

// Whether a field is a string or a number.
static bool string_or_number(struct size_types_ty_ref_pair_option found) {
    return found.some
           && (found.value.second->kind == TYPES_TY_STRING || found.value.second->kind == TYPES_TY_NUMBER);
}

// The value of the attribute `name`, the first of that name, or null.
static const struct expr *attribute_value(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs) {
        if (slice_equal(attr->name, name))
            return &attr->value;
    }
    return nullptr;
}

// collections.rs:23-27
const struct collection_decl *collections_collection(const struct collections *self, struct slice name,
                                                     struct syntax_span span) {
    EACH (decl, self->declarations) {
        if (decl->span.source_id == span.source_id && slice_equal(decl->name, name))
            return decl;
    }
    return nullptr;
}

// collections.rs:29-36
struct status_ref_option collections_status(const struct collections *self, struct slice name,
                                            struct syntax_span span) {
    const struct collection_decl *decl = collections_collection(self, name, span);
    if (decl)
        return (struct status_ref_option){true, {.kind = STATUS_REF_COLLECTION, .collection = decl->span}};
    struct syntax_span_option site = collections_result(self, name, span);
    if (site.some && site.value.source_id == span.source_id)
        return (struct status_ref_option){true, {.kind = STATUS_REF_WRITE, .write = site.value}};
    return (struct status_ref_option){};
}

// collections.rs:38-44
struct syntax_span_option collections_result(const struct collections *self, struct slice name,
                                             struct syntax_span span) {
    // The last owner that starts in this file at or before the span's line.
    const struct syntax_span *owner = nullptr;
    EACH (entry, self->owners) {
        if (entry->key.first == span.source_id && entry->key.second <= span.line)
            owner = &entry->value;
    }
    if (!owner)
        return (struct syntax_span_option){};
    const struct slice_syntax_span_map *results =
        syntax_span_slice_syntax_span_map_map_get(self->results, *owner);
    if (!results)
        return (struct syntax_span_option){};
    const struct syntax_span *site = slice_syntax_span_map_get(*results, name);
    if (!site)
        return (struct syntax_span_option){};
    return (struct syntax_span_option){true, *site};
}

// collections.rs:46-52
bool collections_foreign_result(const struct collections *self, struct slice component, struct slice name,
                                struct syntax_span span) {
    const struct syntax_span *owner = slice_syntax_span_map_get(self->component_spans, component);
    if (!owner)
        return false;
    const struct slice_syntax_span_map *results =
        syntax_span_slice_syntax_span_map_map_get(self->results, *owner);
    if (!results)
        return false;
    const struct syntax_span *site = slice_syntax_span_map_get(*results, name);
    return site && site->source_id != span.source_id;
}

// collections.rs:57-67
bool types_shapes_named_origin_add(const struct types_shapes *self, struct syntax_span site) {
    const struct collections *collections = self->collections;
    if (!collections)
        return false;
    const struct collection_write *write = syntax_span_collection_write_map_get(collections->writes, site);
    if (!write || write->op != COLLECTION_OP_ADD || !write->result.some)
        return false;
    const struct collection_decl *decl =
        collections_collection(collections, write->target, write->target_span);
    return decl && !decl->served.some;
}

// collections.rs:71-85
struct syntax_span_option types_shapes_write_id_site(const struct types_shapes *self,
                                                     const struct expr *expr) {
    if (expr->kind != EXPR_MEMBER)
        return (struct syntax_span_option){};
    const struct expr *obj = expr->member.base;
    if (obj->kind != EXPR_IDENT)
        return (struct syntax_span_option){};
    if (!slice_is(expr->member.field, "id") || !self->collections)
        return (struct syntax_span_option){};
    struct status_ref_option status = collections_status(self->collections, obj->ident.name, obj->ident.span);
    if (status.some && status.value.kind == STATUS_REF_WRITE)
        return (struct syntax_span_option){true, status.value.write};
    return (struct syntax_span_option){};
}

// collections.rs:89-110
struct type_error_syntax_span_pair_option collections_collection_count_error(
    struct collection_decl_ref_list declarations) {
    if (declarations.count < 2)
        return (struct type_error_syntax_span_pair_option){};
    const struct collection_decl *first = declarations.at[0];
    const struct collection_decl *second = declarations.at[1];
    // A served collection is its app's one collection in this slice.
    struct slice id = first->served.some || second->served.some ? TEXT("lower-collection-source")
                                                                : TEXT("type-collection-count");
    struct type_error error =
        type_error_new(id,
                       format("the first collection is `{}` at {}; keep it and remove `{}`", first->name,
                              syntax_span_text(first->span), second->name),
                       second->span);
    return (struct type_error_syntax_span_pair_option){true, {error, first->span}};
}

// collections.rs:115-150
struct type_error_list collections_unheld_fields(const struct ast_file *file,
                                                 const struct types_shapes *shapes) {
    struct type_error_list refused = {};
    struct collection_decl_list decls = ast_file_collections(file);
    EACH (decl, decls) {
        const struct ast_shape_decl *shape = nullptr;
        EACH (candidate, file->shapes) {
            if (slice_equal(candidate->name, decl->shape)) {
                shape = candidate;
                break;
            }
        }
        if (!shape)
            continue;
        EACH (field, shape->fields) {
            struct size_types_ty_ref_pair_option found = types_shapes_field(shapes, shape->name, field->name);
            if (!found.some)
                continue;
            const struct types_ty *ty = found.value.second;
            if (decl->served.some) {
                // A served row is flat: a string, number or bool, or an option of one.
                if (flat_ty(ty) || (ty->kind == TYPES_TY_OPTION && flat_ty(ty->option)))
                    continue;
                PUSH(&refused,
                     type_error_new(
                         TEXT("lower-collection-shape"),
                         format("field `{}` of shape `{}` is `{}`, which served collection `{}` (at {}) "
                                "cannot hold: a served row holds a string, number or bool, or an option of "
                                "one, in each field; an enum, an id, a nested record or a list is later work",
                                field->name, shape->name, types_ty_text(ty), decl->name,
                                syntax_span_text(decl->span)),
                         field->span));
                continue;
            }
            if (ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_BOOL
                || ty->kind == TYPES_TY_ENUM || ty->kind == TYPES_TY_ID)
                continue;
            PUSH(&refused, type_error_new(TEXT("type-collection-field"),
                                          format("field `{}` of shape `{}` is `{}`, which collection `{}` "
                                                 "(at {}) cannot hold: an origin's row holds a string, "
                                                 "number or bool in each field, so make `{}` one of these",
                                                 field->name, shape->name, types_ty_text(ty), decl->name,
                                                 syntax_span_text(decl->span), field->name),
                                          field->span));
        }
    }
    return refused;
}

// Records that `member` is authored by the component at `at`, when it sits in another file.
static void add_member_owner(struct collections *checked, struct syntax_span member, struct syntax_span at) {
    if (member.source_id != at.source_id)
        u32_u32_pair_syntax_span_map_put(&checked->owners,
                                         (struct u32_u32_pair){member.source_id, member.line}, at);
}

// collections.rs:152-304
bool collections_declare(const struct ast_file *file, const struct types_shapes *shapes,
                         struct collections **out, struct type_error *error) {
    struct syntax_span_collection_write_ref_pair_list writes = name_spans_collection_writes(&file->names);
    struct collection_decl_list decls = ast_file_collections(file);
    if (!decls.count && !writes.count) {
        *out = nullptr;
        return true;
    }
    struct collection_decl_ref_list refs = {};
    EACH (decl, decls)
        PUSH(&refs, decl);
    struct type_error_syntax_span_pair_option count_error = collections_collection_count_error(refs);
    if (count_error.some) {
        *error = count_error.value.first;
        return false;
    }
    struct collections *checked = NEW(struct collections);
    checked->declarations = collection_decl_list_clone(decls);
    EACH (site, name_spans_collection_reads(&file->names))
        syntax_span_set_add(&checked->reads, *site);
    checked->names = syntax_span_syntax_span_map_clone(file->names.names);
    EACH (decl, checked->declarations) {
        if (!slice_set_has(shapes->declared, decl->shape)) {
            struct slice_list fields = {};
            PUSH(&fields, decl->key);
            if (decl->second_key.some)
                PUSH(&fields, decl->second_key.value.first);
            if (decl->order.length && !slice_list_has(fields, decl->order))
                PUSH(&fields, decl->order);
            struct slice joined = slice_join(fields, TEXT(": string, "));
            struct slice shape = types_shapes_local_name(shapes, decl->shape, decl->shape_span);
            // A built-in type, an enum or a compiler's shape can already have the name.
            struct slice not_ = {}, name = shape, write = {};
            if (!types_shapes_is_free(shapes, shape)) {
                name = types_shapes_free_name(shapes, TEXT("Row"));
                write = format(", write `{}` for `{}`,", name, shape);
                not_ = format(", not `{}`", shape);
            }
            return sink_err(
                TEXT("type-collection-shape"),
                format("`{}` needs a declared row shape{}; declare `type {} = {{ {}: string }}`{} and "
                       "add the row's other fields",
                       decl->name, not_, name, joined, write),
                decl->shape_span, error);
        }
        const struct slice_types_ty_pair_list *row =
            slice_slice_types_ty_pair_list_map_get(shapes->map, decl->shape);
        size_t width = row ? row->count : 0;
        if (width > ROW_FIELDS)
            return sink_err(TEXT("type-collection-width"),
                            format("shape `{}` has {} fields; a row of `{}` holds at most {}, the fields one "
                                   "instruction addresses: move the rest into another shape",
                                   decl->shape, width, decl->name, ROW_FIELDS),
                            decl->shape_span, error);
        if (decl->served.some) {
            // A served key is a string or a number, never optional.
            struct slice_syntax_span_pair keys[2] = {{decl->key, decl->key_span}};
            size_t count = 1;
            if (decl->second_key.some)
                keys[count++] = decl->second_key.value;
            for (size_t i = 0; i < count; i++) {
                if (!string_or_number(types_shapes_field(shapes, decl->shape, keys[i].first)))
                    return sink_err(
                        TEXT("lower-collection-key"),
                        format("give shape `{}` the key field `{}: string` or `{}: number`, not optional",
                               decl->shape, keys[i].first, keys[i].first),
                        keys[i].second, error);
            }
        } else {
            struct size_types_ty_ref_pair_option found = types_shapes_field(shapes, decl->shape, decl->key);
            if (!found.some || found.value.second->kind != TYPES_TY_STRING)
                return sink_err(TEXT("type-collection-key"),
                                format("give shape `{}` the key field `{}: string`", decl->shape, decl->key),
                                decl->key_span, error);
        }
        if (!decl->served.some && !slice_equal(decl->order, decl->key)
            && !string_or_number(types_shapes_field(shapes, decl->shape, decl->order)))
            return sink_err(
                TEXT("type-collection-order-field"),
                format("order `{}` by one declared string or number field of `{}`; declare `{}` as a "
                       "required string or number, or use `order ({})`",
                       decl->name, decl->shape, decl->order, decl->key),
                decl->order_span, error);
    }
    if (checked->reads.count && !collections_check_windows(checked, file, error))
        return false;
    struct syntax_span_syntax_span_map actions = {};
    EACH (component, file->components) {
        struct syntax_span at = component->span;
        u32_u32_pair_syntax_span_map_put(&checked->owners, (struct u32_u32_pair){at.source_id, at.line}, at);
        slice_syntax_span_map_put(&checked->component_spans, component->name, at);
        // A members file has one block. Its first member starts this
        // component's scope there, even when it precedes the first action.
        EACH (member, members_declared(component))
            add_member_owner(checked, member->third, at);
        EACH (task, component->tasks)
            add_member_owner(checked, task->span, at);
        EACH (sequence, component->sequences)
            add_member_owner(checked, sequence->span, at);
        EACH (action, component->actions)
            syntax_span_syntax_span_map_put(&actions, action->span, at);
    }
    EACH (write, writes) {
        const struct syntax_span *owner = syntax_span_syntax_span_map_get(actions, write->second->action);
        if (!owner)
            continue;
        if (write->second->result.some) {
            struct slice name = write->second->result.value.first;
            struct syntax_span at = write->second->result.value.second;
            struct slice_syntax_span_map *results =
                syntax_span_slice_syntax_span_map_map_entry(&checked->results, *owner, nullptr);
            const struct syntax_span *first = slice_syntax_span_map_get(*results, name);
            if (first)
                return sink_err(TEXT("type-write-result-name"),
                                format("`{}` already names a write at {}; choose a distinct result name",
                                       name, syntax_span_text(*first)),
                                at, error);
            slice_syntax_span_map_put(results, name, write->first);
        }
        syntax_span_collection_write_map_put(&checked->writes, write->first, *write->second);
    }
    if (checked->results.count) {
        EACH (component, file->components) {
            // Lifted actions inherit a larger scope. Check their result names
            // against the declarations of the authored component.
            const struct slice_syntax_span_map *results =
                syntax_span_slice_syntax_span_map_map_get(checked->results, component->span);
            if (results) {
                EACH (declared, members_declared(component)) {
                    const struct syntax_span *site = slice_syntax_span_map_get(*results, declared->first);
                    if (site) {
                        const struct collection_write *write =
                            syntax_span_collection_write_map_get(checked->writes, *site);
                        return collections_result_name_error(declared->first, write->result.value.second,
                                                             error);
                    }
                }
            }
            if (!collections_check_bindings(checked, component, error))
                return false;
        }
    }
    *out = checked;
    return true;
}

// collections.rs:306-312
bool collections_result_name_error(struct slice name, struct syntax_span span, struct type_error *error) {
    return sink_err(TEXT("type-write-result-name"),
                    format("`{}` is already visible here; choose a distinct write result name", name), span,
                    error);
}

// collections.rs:314-318
struct type_error collections_window_error(struct slice name, struct syntax_span span) {
    return type_error_new(
        TEXT("type-collection-window"),
        format("read `{}` in one windowed list: put `for row in {}` directly under `list "
               "virtualized=true` with literal `height` and `estimated-item-height`, and omit `key=`",
               name, name),
        span);
}

// collections.rs:321-358
static bool collections_check_windows(const struct collections *self, const struct ast_file *file,
                                      struct type_error *error) {
    struct syntax_span_set direct = {};
    struct syntax_span_set used = {};
    EACH (component, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(component->view);
        EACH (entry, nodes) {
            const struct ast_node *node = *entry;
            if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "list")) {
                const struct expr *virtualized = attribute_value(node->element.attrs, TEXT("virtualized"));
                const struct expr *height = attribute_value(node->element.attrs, TEXT("height"));
                const struct expr *estimated =
                    attribute_value(node->element.attrs, TEXT("estimated-item-height"));
                if (virtualized && virtualized->kind == EXPR_BOOL && virtualized->bool_.value && height
                    && height->kind == EXPR_NUMBER && estimated && estimated->kind == EXPR_NUMBER) {
                    EACH (child, node->element.children)
                        syntax_span_set_add(&direct, ast_node_span(child));
                }
            }
            if (node->kind == AST_NODE_EACH && node->each.list.kind == EXPR_IDENT) {
                struct slice name = node->each.list.ident.name;
                struct syntax_span at = node->each.list.ident.span;
                if (syntax_span_set_has(self->reads, at)) {
                    const struct collection_decl *decl = collections_collection(self, name, at);
                    if (!decl) {
                        *error = collections_window_error(name, at);
                        return false;
                    }
                    if (!syntax_span_set_has(direct, node->each.span)
                        || !syntax_span_set_add(&used, decl->span)) {
                        *error = collections_window_error(name, at);
                        return false;
                    }
                }
            }
        }
    }
    return true;
}
