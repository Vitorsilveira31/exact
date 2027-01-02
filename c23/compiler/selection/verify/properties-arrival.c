// session/verify/src/properties.rs; selection reads only provenance owned by the current walk.
#include "properties-arrival.h"

static bool arrival_key_in(const struct slice_list *keys, struct slice key) {
    EACH(k,*keys) if(slice_equal(*k,key)) return true;
    return false;
}
struct property_arrival_selection properties_arrival_select_after(
    const struct property_arrival_provenance_list *arrivals, struct slice_list eligible_action_keys,
    struct slice component_name, struct slice instance_id, uint32_t matching_instances) {
    struct property_arrival_selection out={};
    if(matching_instances!=1) {
        out.obligation=format("use `{}` once, or move `after` to a component that is used once",component_name);
        out.detail=format("`{}` is used {} times; the walk cannot identify which use ran the action",component_name,(uint64_t)matching_instances);
        return out;
    }
    if(!instance_id.length) {
        out.obligation=TEXT("a unique component instance identity for the action arrival");
        out.detail=format("walk arrival for `{}` has no component-instance identity",component_name);
        return out;
    }
    if (!arrivals) {
        out.obligation=TEXT("action provenance for reached transitions");
        out.detail=TEXT("the walk did not provide action-provenanced arrivals");
        return out;
    }
    EACH(a,*arrivals) {
        if(!a->actions_complete) {
            out.obligation=TEXT("complete action provenance for every reached transition");
            out.detail=TEXT("the walk could not resolve every recorded handler to one component instance");
            return out;
        }
        bool ran=false;
        EACH(k,a->ran_actions) ran|=slice_equal(k->instance_id,instance_id) && arrival_key_in(&eligible_action_keys,k->action_key);
        if(ran) PUSH(&out.matches,((struct property_arrival_ref){a}));
    }
    if(!out.matches.count) {
        out.obligation=TEXT("a reached transition that ran the named action");
        out.detail=TEXT("no action-provenanced arrival matched this component instance");
        return out;
    }
    out.known=true;
    return out;
}
