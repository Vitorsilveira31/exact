// session/verify/src/properties.rs; site references borrow AST/Expanded, generated maps use the session arena.
#include "properties-sites.h"

struct property_sites_instance_set {
    struct u32_list indices;
    uint32_t count;
};
static bool sites_has_action(const struct slice_list *list, struct slice value) {
    EACH (item,*list) if(slice_equal(*item,value)) return true;
    return false;
}
static void sites_add_action(struct slice_list *list, struct slice value) {
    if(value.length&&!sites_has_action(list,value)) PUSH(list,value);
}
static struct property_sites_instance_set sites_instances_for(
    const struct expanded *expanded, const struct ast_component *component) {
    struct property_sites_instance_set out={};
    for(uint32_t i=0;i<expanded->instances.count;i++) {
        const struct instance *instance=&expanded->instances.at[i];
        if(slice_equal(instance->component,component->name)) {
            PUSH(&out.indices,i);
            out.count++;
        }
    }
    return out;
}
struct slice properties_sites_instance_id(uint32_t instance_index) {
    return format("component-instance:{}",(uint64_t)instance_index);
}
bool properties_sites_action_origin(const struct expanded *expanded, uint32_t action_index,
                                    struct property_arrival_action *out) {
    if(action_index>=expanded->root.actions.count||action_index>=expanded->action_instances.count) return false;
    uint32_t owner=expanded->action_instances.at[action_index];
    if(owner>=expanded->instances.count) return false;
    *out=(struct property_arrival_action){
        .action_key=expanded->root.actions.at[action_index].name,
        .instance_id=properties_sites_instance_id(owner),
    };
    return true;
}
static struct slice sites_state_name(const struct ast_component *component,
                                     struct slice expanded_name) {
    struct slice logical=expanded_name;
    for(size_t i=0;i<expanded_name.length;i++) if(expanded_name.at[i]=='#') {
        logical=(struct slice){expanded_name.at,i};
        break;
    }
    EACH (state,component->states) if(slice_equal(state->name,logical)) return state->name;
    EACH (mutation,component->mutations)
        if(slice_equal(mutation->name,logical)) return mutation->name;
    return (struct slice){};
}
static bool sites_has_state_binding(const struct verify_property_site *site, struct slice name) {
    EACH (binding,site->slot_bindings) if(slice_equal(binding->logical_slot,name)) return true;
    return false;
}
static bool sites_has_mutation_binding(const struct verify_property_site *site, struct slice name) {
    EACH (binding,site->slot_bindings) if(slice_equal(binding->logical_slot,name)) return true;
    return false;
}
static bool sites_component_slots(const struct ast_component *component,
                                  const struct expanded *expanded, uint32_t instance_index,
                                  struct verify_property_site *site) {
    if(expanded->root.states.count!=expanded->state_instances.count) return false;
    for(uint32_t i=0;i<expanded->root.states.count;i++) {
        if(expanded->state_instances.at[i]!=instance_index) continue;
        const struct ast_binding *state=&expanded->root.states.at[i];
        struct slice logical=sites_state_name(component,state->name);
        if(!logical.length) continue;
        PUSH(&site->slot_bindings,((struct verify_property_slot_binding){logical,state->name}));
    }
    EACH (state,component->states) if(!sites_has_state_binding(site,state->name)) return false;

    EACH (mutation,expanded->root.mutations) {
        bool owned=false;
        EACH (request,expanded->requests)
            if(slice_equal(request->key,mutation->name)&&request->value.second==instance_index) owned=true;
        if(instance_index==0&&slice_equal(component->name,expanded->root.name)
            && !owned && sites_state_name(component,mutation->name).length) owned=true;
        if(!owned) continue;
        struct slice logical=sites_state_name(component,mutation->name);
        if(logical.length)
            PUSH(&site->slot_bindings,((struct verify_property_slot_binding){logical,mutation->name}));
    }
    EACH (mutation,component->mutations) if(!sites_has_mutation_binding(site,mutation->name)) return false;
    return true;
}
static void sites_after_keys(const struct ast_component *component, const struct expanded *expanded,
                             uint32_t instance_index, struct slice action,
                             struct slice_list *eligible) {
    if(expanded->root.actions.count==0||expanded->root.actions.count!=expanded->action_instances.count) return;
    for(uint32_t i=0;i<expanded->root.actions.count;i++) {
        if(expanded->action_instances.at[i]!=instance_index) continue;
        struct slice key=expanded->root.actions.at[i].name;
        struct slice base=key;
        for(size_t j=0;j<key.length;j++) if(key.at[j]=='#') { base=(struct slice){key.at,j}; break; }
        if(slice_equal(base,action)) sites_add_action(eligible,key);
    }
    sites_add_action(eligible,format("{}::{}",component->name,action));
}
static void sites_one(const struct expanded *expanded, const struct property_decl_ref *declaration,
                      struct verify_property_site *site) {
    struct property_sites_instance_set instances=sites_instances_for(expanded,declaration->component);
    site->component=declaration->component;
    site->property=declaration->property;
    site->matching_instances=instances.count;
    if(instances.count!=1) return;
    uint32_t owner=instances.indices.at[0];
    site->instance_id=properties_sites_instance_id(owner);
    site->slot_scope_complete=sites_component_slots(declaration->component,expanded,owner,site);
    if(declaration->property->kind.kind==PROPERTY_KIND_AFTER)
        sites_after_keys(declaration->component,expanded,owner,declaration->property->kind.after,
                         &site->eligible_action_keys);
}
struct property_sites_result properties_sites_build(
    const struct ast_file *file, const struct expanded *expanded,
    const struct property_decl_list *sidecar, struct verify_property_site_list *out) {
    *out=(struct verify_property_site_list){};
    struct property_decl_ref_list declarations={};
    properties_declarations_add(&declarations,&expanded->root,&expanded->root.properties);
    EACH (component,file->components)
        properties_declarations_add(&declarations,component,&component->properties);
    if(sidecar) properties_declarations_sidecar(&declarations,&expanded->root,sidecar);
    EACH (declaration,declarations) {
        struct verify_property_site site={};
        sites_one(expanded,declaration,&site);
        PUSH(out,site);
    }
    return (struct property_sites_result){.ok=true};
}
struct property_sites_result properties_sites_read_and_build(
    struct slice app_directory, const struct ast_file *file, const struct expanded *expanded,
    struct verify_property_site_list *out) {
    struct property_sidecar_result sidecar=properties_sidecar_read(app_directory);
    if(!sidecar.ok) return (struct property_sites_result){.error=sidecar.error};
    return properties_sites_build(file,expanded,&sidecar.properties,out);
}
