// session/src/cli.rs and session/src/test_driver.rs
static struct cli_outcome verb_wait(const struct cli_session_params *params) {
    int64_t within_value = 0;
    uint64_t within_ms = arg_int(params, TEXT("within"), &within_value) && within_value > 0
                             ? (uint64_t)within_value
                             : 0;
    const struct json *shows = arg_get(params, TEXT("shows"));
    int64_t settled_value = 0;
    bool has_settled = arg_int(params, TEXT("settled"), &settled_value);
    const struct json *state = arg_get(params, TEXT("state"));
    bool presented = argv_flag(params, TEXT("presented"));
    if (state) {
        // The condition compiler is not ported yet; its refusals arrive before any attach.
        return refused_one(explained(&SESSION_REFUSED, TEXT("the condition could not be read")));
    }
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_target && !shows && !has_settled && !state && !presented && !params->has_host) {
        struct json op = json_object();
        json_set(&op, TEXT("handle"), json_text(params->target));
        json_set(&op, TEXT("within_ms"), json_u64(within_ms));
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("wait_handle"), op);
        struct json payload = {};
        ok = call_variant(&client, wrapped, TEXT("open_done"), &payload, &diagnostic);
        if (ok) {
            const struct json *result = json_get(&payload, TEXT("result"));
            const struct json *findings = json_get(&payload, TEXT("findings"));
            bool refused = (!result || result->kind == JSON_NULL)
                           && findings && findings->kind == JSON_ARRAY && findings->array.count;
            outcome.result = refused ? OBJECT({TEXT("checkpoint"), json_text(client.checkpoint)})
                                     : (result ? *result : json_null());
            outcome.text = member_text(&payload, TEXT("text"));
            if (findings && findings->kind == JSON_ARRAY)
                outcome.findings = findings->array;
        }
        return outcome_or_refused(&client, ok, outcome, diagnostic);
    }
    struct json until = {};
    if (presented) {
        uint64_t revision = 0;
        bool has_revision = params->has_target && slice_u64(params->target, &revision);
        if (params->has_target && !has_revision)
            return conflicting(TEXT("a presented revision must be a non-negative integer"));
        struct json inner = json_object();
        json_set(&inner, TEXT("presented"), has_revision ? json_u64(revision) : json_null());
        until = inner;
    } else if (shows && shows->kind == JSON_STRING && params->has_target) {
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("text"), json_text(shows->string));
        struct json inner = json_object();
        json_set(&inner, TEXT("shows"), fields);
        until = inner;
    } else if (!params->has_target && has_settled) {
        struct json inner = json_object();
        json_set(&inner, TEXT("settled"), json_u64((uint64_t)settled_value));
        until = inner;
    } else
        return conflicting(TEXT("give `--state`, `--presented`, a test id with `--shows`, `--settled`, or a handle"));
    struct json op = json_object();
    json_set(&op, TEXT("until"), until);
    json_set(&op, TEXT("within_ms"), json_u64(within_ms));
    if (params->has_host)
        json_set(&op, TEXT("host"), json_text(params->host));
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("wait"), op);
    struct json payload = {};
    ok = call_variant(&client, wrapped, TEXT("held"), &payload, &diagnostic);
    if (ok) {
        struct slice held = payload.kind == JSON_STRING ? payload.string : (struct slice){};
        struct json result = json_object();
        json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
        json_set(&result, TEXT("held"), payload);
        outcome = cli_outcome_new(result, format("{}\n", held));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_press(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json record = json_object();
        json_set(&record, TEXT("press"), json_text(params->target));
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        uint32_t node = 0;
        ok = find_node(&client, params->target, &node, &diagnostic);
        if (ok) {
            struct json event = json_object();
            json_set(&event, TEXT("node"), json_u64(node));
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("Press"), event);
            ok = input_event(&client, wrapped, false, false, (struct slice){}, &outcome, &diagnostic);
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_type(const struct cli_session_params *params) {
    struct slice text = arg_text(params, TEXT("text"));
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("text"), json_text(text));
        struct json record = json_object();
        json_set(&record, TEXT("type"), fields);
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        uint32_t node = 0;
        ok = find_node(&client, params->target, &node, &diagnostic);
        if (ok) {
            struct json event = json_object();
            json_set(&event, TEXT("node"), json_u64(node));
            json_set(&event, TEXT("text"), json_text(text));
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("Text"), event);
            ok = input_event(&client, wrapped, false, false, (struct slice){}, &outcome, &diagnostic);
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_back(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = params->has_host
                  ? step(&client, params->host, json_text(TEXT("back")), &outcome, &diagnostic)
                  : input_event(&client, json_text(TEXT("Back")), false, false, (struct slice){},
                                &outcome, &diagnostic);
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static bool parse_pixels(struct slice text, double *out) {
    struct slice trimmed = slice_trim(text);
    if (!trimmed.length)
        return false;
    char *end = nullptr;
    double value = strtod(trimmed.at, &end);
    // The slice is not NUL-terminated; strtod reads into the following bytes, so verify the
    // whole slice was consumed by length instead.
    if (end != trimmed.at + trimmed.length) {
        // Reparse with a bounded copy.
        char buffer[64];
        if (trimmed.length >= sizeof buffer)
            return false;
        memcpy(buffer, trimmed.at, trimmed.length);
        buffer[trimmed.length] = '\0';
        char *again = nullptr;
        value = strtod(buffer, &again);
        if (!again || *again)
            return false;
    }
    if (!(value == value) || value == __builtin_huge_val() || value == -__builtin_huge_val())
        return false;
    *out = value;
    return true;
}

static struct cli_outcome verb_scroll(const struct cli_session_params *params) {
    struct slice usage = TEXT("give `--to start|end|<px>` or `--by <px>`");
    const struct json *to_json = arg_get(params, TEXT("to"));
    const struct json *by_json = arg_get(params, TEXT("by"));
    int64_t drag_ms = 0;
    bool has_drag = arg_int(params, TEXT("drag-ms"), &drag_ms);
    struct slice to = to_json && to_json->kind == JSON_STRING ? to_json->string : (struct slice){};
    bool has_to = to_json && to_json->kind == JSON_STRING;
    double by_px = 0;
    bool has_by = by_json && by_json->kind == JSON_STRING && parse_pixels(by_json->string, &by_px);
    if (has_drag) {
        if (!(params->has_host && slice_is(params->host, "ios") && !has_to && has_by && by_px != 0))
            return conflicting(TEXT("Use `scroll ios <test-id> --by <nonzero distance> --drag-ms <ms>`."));
        struct session_client client = {};
        struct json diagnostic = {};
        if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
            return attach_refused(diagnostic);
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("by"), json_f64(by_px));
        json_set(&fields, TEXT("duration_ms"), json_u64((uint64_t)drag_ms));
        struct json record = json_object();
        json_set(&record, TEXT("drag"), fields);
        struct cli_outcome outcome = {};
        bool ok = step(&client, TEXT("ios"), record, &outcome, &diagnostic);
        return outcome_or_refused(&client, ok, outcome, diagnostic);
    }
    struct json motion = {};
    if (has_to && !by_json && slice_is(to, "start"))
        motion = json_text(TEXT("Start"));
    else if (has_to && !by_json && slice_is(to, "end"))
        motion = json_text(TEXT("End"));
    else if (has_to && !by_json) {
        double px = 0;
        if (!parse_pixels(to, &px))
            return conflicting(usage);
        motion = OBJECT({TEXT("Offset"), json_f64(px)});
    } else if (!has_to && by_json) {
        if (!has_by)
            return conflicting(TEXT("give a finite pixel count with `--by`"));
        motion = OBJECT({TEXT("By"), json_f64(by_px)});
    } else
        return conflicting(usage);
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("motion"), motion);
        struct json record = json_object();
        json_set(&record, TEXT("scroll"), fields);
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        uint32_t node = 0;
        ok = find_node(&client, params->target, &node, &diagnostic);
        if (ok) {
            struct json event = json_object();
            json_set(&event, TEXT("node"), json_u64(node));
            json_set(&event, TEXT("motion"), motion);
            json_set(&event, TEXT("position"), json_null());
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("Scroll"), event);
            ok = input_event(&client, wrapped, false, true, params->target, &outcome, &diagnostic);
            if (!ok)
                json_set(&diagnostic, TEXT("actual"),
                         json_text(format("`{}` must be a scroll container", params->target)));
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_clock(const struct cli_session_params *params) {
    struct slice target = params->has_target ? params->target : (struct slice){};
    bool has_by = false;
    uint64_t by_value = 0;
    if (!slice_is(target, "settle")) {
        if (!slice_starts(target, TEXT("+")) || !slice_u64(slice_from(target, 1), &by_value)
            || by_value > 9007199254740991ULL)
            return conflicting(TEXT("give `+<ms>` or `settle`"));
        has_by = true;
    }
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("by_ms"), has_by ? json_f64((double)by_value) : json_null());
        struct json record = json_object();
        json_set(&record, TEXT("clock"), fields);
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        struct json fields = json_object();
        json_set(&fields, TEXT("by_ms"), has_by ? json_f64((double)by_value) : json_null());
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("Clock"), fields);
        ok = input_event(&client, wrapped, true, false, (struct slice){}, &outcome, &diagnostic);
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static bool unavailable_absence(struct slice reason) {
    return slice_in(reason, "unselected", "not_mounted", "ambiguous", "foreign_publication");
}

static struct slice describe_selection(const struct json *selection) {
    const struct json *mounted = json_get(selection, TEXT("node")) ? selection : nullptr;
    const struct json *reason = json_get(selection, TEXT("reason"));
    if (!mounted) {
        if (!reason || reason->kind != JSON_STRING)
            return (struct slice){};
        struct slice word = reason->string;
        if (unavailable_absence(word))
            return slice_is(word, "unselected")       ? TEXT("no node is selected")
                   : slice_is(word, "not_mounted")    ? TEXT("the authored site is not mounted")
                   : slice_is(word, "ambiguous")      ? TEXT("the authored site is ambiguous")
                                                      : TEXT("the element belongs to another publication");
        struct slice file = member_text(selection, TEXT("file"));
        struct slice changed = slice_is(word, "selection.stale")
                                   ? format("{} changed", file)
                                   : TEXT("the selected component use could not be identified");
        return format("{}: {} from {} to {}; select a mounted declaration", word, changed,
                      member_text(selection, TEXT("from_revision")),
                      member_text(selection, TEXT("to_revision")));
    }
    const struct json *node = json_get(mounted, TEXT("node"));
    struct slice label = member_text(node, TEXT("test_id"));
    if (!label.length) {
        uint64_t number = 0;
        member_u64(node, TEXT("node"), &number);
        label = format("node {}", number);
    }
    const struct json *place = json_get(mounted, TEXT("place"));
    uint64_t place_start = 0, place_end = 0;
    if (place) {
        member_u64(place, TEXT("start"), &place_start);
        member_u64(place, TEXT("end"), &place_end);
    }
    uint64_t presented = 0;
    member_u64(mounted, TEXT("presented_revision"), &presented);
    return format("selected {} at {}:{}..{}, source {}, presented {}", label,
                  member_text(place, TEXT("file")), place_start, place_end,
                  member_text(mounted, TEXT("source_revision")), presented);
}

static struct cli_outcome verb_show(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    struct json_list texts = {};
    struct json selection = {};
    bool has_selection = false;
    if (params->has_host) {
        struct json answered = {};
        ok = on_record(&client, params->host,
                       OBJECT({TEXT("texts"), json_text(params->target)}), &answered, &diagnostic);
        if (ok) {
            const struct json *list = variant_payload(&answered, TEXT("texts"));
            if (list && list->kind == JSON_ARRAY)
                texts = list->array;
            if (!texts.count && params->has_target) {
                diagnostic = explained(&SESSION_NO_TARGET,
                                       format("no node has test id `{}`", params->target));
                return acted_refused(&client, diagnostic);
            }
            if (!slice_is(params->host, "ios")) {
                struct json query = json_object();
                json_set(&query, TEXT("host"), json_text(params->host));
                json_set(&query, TEXT("query"), json_text(TEXT("current")));
                struct json wrapped = json_object();
                json_set(&wrapped, TEXT("selection"), query);
                struct json payload = {};
                ok = call_variant(&client, wrapped, TEXT("selection"), &payload, &diagnostic);
                if (ok) {
                    const struct json *result = variant_payload(&payload, TEXT("Ok"));
                    if (result) {
                        selection = *result;
                        has_selection = true;
                    } else {
                        const struct json *err = variant_payload(&payload, TEXT("Err"));
                        diagnostic = explained(&SESSION_REFUSED,
                                               err && err->kind == JSON_STRING ? err->string
                                                                                : (struct slice){});
                        ok = false;
                    }
                }
            }
        }
    } else {
        struct json payload = {};
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("show"), params->has_target ? json_text(params->target) : json_null());
        ok = call_variant(&client, wrapped, TEXT("shown"), &payload, &diagnostic);
        if (ok) {
            const struct json *err = variant_payload(&payload, TEXT("Err"));
            if (err) {
                diagnostic = explained(&SESSION_REFUSED,
                                       err->kind == JSON_STRING ? err->string : (struct slice){});
                return acted_refused(&client, diagnostic);
            }
            const struct json *pair = variant_payload(&payload, TEXT("Ok"));
            if (!pair || pair->kind == JSON_NULL) {
                diagnostic = explained(&SESSION_NO_TARGET,
                                       format("no node has test id `{}`", params->target));
                return acted_refused(&client, diagnostic);
            }
            if (pair->kind == JSON_ARRAY && pair->array.count == 2) {
                if (pair->array.at[0].kind == JSON_ARRAY)
                    texts = pair->array.at[0].array;
                selection = pair->array.at[1];
                has_selection = true;
                ok = true;
            }
        }
    }
    if (ok) {
        struct builder text = {};
        for (uint32_t i = 0; i < texts.count; i++) {
            if (i)
                put_byte(&text, '\n');
            if (texts.at[i].kind == JSON_STRING)
                put(&text, texts.at[i].string);
        }
        put_byte(&text, '\n');
        struct json result = json_object();
        json_set(&result, TEXT("target"), json_text(params->target));
        json_set(&result, TEXT("texts"), json_array(texts));
        if (has_selection) {
            bool unselected =
                slice_is(member_text(&selection, TEXT("reason")), "unselected") && !json_get(&selection, TEXT("node"));
            if (!unselected) {
                struct slice described = describe_selection(&selection);
                if (described.length) {
                    put(&text, described);
                    put_byte(&text, '\n');
                }
            }
            json_set(&result, TEXT("selection"), selection);
        }
        json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
        outcome = cli_outcome_new(result, built(&text));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}
