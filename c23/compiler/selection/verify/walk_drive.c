// Source-to-source port of session/verify/src/walk.rs (LLP 1196 D1a).
// verify_key_observe is supplied by key.c after verify-key-port.inc and its private helpers.
struct verify_drive_result {
    bool ok;
    struct core_engine_core_engine *engine;
    bool refused_open;
    struct slice error;
    struct slice checkpoint;
    struct verify_observed observed;
    struct verify_canonical_state exact;
    struct verify_projection_result projection;
    struct verify_release released;
    struct slice declined_last;
};

static enum verdict verify_post(struct core_engine_core_engine *engine, struct verify_input input) {
    struct api_event event = {};
    switch (input.kind) {
    case VINPUT_PRESS:
        event.kind = API_EVENT_PRESS;
        event.press.node = input.node;
        break;
    case VINPUT_SCROLL:
        event.kind = API_EVENT_SCROLL;
        event.scroll.node = input.node;
        event.scroll.motion.kind = SCROLL_MOTION_END;
        break;
    case VINPUT_BACK:
        event.kind = API_EVENT_BACK;
        break;
    case VINPUT_TIMER:
        event.kind = API_EVENT_CLOCK;
        event.clock.by_ms = (struct f64_option){true, input.by_ms};
        break;
    case VINPUT_OPEN:
        return VERDICT_APP_REFUSED;
    }
    enum verdict verdict = core_engine_core_engine_post(engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(engine);
    return verdict;
}

static bool verify_drive_engine_opts(struct verify_app *app, struct verify_world *world,
                                     struct core_engine_core_engine *engine,
                                     struct verify_collection_engine *collection,
                                     struct slice_list *unanswered,
                                     const struct verify_input_list *path,
                                     struct verify_release *released, bool observe,
                                     struct verify_settle_opts opts, bool allow_refused,
                                     struct verify_drive_result *result, struct slice *error) {
    *result = (struct verify_drive_result){.ok = true, .engine = engine, .released = *released};
    verify_world_reset(world);
    for (uint32_t i = 0; i < path->count; i++) {
        const struct verify_input *input = &path->at[i];
        if (input->kind == VINPUT_OPEN) {
            struct slice opened = {};
            struct model_refusal refusal = {};
            if (collection ? !verify_collection_engine_open(collection, input->url, error)
                           : !core_engine_core_engine_open(engine, input->url, &opened, &refusal)) {
                result->ok = false;
                result->refused_open = true;
                result->error = collection ? *error
                                           : format("{}: {}", refusal.detail, refusal.fix);
                return true;
            }
            released->latest.count = 0;
            released->calls.latest.count = 0;
            if (!verify_settle_with(world, engine, collection, released, unanswered, &opts, error))
                return false;
            continue;
        }
        uint64_t turn_start = core_engine_core_engine_next_turn_index(engine);
        enum verdict verdict = verify_post(engine, *input);
        struct api_turn_list turns = core_engine_core_engine_turns(engine, turn_start);
        bool turned_accepted = turns.count && turns.at[0].verdict == VERDICT_ACCEPTED;
        struct slice declined = {};
        if (verdict != VERDICT_ACCEPTED || !turned_accepted) {
            struct slice turned = turns.count
                                      ? format("Some({})", session_verdict_debug(turns.at[0].verdict))
                                      : TEXT("None");
            struct slice why = format("{}, turn {}", session_verdict_debug(verdict), turned);
            if (turns.count && engine->inspect.dev) {
                const struct development_detail *detail = u64_development_detail_map_get(
                    engine->inspect.dev->details, turns.at[0].index);
                if (detail && detail->refusal.some)
                    why = format("{}, {}", turned, detail->refusal.value);
            }
            declined = format("`{}` was not accepted: {}", verify_input_text(input), why);
        }
        released->latest.count = 0;
        released->calls.latest.count = 0;
        if (!verify_settle_with(world, engine, collection, released, unanswered, &opts, error))
            return false;
        if (declined.length) {
            if (allow_refused) {
                if (i + 1 == path->count)
                    result->declined_last = declined;
                continue;
            }
            if (i + 1 < path->count) {
                *error = format("the replay diverged: {}", declined);
                return false;
            }
            result->ok = false;
            result->error = declined;
            return true;
        }
    }
    result->released = *released;
    if (observe) {
        struct api_viewport viewport = {390, 844, 17};
        (void)core_engine_core_engine_resize(engine, viewport);
        verify_key_observe(engine, app->plan, core_engine_core_engine_url(engine), world, released,
                           &result->observed);
        struct verify_write *writes = nullptr;
        uint32_t write_count = 0;
        verify_engine_writes(engine, &writes, &write_count);
        for (uint32_t i = 0; i < write_count; i++)
            PUSH(&result->observed.writes, writes[i]);
        result->checkpoint =
            format("{}.{:016x}", core_engine_core_engine_next_turn_index(engine),
                   result->observed.key);
        if (app->exact_state) {
            struct builder canonical = {};
            result->projection = verify_engine_state(engine, &canonical);
            struct u8_list provider_bytes = {};
            bool provider_present = verify_world_state_key(world, &provider_bytes);
            struct slice provider_key = provider_present
                                            ? (struct slice){(const char *)provider_bytes.at,
                                                             provider_bytes.count}
                                            : (struct slice){};
            result->exact = verify_canonical_state_from_core(
                engine, result->projection, built(&canonical), provider_present, provider_key, false);
            if (result->exact.status == VERIFY_PROJECTION_ERROR) {
                *error = result->exact.error.length
                             ? result->exact.error
                             : TEXT("exact-state projection failed without a diagnostic");
                return false;
            }
        }
    }
    return true;
}

static bool verify_drive_engine(struct verify_app *app, struct verify_world *world,
                                struct core_engine_core_engine *engine,
                                struct verify_collection_engine *collection,
                                struct slice_list *unanswered,
                                const struct verify_input_list *path,
                                struct verify_release *released, bool observe,
                                struct verify_drive_result *result, struct slice *error) {
    return verify_drive_engine_opts(app, world, engine, collection, unanswered, path, released,
                                    observe, (struct verify_settle_opts){}, app->exact_state, result,
                                    error);
}

static bool verify_drive(struct verify_app *app, struct verify_world *world,
                         struct slice_list *unanswered, const struct verify_input_list *path,
                         struct verify_drive_result *result, struct slice *error) {
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(app, &engine, &collection, error))
        return false;
    struct verify_release released = {};
    if (!verify_drive_engine(app, world, engine, collection, unanswered, path, &released, true,
                             result, error))
        return false;
    return true;
}
