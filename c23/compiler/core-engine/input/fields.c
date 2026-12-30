// engine/core-engine/src/input/fields.rs
#include "../core-engine.h"
#include "../development-turn.h"

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
static struct slice_option passwords_literal_write(const struct plan *plan, struct state_session *session,
                                                   struct slice name);
static struct slice_slice_pair_option passwords_next_string(struct slice *rest);
static void passwords_hide_strings(struct builder *value, bool (*private)(void *context, struct slice),
                                   void *context);
static struct slice_option core_engine_core_engine_password_text(struct core_engine_core_engine *self,
                                                                 const struct password *field);
static bool core_engine_core_engine_shows_plain_text(struct core_engine_core_engine *self,
                                                     struct state_session *session,
                                                     const struct password *field);
#endif

// fields.rs:9-15
bool core_engine_core_engine_locked_field(struct core_engine_core_engine *self, struct slot_id id) {
    if (!self->session.some)
        return false;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option row = reader_projection_get(&reader, id);
    struct bool_option editable = {};
    if (row.some)
        editable = properties_properties_flag(&row.value.properties, GENERATED_PROP_ID_EDITABLE);
    return editable.some && !editable.value;
}

#if EXACT_NATIVE
// fields.rs:19-30
bool core_engine_core_engine_locked_control(struct core_engine_core_engine *self, struct slot_id id) {
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct state_session *session = &self->session.value;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some)
        return false;
    enum scene_kind control = site.value.first;
    if (PICKERS
        && (control == SCENE_KIND_DATE || control == SCENE_KIND_TIME
            || control == SCENE_KIND_DATE_TIME_LOCAL)) {
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, id);
        return row.some && helpers_read_only_picker(control, &row.value.properties);
    }
    if (control == SCENE_KIND_FIELD)
        return core_engine_core_engine_locked_field(self, id);
    return false;
}
#endif

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// fields.rs:61-63
bool passwords_typed(uint32_t select) {
    return (select & (LINKS_CARRIED | PROPERTY_WORDS)) != 0;
}
#endif

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// The first binding of the node with the property.
static struct bindings_row_option passwords_prop(const struct plan *plan, const struct nodes_row *node,
                                                 enum generated_prop_id key) {
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i);
        if (bindings_row_is_prop(binding, key))
            return (struct bindings_row_option){true, binding};
    }
    return (struct bindings_row_option){};
}

// The text is `password`, whatever the case of its letters.
static bool passwords_secure(const struct plan_value *ty) {
    return ty->kind == PLAN_VALUE_STR && slice_equal_ignore_case(ty->str, TEXT("password"));
}

static bool passwords_any_secure(struct plan_value_list types) {
    for (uint32_t i = 0; i < types.count; i++) {
        if (passwords_secure(&types.at[i]))
            return true;
    }
    return false;
}

static bool passwords_all_secure(struct plan_value_list types) {
    for (uint32_t i = 0; i < types.count; i++) {
        if (!passwords_secure(&types.at[i]))
            return false;
    }
    return true;
}

// A value that is one slot read and then record fields: the slot, and the path of the fields.
static bool passwords_value(const struct plan *plan, struct bindings_row value, uint32_t *slot,
                            struct size_list *path) {
    struct bytecode_instruction_bytecode_decode_error_result_list steps =
        bytecode_instructions(plan_code_at(plan, value.expr));
    uint32_t count = 0;
    while (count < steps.count && steps.at[count].ok)
        count++;
    if (count < 2)
        return false;
    struct bytecode_instruction first = steps.at[0].value;
    struct bytecode_instruction last = steps.at[count - 1].value;
    if (first.op != OPCODE_LOAD_SLOT || last.op != OPCODE_RETURN)
        return false;
    for (uint32_t k = 1; k + 1 < count; k++) {
        if (steps.at[k].value.op != OPCODE_FIELD)
            return false;
        PUSH(path, steps.at[k].value.args.at[0]);
    }
    *slot = (uint32_t)first.args.at[0];
    return true;
}

// fields.rs:76-113 (the password closure): whether the node is a password field, and what it shows.
static bool passwords_field(const struct plan *plan, uint32_t declaration, struct password *out) {
    struct nodes_row node = plan_node(plan, declaration);
    struct bindings_row_option tag = passwords_prop(plan, &node, GENERATED_PROP_ID_SEMANTIC_TAG);
    struct generated_node_type_option type = generated_node_type_from_wire(node.node_type);
    if (!type.some || type.value != GENERATED_NODE_TYPE_TEXT_INPUT)
        return false;
    if (tag.some) {
        struct slice_option text = bindings_row_direct_text(tag.value, plan);
        if (text.some && slice_is(text.value, "textarea"))
            return false;
    }
    struct bindings_row_option type_prop = passwords_prop(plan, &node, GENERATED_PROP_ID_TYPE);
    if (!type_prop.some)
        return false;
    struct plan_value_list_option types = domain_result_literals(plan, type_prop.value.expr);
    if (types.some && !passwords_any_secure(types.value))
        return false;
    struct bindings_row_option value_prop = passwords_prop(plan, &node, GENERATED_PROP_ID_VALUE);
    if (!value_prop.some)
        return false;
    struct size_list path = {};
    uint32_t slot = 0;
    if (!passwords_value(plan, value_prop.value, &slot, &path))
        return false;
    *out = (struct password){
        .declaration = declaration,
        .fixed = types.some && passwords_all_secure(types.value),
        .slot = slot,
        .path = path,
    };
    return true;
}
#endif

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// fields.rs:65-121
struct passwords *passwords_declared(const struct plan *plan) {
    struct password_list fields = {};
    for (uint32_t declaration = 0; declaration < plan->nodes.count; declaration++) {
        struct password field = {};
        if (passwords_field(plan, declaration, &field))
            PUSH(&fields, field);
    }
    if (!fields.count)
        return nullptr;
    struct passwords *passwords = NEW(struct passwords);
    passwords->fields = fields;
    return passwords;
}

// fields.rs:158-186
// A transform can remove every byte of an edit. A direct literal store is independent of the edit
// unless another path jumps to that store.
static struct slice_option passwords_literal_write(const struct plan *plan, struct state_session *session,
                                                   struct slice name) {
    uint32_t slot = NONE;
    for (uint32_t i = 0; i < plan->slots.count && slot == NONE; i++) {
        const struct slots_row *row = &plan->slots.at[i];
        if (!row->owner.some && slice_equal(plan_str(plan, row->name), name))
            slot = i;
    }
    if (slot == NONE)
        return (struct slice_option){};
    struct u64_option at = state_session_last_write_pc(session, slot);
    if (!at.some)
        return (struct slice_option){};
    const struct actions_row *action = plan_action(plan, (uint32_t)(at.value >> 32));
    size_t store = (uint32_t)at.value;
    struct str_id_option literal = {};
    struct bytecode_instruction_bytecode_decode_error_result_list steps =
        bytecode_instructions(plan_code_at(plan, action->body));
    for (uint32_t k = 0; k < steps.count; k++) {
        if (!steps.at[k].ok)
            break;
        struct bytecode_instruction step = steps.at[k].value;
        if (step.pc == store && step.op == OPCODE_STORE_SLOT && step.args.at[0] == slot) {
            if (!literal.some)
                return (struct slice_option){};
            struct builder quoted = {};
            value_quote_json(plan_str(plan, literal.value), &quoted);
            return (struct slice_option){true, built(&quoted)};
        }
        bool jumps = step.op == OPCODE_JUMP || step.op == OPCODE_JUMP_IF_FALSE
                     || step.op == OPCODE_JUMP_IF_NONE || step.op == OPCODE_MAP || step.op == OPCODE_FILTER;
        if (jumps && step.args.at[0] == store)
            return (struct slice_option){};
        literal = step.op == OPCODE_STR ? (struct str_id_option){true, {(uint32_t)step.args.at[0]}}
                                        : (struct str_id_option){};
    }
    return (struct slice_option){};
}

// fields.rs:189-201
// Split off one quoted string. A password can itself be punctuation.
static struct slice_slice_pair_option passwords_next_string(struct slice *rest) {
    uint32_t start = slice_find(*rest, TEXT("\""), 0);
    if (start == NONE)
        return (struct slice_slice_pair_option){};
    struct slice body = slice_from(*rest, start + 1);
    bool escaped = false;
    uint32_t end = NONE;
    for (uint32_t i = 0; i < body.length && end == NONE;) {
        uint32_t at = i, c = next_code_point(body, &i);
        bool closes = c == '"' && !escaped;
        escaped = c == '\\' && !escaped;
        if (closes)
            end = at;
    }
    if (end == NONE)
        return (struct slice_slice_pair_option){};
    struct slice before = slice_to(*rest, start);
    struct slice string = slice_range(*rest, start, start + end + 2);
    *rest = slice_from(*rest, start + end + 2);
    return (struct slice_slice_pair_option){true, {before, string}};
}

// fields.rs:203-215
static void passwords_hide_strings(struct builder *value, bool (*private)(void *context, struct slice),
                                   void *context) {
    struct slice rest = built(value);
    *value = (struct builder){};
    for (struct slice_slice_pair_option found = passwords_next_string(&rest); found.some;
         found = passwords_next_string(&rest)) {
        put(value, found.value.first);
        put(value, private(context, found.value.second) ? TEXT("\"•••\"") : found.value.second);
    }
    put(value, rest);
}

#if EXACT_ENGINE_DEVELOPMENT
static bool hidden_previous(void *context, struct slice text) {
    const struct u64_set *hidden = context;
    return u64_set_has(*hidden, slice_hash(text));
}

void dev_hide_previous(struct passwords *passwords, struct api_write *write) {
    struct u64_set *previous = slice_u64_set_map_get(passwords->masked, write->slot);
    if (!previous)
        return;
    struct builder value = {};
    put(&value, write->value);
    passwords_hide_strings(&value, hidden_previous, previous);
    write->value = built(&value);
}

static bool hidden_sampled(void *context, struct slice text) {
    const struct passwords *passwords = context;
    return slice_list_has(passwords->texts, text);
}

struct slice dev_hide_sampled(struct passwords *passwords, struct slice value) {
    EACH (sample, passwords->texts) {
        if (!slice_contains(value, *sample))
            continue;
        struct builder masked = {};
        put(&masked, value);
        passwords_hide_strings(&masked, hidden_sampled, passwords);
        return built(&masked);
    }
    return value;
}
#endif

// fields.rs:221-232
void core_engine_core_engine_start_password_turn(struct core_engine_core_engine *self) {
    struct passwords *passwords = self->log.passwords;
    if (passwords && !passwords->recording && self->session.some) {
        passwords->texts.count = 0;
        passwords->recording = true;
        core_engine_core_engine_sample_passwords(self);
    }
}

// fields.rs:234-250
void core_engine_core_engine_sample_passwords(struct core_engine_core_engine *self) {
    struct passwords *passwords = TAKE(&self->log.passwords);
    if (!passwords)
        return;
    if (passwords->recording) {
        EACH (field, passwords->fields) {
            struct slice_option text = core_engine_core_engine_password_text(self, field);
            if (text.some)
                PUSH(&passwords->texts, text.value);
        }
    }
    self->log.passwords = passwords;
}
#endif

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// The strings that a mask keeps: the typed text, and every string of an edit that is computed private.
struct mask_context {
    bool computed;
    const struct slice_list *texts;
#if EXACT_ENGINE_DEVELOPMENT
    // The record of the slot before this write, the hashes the slot hid before, and the hashes hidden now.
    struct slice prior;
    bool has_previous;
    struct u64_set previous;
    struct u64_set hidden;
#endif
};

static bool mask_private(void *context, struct slice string) {
#if EXACT_ENGINE_DEVELOPMENT
    struct mask_context *c = context;
    bool computed = c->computed;
    if (computed) {
        struct slice_slice_pair_option old = passwords_next_string(&c->prior);
        computed = !old.some || !slice_equal(old.value.second, string);
    }
    bool private = (computed && !slice_equal(string, TEXT("\"\""))) || slice_list_has(*c->texts, string);
    uint64_t key = slice_hash(string);
    if (private || (c->has_previous && u64_set_has(c->previous, key))) {
        u64_set_add(&c->hidden, key);
        return true;
    }
    return private;
#else
    const struct mask_context *c = context;
    return (c->computed && !slice_equal(string, TEXT("\"\""))) || slice_list_has(*c->texts, string);
#endif
}

// fields.rs:252-320
void core_engine_core_engine_mask_passwords(struct core_engine_core_engine *self,
                                            struct api_write_list *writes) {
    struct passwords *passwords = self->log.passwords;
    if (!passwords)
        return;
    passwords->recording = false;
    struct secure_edit_option edit = TAKE(&passwords->edit);
    bool compound = edit.some && edit.value == SECURE_EDIT_COMPOUND;
#if EXACT_ENGINE_DEVELOPMENT
    struct slice_slice_pair_list records = TAKE(&passwords->records);
#endif
    EACH (written, *writes) {
#if EXACT_ENGINE_DEVELOPMENT
        struct u64_set previous = {};
        bool has_previous = slice_u64_set_map_remove(&passwords->masked, written->slot, &previous);
#endif
        if (!slice_contains(written->value, TEXT("\"")) && !compound)
            continue;
        bool sampled = false;
        for (uint32_t k = 0; k < passwords->texts.count && !sampled; k++)
            sampled = slice_contains(written->value, passwords->texts.at[k]);
#if EXACT_ENGINE_DEVELOPMENT
        sampled = sampled || has_previous;
#endif
        if (!edit.some && !sampled)
            continue;
        bool computed = edit.some;
        if (edit.some && edit.value == SECURE_EDIT_TEXT && self->session.some) {
            struct slice_option literal =
                passwords_literal_write(self->plan, &self->session.value, written->slot);
            computed = !(literal.some && slice_equal(literal.value, written->value));
        }
#if EXACT_ENGINE_DEVELOPMENT
        struct slice prior = {};
        EACH (record, records) {
            if (slice_equal(record->first, written->slot)) {
                prior = record->second;
                break;
            }
        }
#endif
        struct mask_context context = {.computed = computed, .texts = &passwords->texts};
#if EXACT_ENGINE_DEVELOPMENT
        context.prior = prior;
        context.has_previous = has_previous;
        context.previous = previous;
#endif
        struct builder value = {};
        put(&value, written->value);
        passwords_hide_strings(&value, mask_private, &context);
        written->value = built(&value);
#if EXACT_ENGINE_DEVELOPMENT
        if (context.hidden.count)
            slice_u64_set_map_put(&passwords->masked, written->slot, context.hidden);
#endif
        if (compound)
            written->value = TEXT("\"•••\"");
    }
#if !EXACT_ENGINE_DEVELOPMENT
    passwords->texts.count = 0;
#endif
}

// fields.rs:322-338
static struct slice_option core_engine_core_engine_password_text(struct core_engine_core_engine *self,
                                                                 const struct password *field) {
    if (!self->session.some)
        return (struct slice_option){};
    struct state_session *session = &self->session.value;
    const struct plan_value *value = state_session_slot(session, field->slot);
    if (!value)
        return (struct slice_option){};
    for (uint32_t k = 0; k < field->path.count; k++) {
        if (value->kind != PLAN_VALUE_RECORD || field->path.at[k] >= value->record.count)
            return (struct slice_option){};
        value = &value->record.at[field->path.at[k]];
    }
    if (value->kind != PLAN_VALUE_STR || !value->str.length)
        return (struct slice_option){};
    if (!field->fixed && core_engine_core_engine_shows_plain_text(self, session, field))
        return (struct slice_option){};
    struct builder text = {};
    value_untyped_json(value, &text);
    return (struct slice_option){true, built(&text)};
}

// fields.rs:341-352
// Every mounted copy of the field is a plain field now, as after "Show password".
static bool core_engine_core_engine_shows_plain_text(struct core_engine_core_engine *self,
                                                     struct state_session *session,
                                                     const struct password *field) {
    struct reader_projection reader = state_session_reader(session);
    const struct core_session *core = state_session_core(session);
    bool any = false;
    for (uint32_t i = 0; i < reader_projection_len(&reader); i++) {
        struct text_node_option node = reader_projection_node_at(&reader, i);
        if (!node.some)
            continue;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, core, node.value.id);
        if (!site.some || site.value.second.declaration != field->declaration)
            continue;
        if (core_engine_core_engine_is_secure_slot(self, session, node.value.id, site.value.second))
            return false;
        any = true;
    }
    return any;
}
#endif
