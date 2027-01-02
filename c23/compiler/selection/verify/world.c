// session/verify/src/world.rs
// Include in cli-verify.c after verify/walk.inc; settlement uses its release records.
#include "../verify-world.h"
#include "../script-module.h"

struct verify_world_cache_entry {
    struct slice source, target;
    struct u8_list args;
    bool has_target, has_reply;
    struct api_reply reply;
};
LIST(verify_world_cache_entry_list, struct verify_world_cache_entry);

struct verify_world_account {
    struct slice source;
    struct api_reply reply;
};
LIST(verify_world_account_list, struct verify_world_account);

struct verify_world {
    struct slice_list unanswered;
    struct verify_world_account_list accounts;
    struct verify_world_cache_entry_list kept;
    struct verify_world_carrier carrier;
    struct script_module *script;
    struct slice script_error;
    bool has_carrier;
    uint64_t process_key;
};

struct verify_world *verify_world_new(const struct verify_world_carrier *carrier) {
    struct verify_world *world = NEW(struct verify_world);
    *world = (struct verify_world){};
    if (carrier) {
        world->carrier = *carrier;
        world->has_carrier = true;
    }
    return world;
}

struct verify_world *verify_world_script(struct script_module *module) {
    struct verify_world *world = verify_world_new(nullptr);
    world->script = module;
    return world;
}

void verify_world_drop(struct verify_world *world) {
    if (world == NULL) return;
    if (world->has_carrier && world->carrier.destroy)
        world->carrier.destroy(world->carrier.context);
    world->has_carrier = false;
}

enum : uint32_t {
    VERIFY_WORLD_ROUNDS = 64,
    VERIFY_WORLD_CALL_TIMEOUT_MS = 30000,
};

static struct u8_list verify_world_bytes_copy(struct u8_list bytes) {
    struct u8_list out = {};
    if (!bytes.count)
        return out;
    out.at = allocate(bytes.count);
    memcpy(out.at, bytes.at, bytes.count);
    out.count = out.room = bytes.count;
    return out;
}

static bool verify_world_bytes_equal(struct u8_list a, struct u8_list b) {
    return a.count == b.count && (!a.count || memcmp(a.at, b.at, a.count) == 0);
}

static bool verify_world_reads_target(const struct verify_world *world) {
    return world->script || (world->has_carrier && world->carrier.reads_target
                             && world->carrier.reads_target(world->carrier.context));
}

static const struct verify_world_cache_entry *verify_world_cached(
    const struct verify_world *world, struct slice source, struct u8_list args,
    struct slice target, bool has_target) {
    EACH (entry, world->kept)
        if (slice_equal(entry->source, source) && verify_world_bytes_equal(entry->args, args)
            && entry->has_target == has_target
            && (!has_target || slice_equal(entry->target, target)))
            return entry;
    return nullptr;
}

static struct api_reply verify_world_call_error(enum api_call_failure_kind kind,
                                                struct slice source, struct slice why) {
    struct api_reply reply = {.kind = API_REPLY_CALLED};
    reply.called.ok = false;
    reply.called.error =
        api_call_failure_new(kind, format("{}: {}", source, why));
    return reply;
}

static struct api_reply verify_world_process_error(struct slice source, struct slice why) {
    return verify_world_call_error(API_CALL_FAILURE_KIND_UNAVAILABLE, source, why);
}

static struct api_reply verify_world_process_answer(struct verify_world *world,
                                                    struct slice source,
                                                    struct u8_list args);

static bool verify_world_account_get(const struct verify_world *world, struct slice source,
                                     struct api_reply *out) {
    for (uint32_t i = 0; i < world->accounts.count; i++)
        if (slice_equal(world->accounts.at[i].source, source)) {
            *out = api_reply_clone(&world->accounts.at[i].reply);
            return true;
        }
    return false;
}

void verify_world_account_set(struct verify_world *world, struct slice source,
                              struct api_reply reply) {
    for (uint32_t i = 0; i < world->accounts.count; i++)
        if (slice_equal(world->accounts.at[i].source, source)) {
            world->accounts.at[i].reply = api_reply_clone(&reply);
            return;
        }
    PUSH(&world->accounts,
         ((struct verify_world_account){source, api_reply_clone(&reply)}));
}

static bool verify_world_answer(struct verify_world *world,
                                const struct api_call_data_capability *call,
                                struct api_reply *out, bool *has_reply, struct slice *error) {
    *has_reply = false;
    if (verify_world_account_get(world, call->source, out)) {
        *has_reply = true;
        return true;
    }

    struct verify_world_carrier *carrier =
        world->has_carrier ? &world->carrier : nullptr;
    bool stateful = carrier && carrier->stateful
                    && carrier->stateful(carrier->context, call->source);
    if (stateful) {
        if (carrier->issued) {
            *has_reply = carrier->issued(carrier->context, &call->capability, call->target,
                                         call->source, call->args, out);
        } else if (carrier->answer) {
            *out = carrier->answer(carrier->context, call->source, call->args);
            *has_reply = true;
        } else {
            *error = TEXT("stateful carrier has no issued-call handler");
            return false;
        }
        return true;
    }

    bool has_target = verify_world_reads_target(world);
    const struct verify_world_cache_entry *cached =
        verify_world_cached(world, call->source, call->args, call->target, has_target);
    if (cached) {
        *has_reply = cached->has_reply;
        if (*has_reply)
            *out = api_reply_clone(&cached->reply);
        return true;
    }

    if (!carrier && !world->script) {
        verify_slice_list_add_unique(&world->unanswered, call->source);
        *error = format("the app called `{}`, and this world answers no call", call->source);
        return false;
    }
    if (carrier && !carrier->issued && !carrier->answer && !(carrier->ask && carrier->receive)) {
        *error = TEXT("carrier has no call-answer handler");
        return false;
    }

    bool answered;
    if (world->script) {
        bool one_shot = call->capability.info.kind.kind == PROTOCOL_KIND_ONE_SHOT;
        if (world->script_error.length
            || !script_module_call(world->script, call->source, one_shot, nullptr, call->args, out,
                                   &answered, &world->script_error)) {
            *error = world->script_error;
            return false;
        }
    } else if (carrier->issued) {
        answered = carrier->issued(carrier->context, &call->capability, call->target,
                                   call->source, call->args, out);
    } else if (carrier->answer) {
        *out = carrier->answer(carrier->context, call->source, call->args);
        answered = true;
    } else {
        *out = verify_world_process_answer(world, call->source, call->args);
        answered = true;
    }
    struct verify_world_cache_entry entry = {
        .source = call->source,
        .target = call->target,
        .args = verify_world_bytes_copy(call->args),
        .has_target = has_target,
        .has_reply = answered,
    };
    if (answered)
        entry.reply = api_reply_clone(out);
    PUSH(&world->kept, entry);
    *has_reply = answered;
    return true;
}

void verify_world_reset(struct verify_world *world) {
    if (world->has_carrier && world->carrier.reset)
        world->carrier.reset(world->carrier.context);
}

bool verify_world_state_key(const struct verify_world *world, struct u8_list *out) {
    *out = (struct u8_list){};
    if (!world->has_carrier || !world->carrier.state_key)
        return false;
    return world->carrier.state_key(world->carrier.context, out);
}

// `Process::answer`: monotonically keyed requests ignore answers for other keys and fail
// closed on carrier termination, write failure, or the fixed 30-second timeout.
static struct api_reply verify_world_process_answer(struct verify_world *world,
                                                     struct slice source,
                                                     struct u8_list args) {
    struct verify_world_carrier *carrier =
        world->has_carrier ? &world->carrier : nullptr;
    if (!carrier || !carrier->ask || !carrier->receive)
        return verify_world_process_error(source, TEXT("carrier process is unavailable"));
    uint64_t key = ++world->process_key;
    struct slice why = {};
    if (!carrier->ask(carrier->context, key, source, args, &why))
        return verify_world_process_error(source, why);
    for (;;) {
        struct verify_world_heard heard = {};
        if (!carrier->receive(carrier->context, VERIFY_WORLD_CALL_TIMEOUT_MS, &heard))
            return verify_world_process_error(
                source, format("no answer within {} s", VERIFY_WORLD_CALL_TIMEOUT_MS / 1000));
        if (heard.kind == VERIFY_WORLD_ANSWERED) {
            if (heard.key == key)
                return api_reply_clone(&heard.reply);
            continue;
        }
        return verify_world_process_error(source, heard.error);
    }
}

struct api_reply verify_world_arrival(
    struct verify_world *world, const struct api_call_data_capability *call) {
    struct api_reply reply = {};
    bool has_reply = false;
    struct slice ignored = {};
    if (verify_world_answer(world, call, &reply, &has_reply, &ignored) && has_reply)
        return reply;
    return verify_world_process_error(call->source, TEXT("the reply is withheld"));
}

bool verify_world_settle(struct verify_world *world,
                         struct core_engine_core_engine *engine,
                         struct verify_collection_engine *collection,
                         struct verify_release *released,
                         const struct verify_settle_opts *options, struct slice *error) {
    struct verify_settle_opts opts = options ? *options : (struct verify_settle_opts){};
    for (uint32_t round = 0; round < VERIFY_WORLD_ROUNDS; round++) {
        // Engine::settle_collection is a no-op for the ordinary engine. The C collection test
        // double has a synchronous pump instead of the Rust isolated writer's inbox wait.
        if (collection && !verify_collection_engine_pump(collection, error))
            return false;
        struct api_work_data_capability_list works =
            core_engine_core_engine_take_work(engine);
        EACH (item, works) {
            uint64_t ticket = core_engine_core_engine_info(&item->capability).ticket;
            struct u8_list body = verify_bytes_copy(item->body);
            struct verify_work entry = {
                .ticket = ticket,
                .capability = item->capability,
                .method = item->method,
                .url = item->url,
                .target = item->target,
                .body = text_of_bytes(body),
                .body_bytes = body,
                .headers = verify_headers_copy(item->headers),
                .forced = item->forced,
                .cacheable = item->cacheable,
            };
            verify_release_add(released, entry, ticket);
        }

        struct u64_list cancelled = core_engine_core_engine_take_cancelled(engine);
        EACH (ticket, cancelled) {
            verify_release_cancel(released, *ticket);
            verify_u64_remove(&released->calls.held, *ticket);
            verify_u64_remove(&released->calls.withheld, *ticket);
            verify_u64_add_unique(&released->calls.cancelled, *ticket);
        }

        struct api_call_data_capability_list calls =
            core_engine_core_engine_take_calls(engine);
        if (!calls.count)
            return true;
        if (opts.has_stop_at)
            EACH (call, calls)
                if (core_engine_core_engine_info(&call->capability).ticket == opts.stop_at)
                    released->calls.stopped = true;

        bool has_sibling = false;
        uint64_t sibling = 0;
        EACH (call, calls) {
            uint64_t ticket = core_engine_core_engine_info(&call->capability).ticket;
            if (!verify_u64_contains(&released->calls.cancelled, ticket)) {
                if (released->calls.stopped || (opts.has_hold && opts.hold == ticket)) {
                    verify_u64_add_unique(&released->calls.held, ticket);
                } else {
                    struct api_reply reply = {};
                    bool has_reply = false;
                    struct slice answer_error = {};
                    if (verify_world_answer(world, call, &reply, &has_reply, &answer_error)) {
                        if (has_reply) {
                            core_engine_core_engine_deliver(engine, &call->capability, reply);
                        } else {
                            verify_u64_add_unique(&released->calls.withheld, ticket);
                        }
                    } else if (world->script_error.length) {
                        *error = world->script_error;
                        return false;
                    } else {
                        // A world without an answer leaves the call pending; it is evidence,
                        // not a failure of the walk itself.
                        (void)answer_error;
                    }
                }
            }
            verify_calls_record(&released->calls, ticket, call, has_sibling, sibling);
            has_sibling = true;
            sibling = ticket;
        }
    }
    *error = format("the app's calls did not settle within {} rounds", VERIFY_WORLD_ROUNDS);
    return false;
}

void verify_world_merge_unanswered(const struct verify_world *world,
                                   struct slice_list *unanswered) {
    for (uint32_t i = 0; i < world->unanswered.count; i++)
        verify_slice_list_add_unique(unanswered, world->unanswered.at[i]);
}

struct slice_list verify_world_fixed(const struct verify_world *world) {
    struct slice_list fixed = {};
    PUSH(&fixed, TEXT("typed text"));
    PUSH(&fixed, TEXT("scroll positions short of an end"));
    PUSH(&fixed, TEXT("time"));
    PUSH(&fixed, TEXT("HTTP answers (none arrives)"));
    if (world->has_carrier || world->script)
        PUSH(&fixed, format("app call answers ({} asked once of the carrier and reused)",
                            (uint64_t)world->kept.count));
    return fixed;
}
