// contract/lower/src/module_sources.rs
#include "lower.h"

// The name and owner of a module, as `declaration` and `named` give them.
struct module_sources_key {
    struct slice_slice_pair named;
    struct slice_option owner;
};

static int module_sources_key_order(const void *a, const void *b) {
    const struct module_sources_key *x = a;
    const struct module_sources_key *y = b;
    int order = slice_slice_pair_order(&x->named, &y->named);
    if (order)
        return order;
    if (x->owner.some != y->owner.some)
        return x->owner.some ? 1 : -1;
    return x->owner.some ? slice_compare(x->owner.value, y->owner.value) : 0;
}

SET(module_sources_key_set, struct module_sources_key, module_sources_key_order);
MAP(module_sources_scheme_map, struct slice, struct slice, slice_order);

// serde_json::from_str(text).unwrap_or_default()
static struct json module_sources_parse(struct slice text) {
    struct json value = {};
    struct slice error = {};
    if (!json_parse(text, &value, &error))
        return (struct json){};
    return value;
}

// `ty_id(t)?` in a function whose error is a list.
static bool module_sources_ty_id(struct lower_lowerer *self, const struct types_ty *t, uint32_t *out,
                                 struct lower_error_list *error) {
    struct lower_error one = {};
    if (lower_lowerer_ty_id(self, t, out, &one))
        return true;
    *error = LIST_OF(struct lower_error_list, one);
    return false;
}

static struct slice_slice_pair module_sources_named(const struct module_decl *m) {
    return (struct slice_slice_pair){m->extension, module_sources_authored(m->package)};
}

static struct module_sources_key module_sources_declaration(const struct module_decl *m) {
    struct json substitute = module_sources_parse(m->substitute);
    struct json owner = json_member(&substitute, TEXT("owner"));
    struct slice text = {};
    struct slice_option result = {};
    if (json_is_text(&owner, &text))
        result = (struct slice_option){true, text};
    return (struct module_sources_key){module_sources_named(m), result};
}

static bool module_sources_is_schema(const struct module_decl *m) {
    return slice_starts(m->request, TEXT("schema:")) && !m->imported;
}

// module_sources.rs:9-12
struct slice module_sources_authored(struct slice package) {
    struct slice standard = {};
    if (slice_strip_prefix(package, TEXT("local/"), &standard) && slice_starts(standard, TEXT("@")))
        return standard;
    return package;
}

// module_sources.rs:15-157
bool lower_lowerer_declare_module_sources(struct lower_lowerer *self, const struct ast_file *file,
                                          const struct component_types *root_types, struct ast_node_list view,
                                          struct lower_error_list *error) {
    // The seam's signatures (LLP 1027 D2), in name order; a native module's names among them are
    // routed to the native slot (LLP 1133.002 D13).
    struct slice_types_ty_list_types_ty_pair_map sources =
        slice_types_ty_list_types_ty_pair_map_clone(root_types->sources);
    // A served collection uses its source, called with no arguments for a list of its rows.
    EACH (decl, ast_file_collections(file)) {
        if (!decl->served.some || decl->served.value.arguments.count)
            continue;
        struct types_ty record = {.kind = TYPES_TY_RECORD, .record = decl->shape};
        struct types_ty rows = {.kind = TYPES_TY_LIST, .list = BOX(record)};
        bool fresh;
        struct types_ty_list_types_ty_pair *place =
            slice_types_ty_list_types_ty_pair_map_entry(&sources, decl->served.value.source, &fresh);
        if (fresh)
            *place = (struct types_ty_list_types_ty_pair){{}, rows};
    }
    // The packages' modules that are used, by their declaration and by their own name.
    struct slice_slice_pair_set views = native_typed_used_views(&self->cx, view);
    struct module_sources_key_set used = {};
    EACH (m, file->modules) {
        struct module_sources_key declaration = module_sources_declaration(m);
        bool listed = slice_types_ty_list_types_ty_pair_map_has(sources, m->name) || m->handler.some
                      || (m->data_only && !m->view_only) || m->imported
                      || (!declaration.owner.some && slice_slice_pair_set_has(views, declaration.named));
        if (module_sources_is_schema(m) || !listed)
            continue;
        module_sources_key_set_add(&used, declaration);
        module_sources_key_set_add(&used, (struct module_sources_key){module_sources_named(m), {}});
    }
    // An `img` scheme is one package's (LLP 1133.019 D11 item 1).
    struct module_sources_scheme_map schemes = {};
    EACH (m, file->modules) {
        if (!module_sources_key_set_has(used, module_sources_declaration(m)))
            continue;
        struct json substitute = module_sources_parse(m->substitute);
        struct json images = json_member(&substitute, TEXT("images"));
        struct json scheme_json = json_member(&images, TEXT("scheme"));
        struct slice scheme = {};
        if (!json_is_text(&scheme_json, &scheme))
            continue;
        bool fresh;
        struct slice *other = module_sources_scheme_map_entry(&schemes, scheme, &fresh);
        if (!fresh && !slice_equal(*other, m->package)) {
            struct lower_error refusal = {
                TEXT("bake-scheme-twice"),
                format("the image scheme `{}:` is declared by {} and by {}: a scheme is one package's, "
                       "so the app uses one of them",
                       scheme, *other, m->package),
                m->span,
            };
            *error = LIST_OF(struct lower_error_list, refusal);
            return false;
        }
        *other = m->package;
    }
    EACH (m, file->modules) {
        if (module_sources_is_schema(m) || !module_sources_key_set_has(used, module_sources_declaration(m))
            || m->kind == MODULE_DECL_MODULE_KIND_EVENT || m->kind == MODULE_DECL_MODULE_KIND_SURFACE)
            continue;
        struct slice options = format("{}__options", m->name);
        struct types_ty_list params = {};
        if (slice_slice_types_ty_pair_list_map_has(self->types->shapes.map, options)) {
            struct types_ty record = {.kind = TYPES_TY_RECORD, .record = options};
            PUSH(&params, record);
        }
        // A send that answers nothing answers `unit` (LLP 1133.004 D5).
        struct types_ty answer = {.kind = TYPES_TY_UNIT};
        bool answers = true;
        if (m->answers.some) {
            struct type_error ignored = {};
            answers = types_shapes_resolve(&self->types->shapes, &m->answers.value, &answer, &ignored);
        }
        if (answers) {
            bool fresh;
            struct types_ty_list_types_ty_pair *place =
                slice_types_ty_list_types_ty_pair_map_entry(&sources, m->name, &fresh);
            if (fresh)
                *place = (struct types_ty_list_types_ty_pair){params, answer};
        }
    }
    struct slice_fetch_map fetches = {};
    if (!lower_lowerer_declared_sources(self, file, &sources, &fetches, error))
        return false;
    EACH (e, sources)
        slice_types_ty_list_map_put(&self->source_params, e->key, types_ty_list_clone(e->value.first));
    EACH (e, sources) {
        struct slice name = e->key;
        struct u32_list ids = {};
        EACH (p, e->value.first) {
            uint32_t id = 0;
            if (!module_sources_ty_id(self, p, &id, error))
                return false;
            PUSH(&ids, id);
        }
        uint32_t ty = 0;
        if (!module_sources_ty_id(self, &e->value.second, &ty, error))
            return false;
        uint32_t id = plan_builder_source(&self->b, name, ids, ty);
        struct fetch *f = slice_fetch_map_get(fetches, name);
        if (f) {
            if (f->secret.some)
                slice_slice_map_put(&self->source_secrets, name, f->secret.value);
            if (f->refusal.some)
                plan_builder_refusal(&self->b, id, f->refusal.value);
            if (f->live.some)
                plan_builder_live(&self->b, id);
            if (f->timeout.some)
                plan_builder_timeout(&self->b, id, f->timeout.value);
            plan_builder_fetch(&self->b, id, f->method, f->url, f->origin, f->params, f->headers, f->body,
                               f->document, f->pointer);
        }
        EACH (m, file->modules) {
            if (!slice_equal(m->name, name))
                continue;
            plan_builder_module(&self->b, id, (struct slice_slice_pair){m->extension, m->package},
                                m->declared, m->kind == MODULE_DECL_MODULE_KIND_SEND, m->live, m->request,
                                m->sync.some ? m->sync.value : (struct slice){}, m->substitute);
            break;
        }
    }
    return true;
}

// module_sources.rs:162-179
void module_sources_mark_compiled_effects(struct plan *plan,
                                          struct slice_types_ty_list_types_ty_pair_map sources) {
    for (uint32_t index = 0; index < plan->modules.count; index++) {
        const struct modules_row *module = &plan->modules.at[index];
        struct slice name = plan_str(plan, plan_source(plan, module->source)->name);
        if (!slice_types_ty_list_types_ty_pair_map_has(sources, name))
            continue;
        struct json substitute = module_sources_parse(plan_str(plan, module->substitute));
        struct json effect = json_member(&substitute, TEXT("effect"));
        bool on = false;
        if (json_is_bool(&effect, &on) && on) {
            json_set(&substitute, TEXT("compiledEffect"), json_bool(true));
            plan_set_module_substitute(plan, index, json_print(substitute));
        }
    }
}
