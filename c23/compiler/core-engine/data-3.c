// engine/core-engine/src/data.rs
#include "core-engine.h"

static enum verdict core_engine_core_engine_invalid_reply(struct core_engine_core_engine *self,
                                                          const struct data_capability *_cap,
                                                          struct slice why);

// The answer that changes nothing and writes nothing.
static struct verdict_api_write_list_pair land_empty(enum verdict verdict) {
    return (struct verdict_api_write_list_pair){verdict, {}};
}

// The reply's time: the sample it was given, else the engine's clock.
static struct f64_option land_reply_now(struct core_engine_core_engine *self, struct f64_option sampled_now) {
    if (sampled_now.some || !self->timing.clock)
        return sampled_now;
    return (struct f64_option){true, self->timing.clock(self->timing.clock_context)};
}

struct land_clock {
    struct core_engine_core_engine *self;
    struct f64_option sampled_now;
};

static struct f64_option land_clock_sample(void *context) {
    struct land_clock *clock = context;
    return land_reply_now(clock->self, clock->sampled_now);
}

// The Debug text of a `[u8]` or `Vec<u8>`: its bytes in decimal.
static void land_put_bytes_debug(struct builder *b, struct u8_list bytes) {
    put(b, TEXT("["));
    for (uint32_t i = 0; i < bytes.count; i++) {
        if (i)
            put(b, TEXT(", "));
        put_format(b, "{}", bytes.at[i]);
    }
    put(b, TEXT("]"));
}

// The Debug text of a `Vec<(String, String)>`.
static void land_put_pairs_debug(struct builder *b, struct slice_slice_pair_list pairs) {
    put(b, TEXT("["));
    for (uint32_t i = 0; i < pairs.count; i++) {
        if (i)
            put(b, TEXT(", "));
        put(b, TEXT("("));
        put_text_debug(b, pairs.at[i].first);
        put(b, TEXT(", "));
        put_text_debug(b, pairs.at[i].second);
        put(b, TEXT(")"));
    }
    put(b, TEXT("]"));
}

static struct slice land_failure_kind_name(enum api_failure_kind kind) {
    switch (kind) {
    case API_FAILURE_KIND_NETWORK:
        return TEXT("Network");
    case API_FAILURE_KIND_TIMEOUT:
        return TEXT("Timeout");
    case API_FAILURE_KIND_REFUSED:
        return TEXT("Refused");
    case API_FAILURE_KIND_STATUS:
        return TEXT("Status");
    case API_FAILURE_KIND_DECODE:
        return TEXT("Decode");
    }
    UNREACHABLE("FailureKind");
}

static struct slice land_call_failure_kind_name(enum api_call_failure_kind kind) {
    switch (kind) {
    case API_CALL_FAILURE_KIND_UNKNOWN_SOURCE:
        return TEXT("UnknownSource");
    case API_CALL_FAILURE_KIND_BAD_ARGUMENTS:
        return TEXT("BadArguments");
    case API_CALL_FAILURE_KIND_UNAVAILABLE:
        return TEXT("Unavailable");
    }
    UNREACHABLE("CallFailureKind");
}

static struct slice land_recovery_name(enum recovery recovery) {
    switch (recovery) {
    case RECOVERY_IDEMPOTENT:
        return TEXT("Idempotent");
    case RECOVERY_UNKNOWN:
        return TEXT("Unknown");
    }
    UNREACHABLE("Recovery");
}

static struct slice land_durable_failure_kind_name(enum durable_failure_kind kind) {
    switch (kind) {
    case DURABLE_FAILURE_KIND_UNAVAILABLE:
        return TEXT("Unavailable");
    case DURABLE_FAILURE_KIND_REFUSED:
        return TEXT("Refused");
    case DURABLE_FAILURE_KIND_ABORTED:
        return TEXT("Aborted");
    case DURABLE_FAILURE_KIND_RECOVERY_REQUIRED:
        return TEXT("RecoveryRequired");
    }
    UNREACHABLE("DurableFailureKind");
}

#if EXACT_CANVAS_DRAW
// The Debug text of a `DrawFailure`.
static void land_draw_failure_debug(struct builder *b, const struct draw_failure *failure) {
    switch (failure->kind) {
    case DRAW_FAILURE_UNKNOWN_SURFACE:
        put(b, TEXT("UnknownSurface("));
        put_text_debug(b, failure->unknown_surface);
        put(b, TEXT(")"));
        break;
    case DRAW_FAILURE_DRAWER:
        put(b, TEXT("Drawer("));
        put_text_debug(b, failure->drawer);
        put(b, TEXT(")"));
        break;
    case DRAW_FAILURE_UNAVAILABLE:
        put(b, TEXT("Unavailable("));
        put_text_debug(b, failure->unavailable);
        put(b, TEXT(")"));
        break;
    case DRAW_FAILURE_FULL:
        put(b, TEXT("Full"));
        break;
    }
}
#endif

// The Debug text of a `Reply`, as `{:?}` writes it.
static struct slice land_reply_debug(const struct api_reply *reply) {
    struct builder b = {};
    switch (reply->kind) {
    case API_REPLY_RESPONSE:
        put(&b, TEXT("Response { status: "));
        put_format(&b, "{}", reply->response.status);
        put(&b, TEXT(", headers: "));
        land_put_pairs_debug(&b, reply->response.headers);
        put(&b, TEXT(", body: "));
        land_put_bytes_debug(&b, reply->response.body);
        put(&b, TEXT(" }"));
        break;
    case API_REPLY_FAILED:
        put(&b, TEXT("Failed { kind: "));
        put(&b, land_failure_kind_name(reply->failed.kind));
        put(&b, TEXT(", message: "));
        put_text_debug(&b, reply->failed.message);
        put(&b, TEXT(" }"));
        break;
    case API_REPLY_CALLED:
        put(&b, TEXT("Called("));
        if (reply->called.ok) {
            put(&b, TEXT("Ok("));
            land_put_bytes_debug(&b, reply->called.value);
            put(&b, TEXT(")"));
        } else {
            put(&b, TEXT("Err(CallFailure { kind: "));
            put(&b, land_call_failure_kind_name(reply->called.error.kind));
            put(&b, TEXT(", message: "));
            put_text_debug(&b, reply->called.error.message);
            put(&b, TEXT(", source_code: "));
            if (reply->called.error.source_code.some) {
                put(&b, TEXT("Some("));
                put_text_debug(&b, reply->called.error.source_code.value);
                put(&b, TEXT(")"));
            } else {
                put(&b, TEXT("None"));
            }
            put(&b, TEXT(" })"));
        }
        put(&b, TEXT(")"));
        break;
    case API_REPLY_DURABLE:
        put(&b, TEXT("Durable(DurableCompletion { operation: "));
        put_format(&b, "{}", reply->durable.operation);
        put(&b, TEXT(", attempt: "));
        put_format(&b, "{}", reply->durable.attempt);
        put(&b, TEXT(", recovery: "));
        put(&b, land_recovery_name(reply->durable.recovery));
        put(&b, TEXT(", outcome: "));
        if (reply->durable.outcome.ok) {
            put(&b, TEXT("Ok("));
            land_put_bytes_debug(&b, reply->durable.outcome.value);
            put(&b, TEXT(")"));
        } else {
            put(&b, TEXT("Err(DurableFailure { kind: "));
            put(&b, land_durable_failure_kind_name(reply->durable.outcome.error.kind));
            put(&b, TEXT(", message: "));
            put_text_debug(&b, reply->durable.outcome.error.message);
            put(&b, TEXT(" })"));
        }
        put(&b, TEXT(" })"));
        break;
#if EXACT_CANVAS_DRAW
    case API_REPLY_DRAWN:
        put(&b, TEXT("Drawn("));
        if (reply->drawn.ok) {
            put(&b, TEXT("Ok(DrawList { lists: ["));
            for (uint32_t i = 0; i < reply->drawn.value.lists.count; i++) {
                if (i)
                    put(&b, TEXT(", "));
                land_put_bytes_debug(&b, reply->drawn.value.lists.at[i]);
            }
            put(&b, TEXT("], wants_frame: "));
            put(&b, reply->drawn.value.wants_frame ? TEXT("true") : TEXT("false"));
            put(&b, TEXT(" })"));
        } else {
            put(&b, TEXT("Err("));
            land_draw_failure_debug(&b, &reply->drawn.error);
            put(&b, TEXT(")"));
        }
        put(&b, TEXT(")"));
        break;
#endif
    }
    return built(&b);
}

// data.rs:1050-1083
void core_engine_core_engine_attach_validators(struct core_engine_core_engine *self,
                                               const struct data_capability *cap,
                                               struct slice_slice_pair_list *headers) {
    if (!self->session.some || !self->kept)
        return;
    struct state_session *session = &self->session.value;
    struct kept_store *store = self->kept;
    struct core_data_target_option target = state_session_work_target(session, cap->record);
    if (!target.some || target.value.kind != CORE_DATA_TARGET_RESOURCE)
        return;
    size_t i = target.value.resource;
    bool has_validator = false;
    EACH (header, *headers) {
        if (slice_equal_ignore_case(header->first, TEXT("if-none-match"))
            || slice_equal_ignore_case(header->first, TEXT("if-modified-since"))) {
            has_validator = true;
            break;
        }
    }
    if (state_session_is_resource_current(session, i) || has_validator)
        return;
    struct plan_value_list_option asked = state_session_resource_asked(session, i);
    if (!asked.some)
        return;
    const struct kept_entry *entry = kept_image_match_entry(&store->image, self->plan, i, asked.value);
    if (!entry)
        return;
    size_t before = headers->count;
    if (entry->etag.some)
        PUSH(headers, {TEXT("If-None-Match"), entry->etag.value});
    if (entry->last_modified.some)
        PUSH(headers, {TEXT("If-Modified-Since"), entry->last_modified.value});
    if (headers->count != before)
        u64_size_u8_x32_pair_map_put(&store->conditional, cap->info.ticket,
                                     (struct size_u8_x32_pair){i, entry->key});
}

// data.rs:1085-1386
struct verdict_api_write_list_pair core_engine_core_engine_land_reply(struct core_engine_core_engine *self,
                                                                      const struct data_capability *cap,
                                                                      struct api_reply_option reply,
                                                                      struct f64_option sampled_now,
                                                                      bool auto_land) {
    struct api_write_list writes = {};
    enum verdict refused_verdict;
    if (!core_engine_core_engine_admit(self, cap, (struct ticket_state_option){}, &refused_verdict))
        return land_empty(refused_verdict);
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_start_password_turn(self);
#endif
    if (!self->session.some)
        return land_empty(VERDICT_STALE_GENERATION);
    struct state_session *session = &self->session.value;
    bool http = state_session_is_http(session, cap->record);
    if (!http) {
        size_t extra = self->calls.keep_finished ? self->calls.settled : 0;
        self->calls.ticket_visits += 1 + extra;
        self->calls.settled += 1;
#if CORE_ENGINE_NAMES_ISSUERS
        u64_str_id_map_remove(&self->calls.issuers, data_capability_ticket(cap), nullptr);
#endif
    }
    state_session_clear_last_write_pcs(session);
    struct core_data_target target = state_session_work_target(session, cap->record).value;
    // A reply that changes nothing on screen still spends its condition.
    struct size_u8_x32_pair cond_kept = {};
    bool has_cond =
        http && self->kept
        && u64_size_u8_x32_pair_map_remove(&self->kept->conditional, cap->info.ticket, &cond_kept);
    struct land_clock clock = {self, sampled_now};
    struct feeds_reading_option reading = {};
    if (!feeds_reading_open(session, cap->record, target, reply.some ? &reply.value : nullptr,
                            land_clock_sample, &clock, &reading, &refused_verdict))
        return land_empty(refused_verdict);
    struct slice_size_option_pair work_source = state_session_work_source(session, target);
    struct slice source = work_source.first;
    struct size_option resource = work_source.second;
    struct slice_option invalid_cause = {};
    struct slice_slice_pair_list resp_headers = {};
    if (reply.some && reply.value.kind == API_REPLY_RESPONSE && http)
        resp_headers = slice_slice_pair_list_clone(reply.value.response.headers);
    bool forbids_keep = http && kept_forbids_keep(resp_headers);
    bool asked = false;
    size_t asked_index = 0;
    struct plan_value_list asked_args = {};
    if (resource.some && http && kept_declared(self->plan, resource.value)) {
        struct plan_value_list_option held = state_session_resource_asked(session, resource.value);
        if (held.some) {
            asked = true;
            asked_index = resource.value;
            asked_args = plan_value_list_clone(held.value);
        }
    }
    bool refused = asked && reply.some && reply.value.kind == API_REPLY_RESPONSE
                   && (reply.value.response.status == 401 || reply.value.response.status == 403);
    struct u8_x32_option resolved_from_304 = {};
    struct plan_value_core_data_failure_result answer = {};
    if (http && reply.some && reply.value.kind == API_REPLY_RESPONSE && reply.value.response.status >= 200
        && reply.value.response.status < 300) {
        answer = state_session_http_answer(session, cap->record, reply.value.response.body);
    } else if (http && reply.some && reply.value.kind == API_REPLY_RESPONSE) {
        uint16_t status = reply.value.response.status;
        bool matched = false;
        struct u8_x32 matched_key = {};
        struct plan_value matched_value = {};
        if (has_cond && status == 304 && asked && asked_index == cond_kept.first) {
            const struct kept_entry *entry =
                kept_image_match_entry(&self->kept->image, self->plan, cond_kept.first, asked_args);
            if (entry && u8_x32_equal(&entry->key, &cond_kept.second)) {
                matched = true;
                matched_key = cond_kept.second;
                matched_value = plan_value_clone(&entry->value);
            }
        }
        if (matched) {
            resolved_from_304 = (struct u8_x32_option){true, matched_key};
            answer = (struct plan_value_core_data_failure_result){.ok = true, .value = matched_value};
        } else {
            const struct fetches_row *row = plan_fetch_named(self->plan, source);
            struct slice origin = plan_str(self->plan, row->origin);
            struct slice reason = {};
            if (self->admitted.links.fetches.some && self->admitted.links.fetches.value.failure)
                reason = self->admitted.links.fetches.value.failure->http_reason(self->plan, row,
                                                                                 reply.value.response.body);
            struct slice message = format("{}: HTTP {} from {}", source, status, origin);
            struct core_data_failure failure = core_data_failure_new(TEXT("error"), message, reason);
            failure.second = refused;
            answer = (struct plan_value_core_data_failure_result){.ok = false, .error = failure};
        }
    } else if (http && reply.some && reply.value.kind == API_REPLY_FAILED) {
        struct slice code = {};
        switch (reply.value.failed.kind) {
        case API_FAILURE_KIND_NETWORK:
            code = TEXT("offline");
            break;
        case API_FAILURE_KIND_TIMEOUT:
            code = TEXT("timeout");
            break;
        case API_FAILURE_KIND_REFUSED:
            code = TEXT("refused");
            break;
        case API_FAILURE_KIND_STATUS:
        case API_FAILURE_KIND_DECODE:
            code = TEXT("error");
            break;
        }
        struct core_data_failure failure = core_data_failure_new(code, reply.value.failed.message, TEXT(""));
        answer = (struct plan_value_core_data_failure_result){.ok = false, .error = failure};
#if CORE_ENGINE_APP_MODULES
    } else if (!http && !reply.some && target.kind == CORE_DATA_TARGET_MUTATION) {
        answer =
            (struct plan_value_core_data_failure_result){.ok = false, .error = core_data_failure_retired()};
#endif
    } else if (!reply.some) {
        return land_empty(VERDICT_REPLY_REFUSED);
    } else if (!http && reply.value.kind == API_REPLY_CALLED && !reply.value.called.ok) {
        struct api_call_failure error = reply.value.called.error;
        struct core_data_failure failure =
            core_data_failure_new(api_call_failure_failure_code(&error), error.message, TEXT(""));
        answer = (struct plan_value_core_data_failure_result){.ok = false, .error = failure};
    } else if (!http && reply.value.kind == API_REPLY_CALLED) {
        struct u8_list bytes = reply.value.called.value;
        uint32_t ty = state_session_call_type(session, cap->record).value;
        struct u64_size_pair_option budget = state_session_call_page_budget(session, cap->record);
        bool decode_ok = true;
        struct plan_value_option decoded = {};
        struct plan_error decode_error = {};
        if (budget.some) {
            // A carrier explains a wrong type in a short string, bare or as a present option. That
            // reason needs no room on the page.
            decode_ok = plan_value_from_bytes_bounded(bytes, budget.value, &decoded, &decode_error);
            if (decode_ok && !decoded.some) {
                decode_ok = plan_value_from_bytes_bounded(bytes, (struct u64_size_pair){1, 512}, &decoded,
                                                          &decode_error);
                if (decode_ok && decoded.some && plan_value_conforms(&decoded.value, self->plan, ty))
                    decoded.some = false;
            }
        } else {
            decode_ok = plan_value_from_bytes(bytes, &decoded.value, &decode_error);
            decoded.some = decode_ok;
        }
        if (decode_ok && !decoded.some) {
            answer = (struct plan_value_core_data_failure_result){.ok = false,
                                                                  .error = core_data_failure_page_limit()};
        } else if (decode_ok && plan_value_conforms(&decoded.value, self->plan, ty)) {
            answer = (struct plan_value_core_data_failure_result){.ok = true, .value = decoded.value};
        } else {
            struct slice seen = {};
            if (!decode_ok) {
                struct builder text = {};
                plan_error_put(&text, &decode_error);
                seen = built(&text);
            } else {
                struct plan_value *v = &decoded.value;
                // A string where none was declared is a carrier's explanation.
                struct slice_option told = {};
                if (v->kind == PLAN_VALUE_OPTION && v->option)
                    told = plan_value_as_str(v->option);
                else
                    told = plan_value_as_str(v);
                const struct types_row *row = plan_type(self->plan, ty);
                bool present = row->elem.some && row->kind == TYPE_KIND_OPTION;
                enum type_kind kind = plan_type(self->plan, present ? row->elem.value : ty)->kind;
                seen = told.some && kind != TYPE_KIND_STRING ? told.value : mismatch(self->plan, v, ty);
            }
            struct slice why = format("{}: the answer does not fit its type: {}", source, seen);
            invalid_cause = (struct slice_option){true, why};
            struct core_data_failure failure = core_data_failure_new(TEXT("shape"), why, TEXT(""));
            answer = (struct plan_value_core_data_failure_result){.ok = false, .error = failure};
        }
    } else {
        struct slice why = {};
        if (!http)
            why = format("{} is an app call; {} is not its answer", source, land_reply_debug(&reply.value));
        else if (reply.value.kind == API_REPLY_CALLED)
            why = TEXT("an app call's answer was delivered to HTTP work");
        else if (reply.value.kind == API_REPLY_DURABLE)
            why = TEXT("a durable completion was delivered to HTTP work");
        else
            why = TEXT("a canvas draw's answer was delivered to HTTP work");
        invalid_cause = (struct slice_option){true, why};
        struct core_data_failure failure = core_data_failure_new(TEXT("error"), why, TEXT(""));
        answer = (struct plan_value_core_data_failure_result){.ok = false, .error = failure};
    }
#if CORE_ENGINE_SSR
    self->reply_failure =
        answer.ok ? (struct core_data_failure_option){}
                  : (struct core_data_failure_option){true, core_data_failure_clone(&answer.error)};
#endif
    if (reading.some) {
        const struct plan_value *answered = answer.ok ? &answer.value : nullptr;
        if (!feeds_reading_decoded(&reading.value, session, cap->record, answered, land_clock_sample, &clock,
                                   &refused_verdict))
            return land_empty(refused_verdict);
    }
    struct plan_value_option value = {};
    if (answer.ok)
        value = (struct plan_value_option){true, plan_value_clone(&answer.value)};
    struct plan_value_option landing = {};
    if (asked) {
        const struct plan_value *decoded_landing = state_session_decoded(session);
        if (decoded_landing)
            landing = (struct plan_value_option){true, plan_value_clone(decoded_landing)};
    }
    struct f64_option now = land_reply_now(self, sampled_now);
    struct delivered receipt = {};
    struct action_fault_u32_event_error_trap fault = {};
    bool delivered_ok =
        auto_land
            ? state_session_deliver_answer_at(session, cap->record, answer, now, &receipt, &fault)
            : state_session_deliver_answer_unlanded(session, cap->record, answer, now, &receipt, &fault);
    if (!delivered_ok) {
        if (state_session_work_state(session, cap->record) == TICKET_STATE_LIVE) {
            if (fault.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE && fault.core.kind == CORE_VERDICT_DOOR)
                return land_empty(fault.core.door == DOOR_VERDICT_SUSPENDED ? VERDICT_SUSPENDED
                                                                            : VERDICT_UNKNOWN_CAPABILITY);
            return land_empty(VERDICT_QUEUE_FULL);
        }
        if (reading.some)
            feeds_reading_settled(&reading.value, session, false);
        if (invalid_cause.some)
            return land_empty(core_engine_core_engine_invalid_reply(self, cap, invalid_cause.value));
        struct refusal_reason_verdict_pair refusal = refusal_reason_delivery((struct u32_option){}, fault);
        PUSH(&self->log.refused, {core_engine_core_engine_recorded(self), refusal.first});
        return land_empty(VERDICT_COMMIT_REFUSED);
    }
    bool committed = value.some && receipt.answer_committed;
    if (reading.some) {
        feeds_reading_settled(&reading.value, session, committed);
    } else if (http && committed) {
        state_session_heard(session, target, (struct heard){.kind = HEARD_ANSWER, .answer = {false, {}}});
    }
    if (asked) {
        // A no-store or Vary: * reply also scrubs any stale disk entry (LLP 1240.004 D2).
        if (refused || (forbids_keep && committed)) {
            if (self->kept) {
                size_kept_measured_map_remove(&self->kept->sizes, asked_index, nullptr);
                self->kept->dirty |= kept_image_remove_resource(&self->kept->image, self->plan, asked_index);
            }
            if (refused)
                state_session_drop_kept(session, asked_index);
        } else if (resolved_from_304.some && committed) {
            if (self->kept) {
                self->kept->dirty |= kept_image_update_validators(&self->kept->image, self->plan, asked_index,
                                                                  resolved_from_304.value, resp_headers);
            }
        } else if (committed && state_session_keeps(session, cap->record)) {
            struct slice_option account =
                self->kept ? self->kept->image.account_key : (struct slice_option){};
            struct u8_x32_option key = kept_request_key_scoped(self->plan, asked_index, asked_args, account);
            if (key.some) {
                struct slice_option_slice_option_pair validators = kept_extract_validators(resp_headers);
                struct kept_entry entry = {
                    .key = key.value,
                    .value = plan_value_clone(&value.value),
                    .etag = validators.first,
                    .last_modified = validators.second,
                };
                if (!self->kept)
                    self->kept = NEW(struct kept_store);
                self->kept->dirty |=
                    kept_image_record_entry(&self->kept->image, self->plan, asked_index, entry,
                                            &self->kept->sizes, landing.some ? &landing.value : nullptr);
            }
        }
    }
    bool has_write = false;
    struct api_write resource_write = {};
    if (committed && !http) {
        struct builder text = {};
        bool landed = false;
        size_t landed_index = 0;
        if (target.kind == CORE_DATA_TARGET_MEMBER) {
            landed_index = target.member.family;
            landed = state_session_member_call_write(session, target.member.family, &text);
        } else if (target.kind == CORE_DATA_TARGET_RESOURCE
                   && plan_pagination(self->plan, (uint32_t)target.resource)) {
            // A page reply belongs to the chain. It is never a scalar slot write.
        } else if (resource.some) {
            value_untyped_json(&value.value, &text);
            landed = true;
            landed_index = resource.value;
        }
        if (landed) {
            resource_write = (struct api_write){
                .slot = plan_str(self->plan, self->plan->resources.at[landed_index].name),
                .value = built(&text),
            };
            has_write = true;
        }
    }
    core_engine_core_engine_append_writes(self, receipt.writes, &writes);
    if (has_write)
        PUSH(&writes, resource_write);
    struct window_commit windows = core_engine_core_engine_project_changes(self, receipt.writes, false);
    core_engine_core_engine_apply_changes(self, windows);
    enum verdict verdict;
    if (invalid_cause.some) {
        verdict = core_engine_core_engine_invalid_reply(self, cap, invalid_cause.value);
    } else if (receipt.refused.some) {
        struct refusal_reason_verdict_pair refusal =
            refusal_reason_delivery(receipt.refused.value.first, receipt.refused.value.second);
        PUSH(&self->log.refused, {core_engine_core_engine_recorded(self), refusal.first});
        verdict = refusal.second;
    } else {
        verdict = VERDICT_ACCEPTED;
    }
    return (struct verdict_api_write_list_pair){verdict, writes};
}

// data.rs:1388-1395
static enum verdict core_engine_core_engine_invalid_reply(struct core_engine_core_engine *self,
                                                          const struct data_capability *_cap,
                                                          struct slice why) {
    u64_slice_map_put(&self->calls.refusals, _cap->info.ticket, why);
    PUSH(&self->log.refused, {core_engine_core_engine_recorded(self),
                              (struct refusal_reason){.kind = REFUSAL_REASON_MESSAGE, .message = why}});
    return VERDICT_REPLY_REFUSED;
}

struct set_time_facts {
    double epoch_at_zero;
    double utc_offset;
};

static void set_time_update(void *context, struct host_facts *facts) {
    const struct set_time_facts *times = context;
    facts->epoch_at_zero = times->epoch_at_zero;
    facts->utc_offset = times->utc_offset;
}

// data.rs:1434-1446
enum verdict core_engine_core_engine_set_time(struct core_engine_core_engine *self, double epoch_at_zero,
                                              double utc_offset) {
    if (!(isfinite(epoch_at_zero) && epoch_at_zero >= 0.0 && isfinite(utc_offset)
          && fabs(utc_offset) <= 18.0 * 60.0))
        return VERDICT_APP_REFUSED;
    struct set_time_facts times = {epoch_at_zero, utc_offset};
    return core_engine_core_engine_update_host_facts(self, set_time_update, &times);
}
