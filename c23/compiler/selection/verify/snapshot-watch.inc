struct verify_snapshot_watch_context {
    const struct verify_app *app;
    const struct watch_entry *watch;
};

static struct u32_option verify_watch_persist(const struct plan *plan, struct slice name) {
    EACH (slot, plan->slots)
        if (slot->persist && !slot->owner.some && slice_equal(plan_str(plan, slot->name), name))
            return (struct u32_option){true, (uint32_t)(slot - plan->slots.at)};
    return (struct u32_option){};
}

static bool verify_snapshot_watch_compile(void *context, struct compile_cx *cx,
                                          struct port_compiled *compiled,
                                          struct compile_error_list *errors) {
    struct verify_snapshot_watch_context *request = context;
    const struct verify_app *app = request->app;
    const struct watch_entry *watch = request->watch;
    struct slice path = path_join(app->app, watch->source);
    struct ast_file file = {};
    struct sources_sources sources = {};
    if (app->map->sources && app->map->sources->admitted_watch) {
        const struct ast_file_sources_sources_pair_compile_error_list_result *admitted =
            app->map->sources->admitted_watch;
        if (!admitted->ok) {
            *errors = admitted->error;
            return false;
        }
        file = ast_file_clone(&admitted->value.first);
        sources = sources_sources_clone(&admitted->value.second);
    } else if (slice_is(watch->source, "app.contract") && app->map->snapshot_input) {
        file = ast_file_clone(&app->map->snapshot_input->second);
        sources = sources_sources_clone(app->map->sources);
    } else {
        struct slice source = {};
        struct file_error read = {};
        if (!file_read_text(path, &source, &read)) {
            PUSH(errors, ((struct compile_error){.pass = TEXT("use"),
                                                 .id = TEXT("contract-unreadable"),
                                                 .message = read.text,
                                                 .file = {true, path}}));
            return false;
        }
        struct ast_file_sources_sources_pair loaded = {};
        TRY(sources_load(path, source, app->app, &loaded, errors));
        file = loaded.first;
        sources = loaded.second;
    }

    if (!file.components.count
        || !slice_equal(file.components.at[0].name, watch->component)) {
        PUSH(errors, ((struct compile_error){
                         .pass = TEXT("watch"),
                         .id = TEXT("watch-component"),
                         .message = format("app.json's watch.component is `{}`, which is not the first component of {}; make it the first, or name the first",
                                           watch->component, watch->source),
                         .file = {true, path},
                     }));
        return false;
    }

    sources.watch_entry = true;
    struct refused_refused refused = {};
    struct lowered_plan_source_map_option_pair lowered = {};
    struct compile_error_list compile_errors = {};
    struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple options = {
        {.kind = CAPTURE_SITES_VERIFICATION}, true, PROFILE_WEB, false, COMPONENT_TIER_DEFS, {}};
    if (!lowered_compile_loaded_lowered(cx, path, app->app, file, sources, options, nullptr,
                                        &refused, &lowered, &compile_errors)) {
        *errors = compile_errors;
        if (!errors->count)
            *errors = refused.errors;
        return false;
    }
    if (lowered.first.kind != LOWERED_PLAN_ORDINARY) {
        PUSH(errors, ((struct compile_error){.pass = TEXT("watch"),
                                             .id = TEXT("watch-collection"),
                                             .message = TEXT("watch entries cannot declare collections"),
                                             .file = {true, path}}));
        return false;
    }
    struct plan watch_plan = lowered.first.ordinary;

    if (watch->sync.count) {
        struct slice phone_path = path_join(app->app, TEXT("app.contract"));
        struct slice phone_source = {};
        struct file_error phone_read = {};
        if (!file_read_text(phone_path, &phone_source, &phone_read)) {
            PUSH(errors, ((struct compile_error){.pass = TEXT("use"),
                                                 .id = TEXT("contract-unreadable"),
                                                 .message = phone_read.text,
                                                 .file = {true, phone_path}}));
            return false;
        }
        struct port_compiled phone_compiled = {};
        struct compile_error_list phone_errors = {};
        if (!lowered_compile_mapped_in(cx, phone_path, phone_source, false, &phone_compiled,
                                       &phone_errors)) {
            *errors = phone_errors;
            return false;
        }
        if (phone_compiled.kind != PORT_COMPILED_ORDINARY) {
            PUSH(errors, ((struct compile_error){.pass = TEXT("watch"),
                                                 .id = TEXT("watch-sync"),
                                                 .message = TEXT("watch.sync cannot be checked against a collection app"),
                                                 .file = {true, path_join(app->app, TEXT("app.json"))}}));
            return false;
        }
        const struct plan phone = phone_compiled.ordinary.first;
        EACH (item, watch->sync) {
            struct slice name = *item;
            struct u32_option sent = verify_watch_persist(&phone, name);
            struct u32_option received = verify_watch_persist(&watch_plan, name);
            if (!sent.some || !received.some) {
                if (!sent.some)
                    PUSH(errors, ((struct compile_error){
                                     .pass = TEXT("watch"),
                                     .id = TEXT("watch-sync"),
                                     .message = format("watch.sync names `{}`, which is not a root `persist` state of the phone entry; declare `state {} = ... persist` there",
                                                       name, name),
                                     .file = {true, path_join(app->app, TEXT("app.json"))}}));
                if (!received.some)
                    PUSH(errors, ((struct compile_error){
                                     .pass = TEXT("watch"),
                                     .id = TEXT("watch-sync"),
                                     .message = format("watch.sync names `{}`, which is not a root `persist` state of the watch entry; declare `state {} = ... persist` there",
                                                       name, name),
                                     .file = {true, path_join(app->app, TEXT("app.json"))}}));
                continue;
            }
            const struct slots_row *phone_slot = &phone.slots.at[sent.value];
            const struct slots_row *watch_slot = &watch_plan.slots.at[received.value];
            if (!terminal_reload_types_compatible(&phone, phone_slot->ty, &watch_plan,
                                                   watch_slot->ty)
                || !u32_option_equal(plan_list_maximum(&phone, phone_slot->ty),
                                     plan_list_maximum(&watch_plan, watch_slot->ty))) {
                PUSH(errors, ((struct compile_error){
                                 .pass = TEXT("watch"),
                                 .id = TEXT("watch-sync"),
                                 .message = format("watch.sync names `{}`, whose type differs between the phone and watch entries; declare it with one type",
                                                   name),
                                 .file = {true, path_join(app->app, TEXT("app.json"))}}));
            }
            for (uint32_t j = 0; j < watch_plan.actions.count; j++) {
                const struct actions_row *action = &watch_plan.actions.at[j];
                for (uint32_t k = 0; k < action->writes.len; k++) {
                    const struct writes_row *write =
                        &watch_plan.writes.at[action->writes.start + k];
                    if (write->slot == received.value) {
                        PUSH(errors, ((struct compile_error){
                                         .pass = TEXT("watch"),
                                         .id = TEXT("watch-sync"),
                                         .message = format("the watch's action `{}` writes `{}`, which the phone sends; copy it to a state of the watch's own",
                                                           plan_str(&watch_plan, action->name), name),
                                         .file = {true, path_join(app->app, TEXT("app.json"))}}));
                        break;
                    }
                }
            }
        }
        if (errors->count)
            return false;
    }

    watch_plan.app_id = app->map->sources->manifest.value.id;
    compiled->kind = PORT_COMPILED_ORDINARY;
    compiled->ordinary.first = watch_plan;
    if (lowered.second.some)
        compiled->ordinary.second = lowered.second.value;
    return true;
}

static bool verify_snapshot_watch(const struct verify_app *app, const struct watch_entry *watch,
                                  struct plan *out, struct source_map *map, struct slice *error) {
    struct compile_session session = compile_session_for_target((struct slice_option){});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    struct verify_snapshot_watch_context context = {.app = app, .watch = watch};
    if (!compile_session_with_cx_port_compiled_compile_error_list_result(
            &session, verify_snapshot_watch_compile, &context, &compiled, &errors)) {
        *error = compile_errors_text(errors);
        return false;
    }
    *out = compiled.ordinary.first;
    *map = compiled.ordinary.second;
    return true;
}
