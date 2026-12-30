// plan/src/builder.rs
#include "plan.h"

// builder.rs:492-501
void plan_builder_icon(struct plan_builder *self, struct slice name, struct slice sf, struct slice view_box,
                       struct slice path, struct slice svg) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id sf_id = plan_builder_str(self, sf);
    struct str_id view_box_id = plan_builder_str(self, view_box);
    struct icon_path_id path_id = {plan_builder_str(self, path).value};
    struct str_id svg_id = plan_builder_str(self, svg);
    struct icons_row row = {name_id, sf_id, view_box_id, path_id, svg_id};
    PUSH(&self->plan.icons, row);
}

// builder.rs:504-519
uint32_t plan_builder_font_stack(struct plan_builder *self,
                                 struct stack_member_kind_u32_option_pair_list members) {
    uint32_t start = self->plan.stack_members.count;
    EACH (member, members) {
        struct stack_members_row row = {member->first, member->second};
        PUSH(&self->plan.stack_members, row);
    }
    struct stacks_row row = {{start, members.count}};
    PUSH(&self->plan.stacks, row);
    return self->plan.stacks.count - 1;
}

// builder.rs:522-533
uint32_t plan_builder_slot(struct plan_builder *self, struct slice name, uint32_t ty, struct plan_code init) {
    struct str_id name_id = plan_builder_str(self, name);
    struct slots_row row = {name_id, ty, init, {}, false, false};
    PUSH(&self->plan.slots, row);
    return self->plan.slots.count - 1;
}

// builder.rs:538-563
uint32_t plan_builder_locale(struct plan_builder *self, struct slice name, bool rtl, struct slice format,
                             struct slice_slice_pair_list texts) {
    uint32_t start = self->plan.texts.count;
    EACH (text, texts) {
        struct str_id key_id = plan_builder_str(self, text->first);
        struct str_id value_id = plan_builder_str(self, text->second);
        struct texts_row row = {key_id, value_id};
        PUSH(&self->plan.texts, row);
    }
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id format_id = plan_builder_str(self, format);
    struct locales_row row = {name_id, rtl, format_id, {start, texts.count}};
    PUSH(&self->plan.locales, row);
    return self->plan.locales.count - 1;
}

// builder.rs:566-568
void plan_builder_set_locale(struct plan_builder *self, uint32_t slot) {
    self->plan.locale = (struct u32_option){true, slot};
}

// builder.rs:572-574
void plan_builder_set_format(struct plan_builder *self, uint32_t slot) {
    self->plan.format = (struct u32_option){true, slot};
}

// builder.rs:577-587
uint32_t plan_builder_derive(struct plan_builder *self, struct slice name, uint32_t ty,
                             struct plan_code body) {
    struct str_id name_id = plan_builder_str(self, name);
    struct derives_row row = {name_id, ty, body, {}, false};
    PUSH(&self->plan.derives, row);
    return self->plan.derives.count - 1;
}

// builder.rs:590-594
void plan_builder_set_derive_unsettled(struct plan_builder *self, uint32_t id, struct u32_option owner) {
    struct derives_row *row = &self->plan.derives.at[id];
    row->unsettled = true;
    row->owner = owner;
}

// builder.rs:599-636
uint32_t plan_builder_resource(struct plan_builder *self, struct slice name, struct slice source,
                               struct plan_code_list args, uint32_t ty, const struct plan_value *initial) {
    struct args_range arg_run = plan_builder_args(self, args);
    struct bytes initial_bytes = initial ? plan_builder_data(self, initial) : plan_builder_no_data(self);
    struct bytes initial_args = plan_builder_no_data(self);
    if (initial_bytes.len > 0 && arg_run.len == 0) {
        struct plan_value empty = plan_value_list((struct plan_value_list){});
        initial_args = plan_builder_data(self, &empty);
    }
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id source_id = plan_builder_str(self, source);
    struct resources_row row = {
        .name = name_id,
        .source = source_id,
        .args = arg_run,
        .ty = ty,
        .initial = initial_bytes,
        .initial_args = initial_args,
        .placeholder_value = plan_builder_no_data(self),
    };
    PUSH(&self->plan.resources, row);
    return self->plan.resources.count - 1;
}

// builder.rs:639-650
uint32_t plan_builder_mutation(struct plan_builder *self, struct slice name, uint32_t slot, uint32_t ty) {
    struct str_id name_id = plan_builder_str(self, name);
    struct mutations_row row = {
        .name = name_id,
        .slot = slot,
        .ty = ty,
        .mode = GENERATED_MUTATION_MODE_NEWEST,
    };
    PUSH(&self->plan.mutations, row);
    return self->plan.mutations.count - 1;
}

// builder.rs:655-664
void plan_builder_set_mutation_then(struct plan_builder *self, uint32_t mutation, uint32_t action) {
    self->plan.mutations.at[mutation].then = (struct u32_option){true, action};
    if (plan_receives_replies(&self->plan, mutation)) {
        struct mutation_failures_row row = {mutation, action};
        struct mutation_failures_row *last = LAST(self->plan.mutation_failures);
        if (!last || last->mutation != mutation)
            PUSH(&self->plan.mutation_failures, row);
        PUSH(&self->plan.mutation_failures, row);
    }
}

// builder.rs:667-671
void plan_builder_set_mutation_failure(struct plan_builder *self, uint32_t mutation, uint32_t action) {
    struct mutation_failures_row row = {mutation, action};
    PUSH(&self->plan.mutation_failures, row);
}

// builder.rs:675-677
void plan_builder_send_key(struct plan_builder *self, uint32_t mutation, uint32_t ty) {
    struct send_keys_row row = {mutation, ty};
    PUSH(&self->plan.send_keys, row);
}

// builder.rs:681-683
void plan_builder_set_mutation_mode(struct plan_builder *self, uint32_t mutation,
                                    enum generated_mutation_mode mode) {
    self->plan.mutations.at[mutation].mode = mode;
}

// builder.rs:686-697
void plan_builder_mutation_refreshes(struct plan_builder *self, uint32_t mutation,
                                     struct u32_list resources) {
    uint32_t start = self->plan.mutation_refreshes.count;
    EACH (resource, resources) {
        struct mutation_refreshes_row row = {*resource};
        PUSH(&self->plan.mutation_refreshes, row);
    }
    self->plan.mutations.at[mutation].refreshes = (struct mutation_refreshes_range){start, resources.count};
}

// builder.rs:701-716
uint32_t plan_builder_source(struct plan_builder *self, struct slice name, struct u32_list params,
                             uint32_t ty) {
    uint32_t start = self->plan.source_params.count;
    EACH (param, params) {
        struct source_params_row row = {*param};
        PUSH(&self->plan.source_params, row);
    }
    struct str_id name_id = plan_builder_str(self, name);
    struct sources_row row = {name_id, {start, params.count}, ty};
    PUSH(&self->plan.sources, row);
    return self->plan.sources.count - 1;
}

// builder.rs:721-744
void plan_builder_module(struct plan_builder *self, uint32_t source, struct slice_slice_pair interface,
                         struct slice declared, bool send, bool live, struct slice request, struct slice sync,
                         struct slice substitute) {
    struct str_id extension_id = plan_builder_str(self, interface.first);
    struct str_id package_id = plan_builder_str(self, interface.second);
    struct str_id declared_id = plan_builder_str(self, declared);
    struct str_id request_id = plan_builder_str(self, request);
    struct str_id sync_id = plan_builder_str(self, sync);
    struct str_id substitute_id = plan_builder_str(self, substitute);
    struct modules_row row = {source, extension_id, package_id, declared_id,  send,
                              live,   request_id,   sync_id,    substitute_id};
    PUSH(&self->plan.modules, row);
}

// builder.rs:747-750
void plan_builder_refusal(struct plan_builder *self, uint32_t source, struct slice field) {
    struct str_id field_id = plan_builder_str(self, field);
    struct refusals_row row = {source, field_id};
    PUSH(&self->plan.refusals, row);
}

// builder.rs:753-761
void plan_builder_live(struct plan_builder *self, uint32_t source) {
    struct lives_row row = {source};
    PUSH(&self->plan.lives, row);
}

// One part of a fetch: its name and value, interned in that order.
static void plan_fetch_part(struct plan_builder *self, struct slice name, struct slice value) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id value_id = plan_builder_str(self, value);
    struct fetch_parts_row row = {name_id, value_id};
    PUSH(&self->plan.fetch_parts, row);
}

// builder.rs:768-808
void plan_builder_fetch(struct plan_builder *self, uint32_t source, struct slice method, struct slice url,
                        struct slice origin, struct slice_list params, struct slice_slice_pair_list headers,
                        struct slice body, struct slice document, struct slice pointer) {
    uint32_t params_start = self->plan.fetch_parts.count;
    EACH (param, params)
        plan_fetch_part(self, *param, TEXT(""));
    struct fetch_parts_range params_range = {params_start, self->plan.fetch_parts.count - params_start};
    uint32_t headers_start = self->plan.fetch_parts.count;
    EACH (header, headers)
        plan_fetch_part(self, header->first, header->second);
    struct fetch_parts_range headers_range = {headers_start, self->plan.fetch_parts.count - headers_start};
    struct str_id method_id = plan_builder_str(self, method);
    struct str_id url_id = plan_builder_str(self, url);
    struct str_id origin_id = plan_builder_str(self, origin);
    struct str_id body_id = plan_builder_str(self, body);
    struct str_id document_id = plan_builder_str(self, document);
    struct str_id pointer_id = plan_builder_str(self, pointer);
    struct fetches_row row = {source,        method_id, url_id,      origin_id, params_range,
                              headers_range, body_id,   document_id, pointer_id};
    PUSH(&self->plan.fetches, row);
}

// builder.rs:812-831
void plan_builder_module_event(struct plan_builder *self, struct slice_slice_pair interface,
                               struct slice declared, uint32_t action, struct slice raised, uint32_t hold,
                               uint32_t budget) {
    struct str_id extension_id = plan_builder_str(self, interface.first);
    struct str_id package_id = plan_builder_str(self, interface.second);
    struct str_id declared_id = plan_builder_str(self, declared);
    struct str_id raised_id = plan_builder_str(self, raised);
    struct module_events_row row = {extension_id, package_id, declared_id, action, raised_id, hold, budget};
    PUSH(&self->plan.module_events, row);
}

// builder.rs:836-859
void plan_builder_tool(struct plan_builder *self, struct slice name, struct slice consequence,
                       struct bool_x3 arg3, struct slice description, uint32_t action,
                       struct u32_option_x3 arg6) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id consequence_id = plan_builder_str(self, consequence);
    struct str_id description_id = plan_builder_str(self, description);
    struct str_id face_id = plan_builder_str(self, TEXT(""));
    struct tools_row row = {name_id, consequence_id, arg3.at[0], arg3.at[1], arg3.at[2], description_id,
                            action,  arg6.at[0],     arg6.at[1], arg6.at[2], face_id};
    PUSH(&self->plan.tools, row);
}

// The word that identifies an argument row when runs are shared: its code range.
static uint64_t plan_args_word(const struct args_row *row) {
    return ((uint64_t)row->expr.offset << 32) | row->expr.len;
}

// builder.rs:862-870
struct args_range plan_builder_args(struct plan_builder *self, struct plan_code_list exprs) {
    struct args_row_list run = {};
    EACH (expr, exprs) {
        struct args_row row = {*expr};
        PUSH(&run, row);
    }
    uint32_t start = runs_share_args_row(&self->args_by, &self->plan.args, run, plan_args_word);
    return (struct args_range){start, exprs.count};
}
