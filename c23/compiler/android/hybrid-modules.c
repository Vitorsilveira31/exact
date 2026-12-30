// android/hybrid/src/local_calls.rs and jni.rs (LLP 1172.008.003 D3–D4)
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_LOCAL_CALLS
#include "hybrid.h"
#include "hybrid-frame.h"
#if EXACT_APP_HTTP
#include "hybrid-app-http.h"
#endif
#if ANDROID_IBEX_CARRIER
#include "hybrid-ibex.h"
#endif

#ifndef EXACT_NO_MODULE_CALLS
#define EXACT_NO_MODULE_CALLS 0
#endif

#if !CORE_ENGINE_APP_MODULES
// An HTTP-only app uses the same drain without tracking module origins or streams.
static struct api_call_data_capability_bool_content_owner_id_option_triple released_call(
    void *, struct core_engine_core_engine *, struct api_call_data_capability call, bool) {
    return (struct api_call_data_capability_bool_content_owner_id_option_triple){.first = call};
}
#endif

// The host sees only the one-use ticket. Its capability stays on the owner thread.
struct local_operation {
    struct data_capability cap;
    struct u8_list pending;
    struct u64_option sequence;
    struct content_owner_id_option mount;
#if ANDROID_IBEX_CARRIER
    uint64_t script, request;
#endif
};
MAP(local_operations, uint64_t, struct local_operation, u64_order);

#if ANDROID_IBEX_CARRIER
struct local_script {
    struct data_capability cap;
    void *call;
};
MAP(local_scripts, uint64_t, struct local_script, u64_order);
#endif

struct hybrid_local_calls {
    uint64_t serial, activation, account_change;
    struct local_operations active;
#if ANDROID_IBEX_CARRIER
    struct local_scripts scripts;
#endif
};

static struct hybrid_local_calls *local_calls(struct hybrid_session *s) {
    if (!s->local_calls)
        s->local_calls = NEW(struct hybrid_local_calls);
    return s->local_calls;
}

static uint64_t next_serial(struct hybrid_local_calls *calls) {
    if (calls->serial == INT64_MAX)
        panic(TEXT("call serial exhausted"));
    return ++calls->serial;
}

void hybrid_activate(struct hybrid_session *s) {
    struct hybrid_local_calls *calls = local_calls(s);
    calls->activation = next_serial(calls);
}

#if CORE_ENGINE_APP_MODULES
static bool mounted(struct hybrid_session *s, struct content_owner_id owner) {
    struct u32_option generation = core_engine_core_engine_node_generation(s->engine, owner.node);
    return generation.some && generation.value == owner.generation;
}

// A press can replace its own button. Walk up the displayed tree to the nearest surviving mount.
static struct content_owner_id_option surviving_mount(struct hybrid_session *s,
                                                      struct content_owner_id_option origin) {
    while (origin.some && !mounted(s, origin.value)) {
        struct u32_option parent = snapshot_snapshot_parent(&s->delta.snapshot, origin.value.node);
        const struct scene_item *item =
            parent.some ? snapshot_snapshot_item(&s->delta.snapshot, parent.value) : nullptr;
        if (!item)
            return (struct content_owner_id_option){};
        origin.value = (struct content_owner_id){parent.value, item->node.generation};
    }
    return origin;
}
#endif

static bool is_mutation(const struct plan *plan, struct slice target) {
    EACH (mutation, plan->mutations)
        if (slice_equal(plan_str(plan, mutation->name), target))
            return true;
    return false;
}

uint64_t hybrid_issue_local(struct hybrid_session *s, const struct data_capability *cap, struct slice package,
                            struct slice name, struct u8_list args, uint64_t activation) {
    struct hybrid_local_calls *calls = local_calls(s);
    uint64_t id = next_serial(calls);
    struct u8_list frame = {};
    push_u64(&frame, id);
    push_u64(&frame, activation);
    push_field(&frame, bytes_of_text(package));
    push_field(&frame, bytes_of_text(name));
    EXTEND(&frame, args);
    struct local_operation operation = {.cap = *cap, .pending = frame};
    local_operations_put(&calls->active, id, operation);
    return id;
}

static struct api_reply failure_reply(jint failure) {
    struct slice message = TEXT("Android module operation failed");
    struct slice_option code = {};
    switch (failure) {
    case 1:
        message = TEXT("View command target is gone");
        code = (struct slice_option){true, TEXT("targetGone")};
        break;
    case 2:
        code = (struct slice_option){true, TEXT("TooLarge")};
        break;
    case 3:
        code = (struct slice_option){true, TEXT("PermissionDenied")};
        break;
    }
    struct api_call_failure error =
        api_call_failure_with_source_code(API_CALL_FAILURE_KIND_UNAVAILABLE, message, code);
    return (struct api_reply){.kind = API_REPLY_CALLED, .called = {.ok = false, .error = error}};
}

static bool admitted(struct hybrid_session *s, const struct data_capability *cap) {
    enum verdict refusal;
    return core_engine_core_engine_check_reply_admitted(s->engine, cap, &refusal);
}

#if ANDROID_IBEX_CARRIER
void hybrid_close_local(struct hybrid_session *s) {
    if (!s->local_calls)
        return;
    EACH (entry, s->local_calls->scripts)
        hybrid_ibex_drop(entry->value.call);
    s->local_calls = nullptr;
}

// Keep each invocation distinct even when it requests the same operation and arguments.
static bool advance(struct hybrid_session *s, uint64_t id, struct local_script script, uint64_t activation,
                    struct api_reply *reply) {
    if (hybrid_ibex_take_reply(script.call, reply)) {
        if (script.call)
            hybrid_ibex_drop(script.call);
        return true;
    }
    struct hybrid_ibex_requests requests = hybrid_ibex_take_requests(script.call);
    EACH (request, requests) {
        uint64_t ticket = hybrid_issue_local(s, &script.cap, request->package, request->operation,
                                             request->args, activation);
        struct local_operation *operation = local_operations_get(s->local_calls->active, ticket);
        operation->script = id;
        operation->request = request->id;
    }
    local_scripts_put(&s->local_calls->scripts, id, script);
    return false;
}
#endif

bool hybrid_dispatch_local(struct hybrid_session *s) {
    struct api_call_data_capability_bool_content_owner_id_option_triple_list batch =
#if CORE_ENGINE_APP_MODULES
        core_engine_core_engine_take_module_calls(s->engine, false);
#else
        core_engine_core_engine_map_calls(s->engine, released_call, nullptr);
#endif
    struct hybrid_local_calls *calls = local_calls(s);
    // Only mutations from this first synchronous drain may use the input's activation.
    uint64_t activation = calls->activation;
    calls->activation = 0;
    bool progressed = false;
    EACH (entry, batch) {
        if (core_engine_core_engine_sync_auth_fence(s->engine))
            return true;
        const struct api_call_data_capability *call = &entry->first;
        if (!admitted(s, &call->capability))
            continue;
        const struct plan *plan = s->engine->plan;
        uint64_t activated = activation && is_mutation(plan, call->target) ? activation : 0;
        if (sources_is_account_source(call->source)) {
            uint64_t id = hybrid_issue_local(s, &call->capability, TEXT("exact/account"), call->source,
                                             call->args, activated);
            if (!slice_equal(call->source, TEXT("exactAccount")))
                calls->account_change = id;
            continue;
        }
        const struct modules_row *row = plan_module_named(plan, call->source);
        if (row) {
            struct slice package = plan_str(plan, row->package);
            if (slice_starts(package, TEXT("local/"))) {
                uint64_t id = hybrid_issue_local(s, &call->capability, package, plan_str(plan, row->declared),
                                                 call->args, activated);
                struct local_operation *operation = local_operations_get(calls->active, id);
                operation->sequence.some = row->live;
#if CORE_ENGINE_APP_MODULES
                operation->mount = surviving_mount(s, entry->third);
#endif
                continue;
            }
        }
#if EXACT_APP_HTTP
        if (hybrid_send_app_http(s, call, activated))
            continue;
#endif
        struct api_reply reply;
#if ANDROID_IBEX_CARRIER
        if (s->ibex && !plan->modules.count) {
            reply = hybrid_ibex_answer(s, call);
        } else if (s->ibex) {
            struct local_script script = {call->capability, hybrid_ibex_start(s, call)};
            if (!advance(s, next_serial(calls), script, activated, &reply))
                continue;
        } else
#endif
            reply = failure_reply(0);
        if (!core_engine_core_engine_sync_auth_fence(s->engine))
            core_engine_core_engine_deliver(s->engine, &call->capability, reply);
        progressed = true;
    }
    return progressed;
}

#if !EXACT_NO_MODULE_CALLS
#if ANDROID_IBEX_CARRIER
static bool keep_script(struct hybrid_session *s, const struct local_script *script) {
    if (admitted(s, &script->cap))
        return true;
    hybrid_ibex_drop(script->call);
    return false;
}
#endif

static bool keep_operation(struct hybrid_session *s, const struct local_operations_entry *entry,
                           struct u8_list *bytes) {
    if (admitted(s, &entry->value.cap))
        return true;
    // A negative ticket revokes the Kotlin context.
    push_u32(bytes, 8);
    push_u64(bytes, 0 - entry->key);
    return false;
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_LocalCalls_take(JNIEnv *env, jobject, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    core_engine_core_engine_sync_auth_fence(s->engine);
    struct local_operations *active = &local_calls(s)->active;
    struct u8_list bytes = {};
    uint32_t before = active->count;
    RETAIN(entry, active, keep_operation(s, entry, &bytes));
    // Unused capacity remains visible to the collector.
    for (uint32_t i = active->count; i < before; ++i)
        active->at[i] = (struct local_operations_entry){};
#if ANDROID_IBEX_CARRIER
    struct local_scripts *scripts = &s->local_calls->scripts;
    before = scripts->count;
    RETAIN(entry, scripts, keep_script(s, &entry->value));
    for (uint32_t i = scripts->count; i < before; ++i)
        scripts->at[i] = (struct local_scripts_entry){};
#endif
    EACH (entry, *active) {
        if (entry->value.pending.count) {
            push_field(&bytes, entry->value.pending);
            entry->value.pending = (struct u8_list){};
        }
    }
#if CORE_ENGINE_APP_MODULES
    EACH (entry, *active) {
        struct content_owner_id_option *mount = &entry->value.mount;
        if (mount->some && !mounted(s, mount->value)) {
            // The second word retires the presenting screen while the call stays live.
            push_u32(&bytes, 16);
            push_u64(&bytes, 0 - entry->key);
            push_u64(&bytes, 1);
            mount->some = false;
        }
    }
#endif
    return bytes.count ? hybrid_bytes(env, bytes) : nullptr;
}

#if CORE_ENGINE_APP_MODULES
JNIEXPORT jint JNICALL Java_exact_android_LocalCalls_sample(JNIEnv *env, jobject, jlong handle, jlong ticket,
                                                            jlong seq, jbyteArray data, jlong now) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct u8_list bytes;
    if (!s || !data || !hybrid_read_bytes(env, data, &bytes))
        return 0;
    core_engine_core_engine_sync_auth_fence(s->engine);
    struct local_operation *operation = local_operations_get(local_calls(s)->active, (uint64_t)ticket);
    uint64_t sequence = (uint64_t)seq;
    if (!operation || !operation->sequence.some || operation->sequence.value == UINT64_MAX
        || operation->sequence.value + 1 != sequence)
        return 0;
    struct plan_value value;
    struct plan_error error;
    if (!plan_value_from_bytes(bytes, &value, &error))
        return 0;
    uint64_t before = core_engine_core_engine_next_turn_index(s->engine);
    enum verdict verdict =
        core_engine_core_engine_publish_module_value(s->engine, &operation->cap, sequence, value);
    if (verdict == VERDICT_ACCEPTED)
        operation->sequence.value = sequence;
    else if (core_engine_core_engine_next_turn_index(s->engine) == before)
        return 0;
    hybrid_pump_loader(s, (uint64_t)now);
    return verdict == VERDICT_ACCEPTED ? 1 : -1;
}
#endif

JNIEXPORT jboolean JNICALL Java_exact_android_LocalCalls_complete(JNIEnv *env, jobject, jlong handle,
                                                                  jlong ticket, jbyteArray data, jint failure,
                                                                  jlong now) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    uint64_t id = (uint64_t)ticket;
    struct hybrid_local_calls *calls = local_calls(s);
    struct local_operation operation;
    if (!local_operations_remove(&calls->active, id, &operation))
        return false;
    calls->active.at[calls->active.count] = (struct local_operations_entry){};
    core_engine_core_engine_sync_auth_fence(s->engine);
    if (!admitted(s, &operation.cap))
        return false;
    struct u8_list bytes;
    bool ok = data && hybrid_read_bytes(env, data, &bytes);
#if CORE_ENGINE_APP_MODULES
    if (ok && !bytes.count) {
        enum verdict retired = core_engine_core_engine_retire_module_call(s->engine, &operation.cap);
        hybrid_pump_loader(s, (uint64_t)now);
        return retired == VERDICT_ACCEPTED;
    }
#endif
    struct api_reply reply =
        ok ? (struct api_reply){.kind = API_REPLY_CALLED, .called = {.ok = true, .value = bytes}}
           : failure_reply(failure);
#if EXACT_APP_HTTP
    if (hybrid_complete_app_http(s, id, &reply.called))
        return true;
#endif
#if ANDROID_IBEX_CARRIER
    if (operation.script) {
        struct local_script script;
        if (!local_scripts_remove(&calls->scripts, operation.script, &script))
            return false;
        calls->scripts.at[calls->scripts.count] = (struct local_scripts_entry){};
        if (!hybrid_ibex_complete(script.call, operation.request, &reply.called)) {
            hybrid_ibex_drop(script.call);
            reply = failure_reply(0);
        } else if (!advance(s, operation.script, script, 0, &reply)) {
            return true;
        }
    }
#endif
    enum verdict verdict = core_engine_core_engine_deliver(s->engine, &operation.cap, reply);
    if (calls->account_change == id) {
        calls->account_change = 0;
        bool changed;
        struct slice error;
        struct slice_list sources = LIST_OF(struct slice_list, TEXT("exactAccount"));
        core_engine_core_engine_refresh_terminal_sources(s->engine, sources, &changed, &error);
    }
    hybrid_pump_loader(s, (uint64_t)now);
    return verdict == VERDICT_QUEUED || verdict == VERDICT_ACCEPTED;
}
#endif
#endif
