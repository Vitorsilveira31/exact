// contract/types/src/injects.rs
#include "types.h"

// Mixes one word into a running hash. The provider signatures only need to tell apart the provider
// stacks that differ, so a 64-bit mixer stands in for the hasher of the Rust code.
static uint64_t hash_word(uint64_t hash, uint64_t word) {
    uint64_t x = (hash ^ word) + 0x9e3779b97f4a7c15u;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9u;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebu;
    return x ^ (x >> 31);
}

static uint64_t hash_span(uint64_t hash, struct syntax_span span) {
    hash = hash_word(hash, span.line);
    hash = hash_word(hash, span.col);
    hash = hash_word(hash, span.end_col);
    hash = hash_word(hash, span.source_id);
    hash = hash_word(hash, span.expression.some);
    if (span.expression.some)
        hash = hash_word(hash, span.expression.value);
    return hash;
}

// Hashes a type by its structure. Two types that print alike, such as a record and a tagged enum of one
// name, must still differ.
static uint64_t hash_ty(uint64_t hash, const struct types_ty *ty) {
    hash = hash_word(hash, ty->kind);
    switch (ty->kind) {
    case TYPES_TY_ENUM:
        hash = hash_word(hash, ty->enum_.count);
        EACH (value, ty->enum_)
            hash = hash_word(hash, slice_hash(*value));
        return hash;
    case TYPES_TY_ID:
        hash = hash_word(hash, slice_hash(ty->id.entity));
        return hash_word(hash, ty->id.carrier);
    case TYPES_TY_TAGGED_ENUM:
        return hash_word(hash, slice_hash(ty->tagged_enum));
    case TYPES_TY_OPTION:
        return hash_ty(hash, ty->option);
    case TYPES_TY_LIST:
        return hash_ty(hash, ty->list);
    case TYPES_TY_BOUNDED_LIST:
        hash = hash_ty(hash, ty->bounded_list.item);
        return hash_word(hash, ty->bounded_list.maximum);
    case TYPES_TY_RECORD:
        return hash_word(hash, slice_hash(ty->record));
    case TYPES_TY_ACTION:
        hash = hash_word(hash, ty->action.some);
        if (!ty->action.some)
            return hash;
        hash = hash_word(hash, ty->action.value.count);
        EACH (param, ty->action.value)
            hash = hash_ty(hash, param);
        return hash;
    default:
        return hash;
    }
}

// injects.rs:39-50
struct provide_env provide_env_from_vec(struct injects_provider_list items) {
    struct provide_env env = {};
    EACH (p, items)
        provide_env_push(&env, *p);
    return env;
}

// injects.rs:52-54
struct injects_provider_list provide_env_snapshot(const struct provide_env *self) {
    return injects_provider_list_clone(self->stack);
}

// injects.rs:56-58
size_t provide_env_len(const struct provide_env *self) {
    return self->stack.count;
}

// injects.rs:60-75
void provide_env_push(struct provide_env *self, struct injects_provider p) {
    size_t idx = self->stack.count;
    uint64_t hash = hash_word(0, self->sig);
    hash = hash_word(hash, slice_hash(p.binding->name));
    hash = hash_word(hash, p.computed_action);
    hash = hash_span(hash, p.binding->span);
    hash = hash_word(hash, p.ty_hash);
    PUSH(&self->sig_stack, self->sig);
    self->sig = hash;
    struct size_list *indices = slice_size_list_map_entry(&self->by_name, p.binding->name, nullptr);
    PUSH(indices, idx);
    PUSH(&self->stack, p);
}

// injects.rs:77-88
void provide_env_truncate(struct provide_env *self, size_t len) {
    while (self->stack.count > len) {
        struct injects_provider p = *POP(&self->stack);
        uint64_t *sig = POP(&self->sig_stack);
        self->sig = sig ? *sig : 0;
        struct size_list *indices = slice_size_list_map_get(self->by_name, p.binding->name);
        if (indices) {
            POP(indices);
            if (!indices->count)
                slice_size_list_map_remove(&self->by_name, p.binding->name, nullptr);
        }
    }
}

// injects.rs:90-93
const struct injects_provider *provide_env_get(const struct provide_env *self, struct slice name) {
    const struct size_list *indices = slice_size_list_map_get(self->by_name, name);
    if (!indices || !indices->count)
        return nullptr;
    return &self->stack.at[indices->at[indices->count - 1]];
}

// injects.rs:97-112
struct inject_cache inject_cache_new(const struct ast_file *file, struct slice_set unexpanded) {
    struct slice_size_map component_index = {};
    for (size_t idx = 0; idx < file->components.count; idx++) {
        struct slice name = file->components.at[idx].name;
        if (!slice_size_map_has(component_index, name))
            slice_size_map_put(&component_index, name, idx);
    }
    struct inject_cache cache = {.component_index = component_index, .unexpanded = unexpanded};
    if (unexpanded.count)
        cache.drawing = ast_file_child_renderers(file);
    return cache;
}

// injects.rs:114-121
struct types_scope inject_cache_scope(struct inject_cache *self, size_t target, const struct types *types,
                                      const struct ast_file *file) {
    bool fresh;
    struct types_scope *scope = size_types_scope_map_entry(&self->scopes, target, &fresh);
    if (fresh)
        *scope = types_component_scope(types, &file->components.at[target], &types->components.at[target]);
    return types_scope_clone(scope);
}

// injects.rs:133-148
bool injects_provider_new(const struct ast_binding *binding, const struct types_scope *scope,
                          const struct types *types, const struct ast_file *file,
                          struct injects_provider *out, struct type_error *error) {
    struct types_ty ty;
    TRY(inference_infer(&binding->expr, scope, &types->shapes, &ty, error));
    *out = (struct injects_provider){
        .binding = binding,
        .ty = ty,
        .ty_hash = hash_ty(0, &ty),
        .computed_action = uses_computed_action(&binding->expr, scope, types, file),
    };
    return true;
}

// injects.rs:163-184
bool injects_check_injects(struct ast_node_list nodes, struct ast_binding_list provides,
                           const struct types_scope *scope, const struct types *types,
                           const struct ast_file *file, struct slice_set unexpanded,
                           struct type_error *error) {
    // The root alone with no `provide` has nothing to check, and skipping the walk keeps small stacks shallow.
    if (file->components.count <= 1 && provides.count == 0)
        return true;
    struct injects_provider_list provided = {};
    EACH (b, provides) {
        struct injects_provider p;
        TRY(injects_provider_new(b, scope, types, file, &p, error));
        PUSH(&provided, p);
    }
    struct provide_env env = provide_env_from_vec(provided);
    struct inject_cache cache = inject_cache_new(file, unexpanded);
    return injects_check_inject_nodes(nodes, scope, types, file, &env, nullptr, 0, 0, &cache, error);
}

// injects.rs:187-363
bool injects_check_inject_nodes(struct ast_node_list nodes, const struct types_scope *scope,
                                const struct types *types, const struct ast_file *file,
                                struct provide_env *provides, const struct injects_fill *fill, uint32_t depth,
                                size_t site_depth, struct inject_cache *cache, struct type_error *error) {
    EACH (node, nodes) {
        bool is_site = node->kind != AST_NODE_USE && node->kind != AST_NODE_CHILDREN;
        if (is_site && site_depth >= 256)
            return sink_err(TEXT("syntax-inline-depth"), TEXT("inlined views nest more than 256 sites deep"),
                            ast_node_span(node), error);
        size_t next_site_depth = site_depth + is_site;
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            TRY(injects_check_inject_nodes(node->element.children, scope, types, file, provides, fill, depth,
                                           next_site_depth, cache, error));
            break;
        case AST_NODE_USE:
            TRY(injects_check_inject_use(node->use.name, node->use.children, node->use.span, scope, types,
                                         file, provides, fill, depth, next_site_depth, cache, error));
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_SLOT:
            if (fill) {
                struct slice_option name =
                    node->kind == AST_NODE_SLOT ? node->slot.name : (struct slice_option){};
                TRY(injects_check_inject_fill(fill, name, types, file, depth, next_site_depth, cache, error));
            }
            break;
        case AST_NODE_WHEN:
            TRY(injects_check_inject_nodes(node->when.then, scope, types, file, provides, fill, depth,
                                           next_site_depth, cache, error));
            TRY(injects_check_inject_nodes(node->when.otherwise, scope, types, file, provides, fill, depth,
                                           next_site_depth, cache, error));
            break;
        case AST_NODE_EACH:
            TRY(injects_check_inject_each(node->each.var, node->each.index, &node->each.list, node->each.body,
                                          scope, types, file, provides, fill, depth, next_site_depth, cache,
                                          error));
            break;
        case AST_NODE_MATCH:
            TRY(injects_check_inject_match(&node->match.subject, &node->match.some, node->match.none, scope,
                                           types, file, provides, fill, depth, next_site_depth, cache,
                                           error));
            break;
        case AST_NODE_MATCH_ARMS:
            TRY(injects_check_inject_match_arms(&node->match_arms.subject, node->match_arms.outcome,
                                                node->match_arms.arms, scope, types, file, provides, fill,
                                                depth, next_site_depth, cache, error));
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
            break;
        case AST_NODE_LET:
            TRY(injects_check_inject_let(node->let.name, &node->let.value, node->let.body, scope, types, file,
                                         provides, fill, depth, next_site_depth, cache, error));
            break;
        case AST_NODE_WITH_STYLE:
            TRY(injects_check_inject_nodes(node->with_style.body, scope, types, file, provides, fill, depth,
                                           next_site_depth, cache, error));
            break;
        case AST_NODE_SECTION:
            TRY(injects_check_inject_nodes(node->section.body, scope, types, file, provides, fill, depth,
                                           next_site_depth, cache, error));
            break;
        }
    }
    return true;
}
