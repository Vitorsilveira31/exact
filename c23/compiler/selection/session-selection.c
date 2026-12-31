// session/src/state/selection.rs and session/src/authored.rs
#include "session-state.h"
#include "session-state-internal.h"

// ---- Authored sources and selections ------------------------------------------------

static bool revision_of(struct slice design, struct slice source, struct slice *out) {
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (int part = 0; part < 2; part++) {
        struct slice bytes = part == 0 ? design : source;
        for (uint32_t i = 0; i < bytes.length; i++) {
            hash ^= (unsigned char)bytes.at[i];
            hash *= 0x100000001b3ULL;
        }
        hash ^= 0xff;
        hash *= 0x100000001b3ULL;
    }
    *out = format("{:016x}", hash);
    return true;
}

struct session_authored {
    struct slice text;
    struct slice file_revision;
    struct slice graph_revision;
};

static bool load_authored(struct session_state *state, struct session_authored *out,
                          struct slice *error) {
    if (!state->app.length) {
        *error = TEXT("the engine has no app source; open in an app directory");
        return false;
    }
    struct slice contract_path = path_join(state->app, TEXT("app.contract"));
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(contract_path, &text, &io)) {
        *error = format("app.contract: {}", io.text);
        return false;
    }
    struct slice design = {};
    struct slice design_path = path_join(state->app, TEXT("app.forma"));
    if (path_is_file(design_path)) {
        struct file_error ignored = {};
        file_read_text(design_path, &design, &ignored);
    }
    out->text = text;
    revision_of((struct slice){}, text, &out->file_revision);
    revision_of(design, text, &out->graph_revision);
    return true;
}

static bool all_digits(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] < '0' || text.at[i] > '9')
            return false;
    return true;
}

static uint32_t leading_digits(struct slice text) {
    uint32_t count = 0;
    while (count < text.length && text.at[count] >= '0' && text.at[count] <= '9')
        count++;
    return count;
}

static bool parse_core_row_keys(struct slice address, struct slice_list *keys) {
    struct slice rest = address;
    while (rest.length) {
        if (rest.at[0] == '/') {
            struct slice after = slice_from(rest, 1);
            uint32_t digits = leading_digits(after);
            if (!digits)
                return false;
            rest = slice_from(after, digits);
            continue;
        }
        if (rest.at[0] != ':')
            return false;
        struct slice after_colon = slice_from(rest, 1);
        uint32_t colon = slice_find(after_colon, TEXT(":"), 0);
        if (colon == NONE)
            return false;
        struct slice length_text = slice_to(after_colon, colon);
        if (!length_text.length || !all_digits(length_text))
            return false;
        uint32_t length = 0;
        if (!slice_u32(length_text, &length))
            return false;
        struct slice identity_and_after = slice_from(after_colon, colon + 1);
        if (length > identity_and_after.length)
            return false;
        struct slice identity = slice_to(identity_and_after, length);
        rest = slice_from(identity_and_after, length);
        bool skip = all_digits(identity);
        if (!skip && identity.length > 1 && (identity.at[0] == 'u' || identity.at[0] == 's'))
            skip = all_digits(slice_from(identity, 1));
        if (skip)
            continue;
        struct slice stripped = identity;
        if (stripped.length && stripped.at[0] == 'd') {
            struct slice after_d = slice_from(stripped, 1);
            uint32_t digits = leading_digits(after_d);
            if (digits && digits < after_d.length && after_d.at[digits] == ':')
                stripped = slice_from(after_d, digits + 1);
        }
        struct slice key = stripped;
        if (slice_starts(stripped, TEXT("s:")))
            key = json_print(json_text(slice_from(stripped, 2)));
        else if (slice_starts(stripped, TEXT("n:"))) {
            struct slice num = slice_from(stripped, 2);
            double number = 0;
            if (slice_f64(num, &number))
                key = format("{}", number == 0 ? 0.0 : number);
            else
                key = num;
        } else if (slice_starts(stripped, TEXT("b:")))
            key = slice_from(stripped, 2);
        PUSH(keys, key);
    }
    return true;
}

static struct u32_option component_use_last(struct state_session *session, struct slot_id id) {
    const struct core_session *core = state_session_core(session);
    const struct keyed_row *row = core_session_repeated_row(core, id);
    const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
    if (!key || key->kind != KEYED_SCALAR_UTF8)
        return (struct u32_option){};
    const struct plan *plan = session->plan;
    struct u32_list chain = {};
    struct slice_list occurrences = template_occurrences(key->utf8);
    EACH (ident, occurrences) {
        if (ident->length < 2)
            continue;
        struct slice digits = slice_from(*ident, 1);
        if (!digits.length || !all_digits(digits))
            continue;
        uint32_t index = 0;
        if (!slice_u32(digits, &index))
            continue;
        if (ident->at[0] == 'u')
            PUSH(&chain, index);
        else if (ident->at[0] == 's' && index < plan->component_slots.count) {
            uint32_t def = plan->component_slots.at[index].def;
            while (chain.count) {
                uint32_t top = *POP(&chain);
                if (top < plan->component_uses.count && plan->component_uses.at[top].def == def)
                    break;
            }
        }
    }
    return chain.count ? (struct u32_option){true, chain.at[chain.count - 1]} : (struct u32_option){};
}

struct session_mount_finding {
    bool found;
    struct slice error;
    struct session_identity identity;
    uint32_t site;
};

static struct session_mount_finding mount_of_node(struct session_state *state, uint32_t node,
                                                  struct slice source_revision) {
    struct session_mount_finding result = {};
    struct state_session_ref_slot_id_pair_option mounted =
        core_engine_core_engine_mounted_node(state->engine, node);
    if (!mounted.some)
        return result;
    struct state_session *session = mounted.value.first;
    struct slot_id slot = mounted.value.second;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&state->engine->view.sites, state_session_core(session), slot);
    if (!site.some || site.value.second.declaration == VIEW)
        return result;
    uint32_t declaration = site.value.second.declaration;
#if EXACT_ENGINE_DEVELOPMENT
    struct dev_state *dev = state->engine->inspect.dev;
#else
    void *dev = nullptr;
#endif
    if (!dev || !dev->locations) {
        result.error = TEXT("node has no authored site; open a development build");
        return result;
    }
    const struct development_location *location = u8_u64_pair_development_location_map_get(
        dev->locations->table.entries, (struct u8_u64_pair){0, declaration});
    if (!location) {
        result.error = TEXT("node has no authored site; open a development build");
        return result;
    }
    struct session_identity identity = {};
    identity.place.file = location->path;
    identity.place.start = location->range.at[0];
    identity.place.end = location->range.at[1];
    identity.revision = source_revision;
    identity.has_node = true;
    identity.node = node;
    struct reader_projection reader = state_session_reader(session);
    const struct core_session *core = state_session_core(session);
    const struct keyed_row *row = core_session_repeated_row(core, slot);
    const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
    if (key && key->kind == KEYED_SCALAR_UTF8)
        parse_core_row_keys(key->utf8, &identity.keys);
    struct text_node_option text_node = reader_projection_get(&reader, slot);
    if (text_node.some) {
        struct slice_option test_id = {};
        struct core_fault fault = {};
        if (properties_properties_owned(&text_node.value.properties, STRING_PROPERTY_TEST_ID,
                                        &test_id, &fault)
            && test_id.some) {
            identity.has_test_id = true;
            identity.test_id = test_id.value;
        }
    }
    struct u32_option use = component_use_last(session, slot);
    if (use.some) {
        identity.has_use = true;
        identity.use_id = use.value;
    }
    result.found = true;
    result.identity = identity;
    result.site = declaration;
    return result;
}

static bool identity_same(const struct session_identity *first,
                          const struct session_identity *second) {
    return slice_equal(first->place.file, second->place.file)
           && first->place.start == second->place.start
           && first->place.end == second->place.end && first->has_use == second->has_use
           && first->use_id == second->use_id && slice_equal(first->revision, second->revision)
           && slice_list_equal(first->keys, second->keys)
           && first->has_node == second->has_node && first->node == second->node
           && first->has_test_id == second->has_test_id
           && slice_equal(first->test_id, second->test_id);
}

static struct json selection_absent(struct slice reason) {
    return OBJECT({TEXT("reason"), json_text(reason)});
}

static struct json selection_selected_json(struct session_state *state,
                                           const struct session_identity *identity,
                                           uint32_t site, struct slice graph_revision) {
    struct json node = json_object();
    json_set(&node, TEXT("site"), json_u64(site));
    if (identity->has_use)
        json_set(&node, TEXT("use_id"), json_u64(identity->use_id));
    json_set(&node, TEXT("keys"), json_texts(identity->keys));
    json_set(&node, TEXT("node"), identity->has_node ? json_u64(identity->node) : json_null());
    json_set(&node, TEXT("test_id"),
             identity->has_test_id ? json_text(identity->test_id) : json_null());
    struct json place = OBJECT({TEXT("file"), json_text(identity->place.file)},
                               {TEXT("start"), json_u64(identity->place.start)},
                               {TEXT("end"), json_u64(identity->place.end)});
    return OBJECT({TEXT("node"), node},
                  {TEXT("place"), place},
                  {TEXT("source_revision"), json_text(graph_revision)},
                  {TEXT("presented_revision"), json_u64(state->seen_presented)});
}

static bool target_node(struct session_state *state, const struct json *target, uint32_t *node,
                        bool *found, struct slice *error) {
    *found = false;
    if (!target || target->kind != JSON_OBJECT) {
        *error = TEXT("invalid selection target");
        return false;
    }
    const struct json *test_id = json_get(target, TEXT("test_id"));
    if (test_id && test_id->kind == JSON_STRING) {
        struct api_question question = {.kind = API_QUESTION_FIND,
                                        .find = {.test_id = test_id->string}};
        struct answered answer = {};
        enum verdict verdict = VERDICT_ACCEPTED;
        if (!core_engine_core_engine_sync(state->engine, question, &answer, &verdict))
            return true;
        if (answer.kind == ANSWERED_NODE && answer.node.some) {
            *node = answer.node.value;
            *found = true;
        }
        return true;
    }
    const struct json *number = json_get(target, TEXT("node"));
    if (number
        && (number->kind == JSON_UNSIGNED
            || (number->kind == JSON_SIGNED && number->negative >= 0))) {
        *node = (uint32_t)(number->kind == JSON_UNSIGNED ? number->whole
                                                         : (uint64_t)number->negative);
        *found = true;
        return true;
    }
    return true;
}

static bool select_current(struct session_state *state, struct json *selection,
                           struct slice *error) {
    if (!state->selection.count || !state->selection.at[state->selection.count - 1].has_mount) {
        *selection = session_json_selection_unselected();
        return true;
    }
    struct session_identity identity = state->selection.at[state->selection.count - 1].mount;
    struct session_authored sources = {};
    if (!load_authored(state, &sources, error))
        return false;
    if (!slice_is(identity.place.file, "app.contract")) {
        *selection = OBJECT({TEXT("reason"), json_text(TEXT("selection.stale"))},
                            {TEXT("file"), json_text(identity.place.file)},
                            {TEXT("from_revision"), json_text(identity.revision)},
                            {TEXT("to_revision"), json_text(TEXT("missing"))});
        return true;
    }
    if (!slice_equal(identity.revision, sources.file_revision)) {
        *selection = OBJECT({TEXT("reason"), json_text(TEXT("selection.stale"))},
                            {TEXT("file"), json_text(identity.place.file)},
                            {TEXT("from_revision"), json_text(identity.revision)},
                            {TEXT("to_revision"), json_text(sources.file_revision)});
        return true;
    }
    if (!identity.has_node) {
        *selection = selection_absent(TEXT("not_mounted"));
        return true;
    }
    struct session_mount_finding found =
        mount_of_node(state, identity.node, sources.file_revision);
    if (found.error.length || !found.found
        || !slice_equal(found.identity.place.file, identity.place.file)
        || found.identity.place.start != identity.place.start
        || found.identity.place.end != identity.place.end
        || !slice_list_equal(found.identity.keys, identity.keys)) {
        *selection = selection_absent(TEXT("not_mounted"));
        return true;
    }
    *selection = selection_selected_json(state, &identity, found.site, sources.graph_revision);
    return true;
}

bool session_state_select_query(struct session_state *state, const struct json *query,
                         struct json *selection, struct slice *error) {
    if (!query) {
        *error = TEXT("missing field `query`");
        return false;
    }
    if (query->kind == JSON_STRING) {
        if (slice_is(query->string, "current"))
            return select_current(state, selection, error);
        if (slice_is(query->string, "deselect")) {
            if (state->selection.count
                && state->selection.at[state->selection.count - 1].has_mount) {
                struct session_identity empty = {};
                session_state_selection_push(state, state->journal.count, state->between.count, false, empty);
            }
            *selection = session_json_selection_unselected();
            return true;
        }
        *error = format("unknown selection query `{}`", query->string);
        return false;
    }
    if (query->kind != JSON_OBJECT || query->object.count != 1) {
        *error = TEXT("invalid selection query");
        return false;
    }
    if (!slice_is(query->object.at[0].key, "select")) {
        *error = TEXT("invalid selection query");
        return false;
    }
    struct session_authored sources = {};
    if (!load_authored(state, &sources, error))
        return false;
    while (core_engine_core_engine_run(state->engine) != VERDICT_IDLE) {
    }
    session_state_absorb(state, false, 0, (struct api_reply){});
    if (!state->engine->inspect.dev
#if EXACT_ENGINE_DEVELOPMENT
        || !state->engine->inspect.dev->locations
#endif
    ) {
        *selection = selection_absent(TEXT("not_mounted"));
        return true;
    }
    uint32_t node = 0;
    bool found_target = false;
    if (!target_node(state, &query->object.at[0].value, &node, &found_target, error))
        return false;
    if (!found_target) {
        *selection = selection_absent(TEXT("not_mounted"));
        return true;
    }
    struct session_mount_finding found = mount_of_node(state, node, sources.file_revision);
    if (found.error.length) {
        *error = found.error;
        return false;
    }
    if (!found.found) {
        *selection = selection_absent(TEXT("not_mounted"));
        return true;
    }
    struct session_identity identity = found.identity;
    if (!slice_is(identity.place.file, "app.contract")) {
        *error = format("{} has no authored source; reopen the app", identity.place.file);
        return false;
    }
    identity.revision = sources.file_revision;
    bool remember = !state->selection.count
                    || !state->selection.at[state->selection.count - 1].has_mount
                    || !identity_same(&state->selection.at[state->selection.count - 1].mount,
                                      &identity);
    if (remember)
        session_state_selection_push(state, state->journal.count, state->between.count, true, identity);
    *selection = selection_selected_json(state, &identity, found.site, sources.graph_revision);
    return true;
}

