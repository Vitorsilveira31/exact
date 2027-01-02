#if defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_OSX
#define wide mac_types_wide
#include <JavaScriptCore/JavaScript.h>
#undef wide
#include <dlfcn.h>
#endif
#endif

#include "script-js.h"
#include "session-wire.h"
#include "../api/api.h"
#include "../base/file.h"
#include "../base/outside.h"

#if defined(__APPLE__) && TARGET_OS_OSX

typedef void (*set_limit_fn)(JSContextGroupRef, double, bool (*)(JSContextRef, void *), void *);
typedef void (*set_rejection_fn)(JSGlobalContextRef, JSObjectRef, JSValueRef *);

struct actor_waiting_request {
    uint64_t id;
    JSObjectRef resolve, reject;
};
LIST(actor_waiting_request_list, struct actor_waiting_request);

struct actor_waiting_call {
    uint64_t id;
    JSObjectRef read;
};
LIST(actor_waiting_call_list, struct actor_waiting_call);

struct kept_text {
    struct slice name, literal, escaped;
};
LIST(kept_text_list, struct kept_text);

struct script_js {
    JSContextGroupRef group;
    JSGlobalContextRef context;
    JSObjectRef invoke;
    const struct script_grants *grants;
    const struct script_fetch *fetch;
    struct slice fetch_error;
    struct kept_text_list kept;
    struct actor_waiting_request_list waiting_requests;
    struct actor_waiting_call_list waiting_calls;
    struct script_actor_turn *actor_turn;
    struct slice_list faults;
    uint64_t dropped_faults;
    uint64_t next_request;
    bool active, one_shot, withheld, actor;
};

static void remember_text(struct script_js *self, struct slice name, struct slice text) {
    if (slice_characters(text) < 8)
        return;
    struct slice quoted = json_print(json_text(text));
    PUSH(&self->kept, {name, text, slice_range(quoted, 1, quoted.length - 1)});
}

static void remember_leaves(struct script_js *self, struct slice name, const struct json *value) {
    if (value->kind == JSON_STRING)
        remember_text(self, name, value->string);
    else if (value->kind == JSON_ARRAY) {
        EACH (item, value->array)
            remember_leaves(self, name, item);
    } else if (value->kind == JSON_OBJECT) {
        EACH (field, value->object) {
            remember_text(self, name, field->key);
            remember_leaves(self, name, &field->value);
        }
    }
}

static struct slice disclosed(const struct script_js *self, const struct json *value) {
    if (value->kind == JSON_STRING) {
        EACH (item, self->kept)
            if (slice_contains(value->string, item->literal) || slice_contains(value->string, item->escaped))
                return item->name;
    } else if (value->kind == JSON_ARRAY) {
        EACH (item, value->array) {
            struct slice found = disclosed(self, item);
            if (found.length)
                return found;
        }
    } else if (value->kind == JSON_OBJECT) {
        EACH (field, value->object) {
            struct slice found = disclosed(self, &field->value);
            if (found.length)
                return found;
        }
    }
    return (struct slice){};
}

static struct slice one_line(struct slice message) {
    struct builder out = {};
    for (uint32_t i = 0; i < message.length;) {
        uint32_t c = next_code_point(message, &i);
        if (c == '\t')
            put(&out, TEXT("\\t"));
        else if (c == '\r')
            put(&out, TEXT("\\r"));
        else if (c == '\n')
            put(&out, TEXT("\\n"));
        else if (c < 32 || (c >= 127 && c <= 159) || c == 0x2028 || c == 0x2029)
            put_format(&out, "\\u{{{:x}}}", c);
        else
            put_code_point(&out, c);
    }
    return built(&out);
}

static JSValueRef rejection_report(JSContextRef context, JSObjectRef function, JSObjectRef,
                                   size_t count, const JSValueRef args[], JSValueRef *) {
    struct script_js *self = JSObjectGetPrivate(function);
    if (!self || !self->actor || count != 1 || !JSValueIsString(context, args[0]))
        return JSValueMakeUndefined(context);
    if (self->faults.count >= 64) {
        self->dropped_faults++;
        return JSValueMakeUndefined(context);
    }
    JSValueRef exception = nullptr;
    JSStringRef raw = JSValueToStringCopy(context, args[0], &exception);
    if (!raw || exception) {
        if (raw)
            JSStringRelease(raw);
        return JSValueMakeUndefined(context);
    }
    size_t length = JSStringGetLength(raw);
    const JSChar *characters = JSStringGetCharactersPtr(raw);
    struct builder text = {};
    for (size_t i = 0; characters && i < length && i < 512; i++) {
        uint32_t code_point = characters[i];
        if (code_point >= 0xd800 && code_point <= 0xdbff && i + 1 < length
            && characters[i + 1] >= 0xdc00 && characters[i + 1] <= 0xdfff) {
            code_point = 0x10000 + ((code_point - 0xd800) << 10) + (characters[++i] - 0xdc00);
        } else if (code_point >= 0xd800 && code_point <= 0xdfff)
            code_point = 0xfffd;
        put_code_point(&text, code_point);
    }
    JSStringRelease(raw);
    struct json value = json_text(built(&text));
    struct slice message = disclosed(self, &value).length
                               ? TEXT("JavaScript promise rejection withheld") : one_line(value.string);
    uint32_t end = 0;
    while (end < message.length) {
        uint32_t next = end;
        next_code_point(message, &next);
        if (next > 512)
            break;
        end = next;
    }
    if (end < message.length)
        message = slice_range(message, 0, end);
    if (!message.length)
        message = TEXT("JavaScript promise rejected");
    PUSH(&self->faults, message);
    return JSValueMakeUndefined(context);
}

static bool stop_execution(JSContextRef, void *) {
    return true;
}

static JSStringRef js_string(struct slice text) {
    return JSStringCreateWithUTF8CString(slice_c(text));
}

static struct slice value_text(JSContextRef context, JSValueRef value) {
    JSValueRef exception = nullptr;
    JSStringRef text = JSValueToStringCopy(context, value, &exception);
    if (!text || exception)
        return TEXT("JavaScript exception");
    size_t capacity = JSStringGetMaximumUTF8CStringSize(text);
    char *bytes = allocate(capacity);
    size_t size = JSStringGetUTF8CString(text, bytes, capacity);
    JSStringRelease(text);
    return size ? (struct slice){bytes, (uint32_t)(size - 1)} : TEXT("Invalid JavaScript string");
}

void script_js_close(struct script_js *self) {
    if (!self)
        return;
    EACH (request, self->waiting_requests) {
        JSValueUnprotect(self->context, request->resolve);
        JSValueUnprotect(self->context, request->reject);
    }
    EACH (call, self->waiting_calls)
        JSValueUnprotect(self->context, call->read);
    if (self->invoke)
        JSValueUnprotect(self->context, self->invoke);
    JSGlobalContextRelease(self->context);
    JSContextGroupRelease(self->group);
}

static JSValueRef js_json(JSContextRef context, struct json value) {
    JSStringRef text = js_string(json_print(value));
    JSValueRef result = JSValueMakeFromJSONString(context, text);
    JSStringRelease(text);
    return result;
}

static bool js_bytes(JSContextRef context, JSValueRef value, struct u8_list *out);

static struct json http_response_json(uint16_t status, struct slice_slice_pair_list headers,
                                      struct u8_list body) {
    struct json received = json_object();
    struct slice_list cookies = {};
    EACH (header, headers) {
        struct slice name = slice_ascii_lower(header->first);
        if (slice_is(name, "set-cookie"))
            PUSH(&cookies, header->second);
        struct json *prior = json_get(&received, name);
        struct slice value = prior ? format("{}, {}", prior->string, header->second) : header->second;
        json_set(&received, name, json_text(value));
    }
    return OBJECT({TEXT("status"), json_u64(status)},
                  {TEXT("headers"), received},
                  {TEXT("setCookies"), json_texts(cookies)},
                  {TEXT("body"), session_json_bytes(body)});
}

static bool script_http_request_parts(JSContextRef context, JSValueRef pairs, JSValueRef data,
                                      struct slice_slice_pair_list *headers, struct u8_list *body,
                                      struct slice *error) {
    struct json fields = {};
    if (!json_parse(value_text(context, pairs), &fields, error) || fields.kind != JSON_ARRAY) {
        *error = TEXT("invalid HTTP headers");
        return false;
    }
    EACH (pair, fields.array) {
        if (pair->kind != JSON_ARRAY || pair->array.count != 2
            || pair->array.at[0].kind != JSON_STRING || pair->array.at[1].kind != JSON_STRING) {
            *error = TEXT("invalid HTTP header");
            return false;
        }
        PUSH(headers, {pair->array.at[0].string, pair->array.at[1].string});
    }
    if (JSValueIsString(context, data))
        *body = bytes_of_text(value_text(context, data));
    else if (!js_bytes(context, data, body)) {
        *error = TEXT("invalid HTTP body");
        return false;
    }
    return true;
}

static JSValueRef refusal(JSContextRef context, struct slice message, struct slice code,
                          struct slice cap, struct slice reason) {
    struct json fields = OBJECT({TEXT("message"), json_text(message)});
    if (code.length)
        json_set(&fields, TEXT("code"), json_text(code));
    if (cap.length) {
        json_set(&fields, TEXT("cap"), json_text(cap));
        json_set(&fields, TEXT("reason"), json_text(reason));
    }
    return js_json(context, fields);
}

static JSValueRef capability_denied(JSContextRef context, struct slice cap, struct slice reason) {
    return refusal(context, TEXT("capability denied"), TEXT("CAP_DENIED"), cap, reason);
}

static bool js_bytes(JSContextRef context, JSValueRef value, struct u8_list *out) {
    if (JSValueGetTypedArrayType(context, value, nullptr) != kJSTypedArrayTypeUint8Array)
        return false;
    JSObjectRef view = JSValueToObject(context, value, nullptr);
    size_t length = JSObjectGetTypedArrayByteLength(context, view, nullptr);
    size_t offset = JSObjectGetTypedArrayByteOffset(context, view, nullptr);
    JSObjectRef buffer = JSObjectGetTypedArrayBuffer(context, view, nullptr);
    if (!buffer || length > UINT32_MAX)
        return false;
    size_t size = JSObjectGetArrayBufferByteLength(context, buffer, nullptr);
    if (offset > size || length > size - offset)
        return false;
    uint8_t *bytes = JSObjectGetArrayBufferBytesPtr(context, buffer, nullptr);
    if (length && !bytes)
        return false;
    *out = length ? u8_list_clone((struct u8_list){bytes + offset, length, length}) : (struct u8_list){};
    return true;
}

static JSValueRef script_request(struct script_js *self, struct slice method, struct slice url,
                                 JSValueRef pairs, JSValueRef data) {
    JSContextRef context = self->context;
    struct slice why = {};
    struct slice_slice_pair_list headers = {};
    struct u8_list body = {};
    if (!script_http_request_parts(context, pairs, data, &headers, &body, &why))
        return refusal(context, why, TEXT(""), TEXT(""), TEXT(""));
    struct api_reply reply = {};
    if (!self->fetch->request(self->fetch->context, method, url, headers, body, &reply, &why)) {
        if (!self->fetch_error.length)
            self->fetch_error = why.length ? why : TEXT("HTTP fixture failed");
        return refusal(context, self->fetch_error, TEXT(""), TEXT(""), TEXT(""));
    }
    if (reply.kind == API_REPLY_FAILED)
        return refusal(context, reply.failed.message, TEXT(""), TEXT(""), TEXT(""));
    if (reply.kind != API_REPLY_RESPONSE) {
        self->fetch_error = TEXT("Expected an HTTP response from the fixture");
        return refusal(context, self->fetch_error, TEXT(""), TEXT(""), TEXT(""));
    }
    return js_json(context, http_response_json(reply.response.status, reply.response.headers, reply.response.body));
}

static JSValueRef script_actor_request(struct script_js *self, struct slice method, struct slice url,
                                       JSValueRef pairs, JSValueRef data) {
    JSContextRef context = self->context;
    struct slice why = {};
    struct slice_slice_pair_list headers = {};
    struct u8_list body = {};
    if (!script_http_request_parts(context, pairs, data, &headers, &body, &why))
        return refusal(context, why, TEXT(""), TEXT(""), TEXT(""));
    if (self->waiting_requests.count >= 8)
        return refusal(context, TEXT("dataActor has 8 requests out. Await one before starting another"),
                       TEXT(""), TEXT(""), TEXT(""));
    uint64_t id = ++self->next_request;
    if (!id)
        id = ++self->next_request;
    JSObjectRef resolve = nullptr, reject = nullptr;
    JSValueRef exception = nullptr;
    JSObjectRef promise = JSObjectMakeDeferredPromise(context, &resolve, &reject, &exception);
    if (!promise || exception)
        return refusal(context, TEXT("Could not create an HTTP promise"), TEXT(""), TEXT(""), TEXT(""));
    JSValueProtect(context, resolve);
    JSValueProtect(context, reject);
    PUSH(&self->waiting_requests, {id, resolve, reject});
    PUSH(&self->actor_turn->requests, {id, method, url, headers, body});
    return promise;
}

static struct actor_waiting_request *actor_request_by_id(struct script_js *self, uint64_t id) {
    EACH (request, self->waiting_requests)
        if (request->id == id)
            return request;
    return nullptr;
}

static bool read_result(struct script_js *self, JSValueRef answer, struct json *result, struct slice *error) {
    TRY(json_parse(value_text(self->context, answer), result, error));
    if (self->kept.count) {
        struct slice name = disclosed(self, result);
        if (name.length) {
            struct json ok = json_member(result, TEXT("ok"));
            struct slice boundary = ok.kind == JSON_BOOL && ok.boolean
                                        ? TEXT("the answer") : TEXT("a failure detail");
            struct slice detail = format("{} holds part of the kept secret `{}`, so it was not delivered",
                                         boundary, name);
            *result = OBJECT({TEXT("ok"), json_bool(false)}, {TEXT("message"), json_text(detail)});
        }
    }
    struct json *message = json_get(result, TEXT("message"));
    if (message && message->kind == JSON_STRING)
        message->string = one_line(message->string);
    return true;
}

static bool actor_poll(struct script_js *self, struct script_actor_turn *turn, struct slice *error) {
    JSContextRef context = self->context;
    struct actor_waiting_call_list *pending = &self->waiting_calls;
    while (pending->count) {
        struct script_actor_result result = {};
        uint32_t i = 0;
        for (; i < pending->count; i++) {
            JSValueRef exception = nullptr;
            JSValueRef answer = JSObjectCallAsFunction(context, pending->at[i].read, nullptr, 0, nullptr,
                                                      &exception);
            if (exception || !answer) {
                *error = exception ? value_text(context, exception) : TEXT("app.ts did not return a result");
                return false;
            }
            if (JSValueIsUndefined(context, answer))
                continue;
            TRY(read_result(self, answer, &result.result, error));
            break;
        }
        if (i == pending->count) {
            if (self->waiting_requests.count)
                break;
            i = 0;
            result.unsettled = true;
        }
        result.id = pending->at[i].id;
        PUSH(&turn->results, result);
        JSValueUnprotect(context, pending->at[i].read);
        // The actor fills each vacated promise slot from the tail before scanning again.
        pending->at[i] = pending->at[--pending->count];
    }
    // The first turn also reports rejections raised while loading the module.
    turn->faults = TAKE(&self->faults);
    if (self->dropped_faults) {
        PUSH(&turn->faults, format("{} actor diagnostics dropped", self->dropped_faults));
        self->dropped_faults = 0;
    }
    return true;
}

static JSValueRef permits(JSContextRef context, JSObjectRef function, JSObjectRef,
                          size_t count, const JSValueRef args[], JSValueRef *) {
    struct script_js *self = JSObjectGetPrivate(function);
    struct slice outside = TEXT("outside_grant");
    if (!self || count < 2)
        return JSValueMakeBoolean(context, false);
    struct slice operation = value_text(context, args[0]);
    if (slice_is(operation, "decode")) {
        struct u8_list bytes = {};
        if (!js_bytes(context, args[1], &bytes))
            return JSValueMakeUndefined(context);
        return js_json(context, json_text(lossy_utf8((const char *)bytes.at, bytes.count)));
    }
    struct slice target = value_text(context, args[1]);
    if (slice_is(operation, "fetch")) {
        if (self->actor && !self->active)
            return refusal(context, TEXT("Call fetch inside the actor source"), TEXT(""), TEXT(""), TEXT(""));
        if (!self->active || (!self->actor && !self->one_shot))
            return capability_denied(context, TEXT("net.fetch"), outside);
        if (count == 2)
            return JSValueMakeBoolean(context, true);
        struct grants_origin origin;
        struct slice error = {}, verb = value_text(context, args[2]);
        struct http_method_option method = http_method_parse(verb);
        if (!method.some)
            return refusal(context, format("unsupported HTTP method `{}`", verb), TEXT(""), TEXT(""), TEXT(""));
        if (count == 4) {
            struct slice path = value_text(context, args[3]);
            struct grants_operation read = {.kind = GRANTS_OPERATION_FS_READ, .fs_read = {path}};
            struct slice_option invalid = app_file_app_path_refusal(TEXT("exactBodyFrom"), path);
            if (invalid.some)
                return refusal(context, invalid.value, TEXT(""), TEXT(""), TEXT(""));
            if (!grant_set_permits(&self->grants->allowed, &read))
                return capability_denied(context, TEXT("fs.read"), outside);
            if (self->actor || self->fetch)
                return refusal(context, format("exactBodyFrom: {}: `exact open` and `exact test` have no app files "
                                               "to send. Try the rest of the function here, and the upload in the app",
                                               path),
                               TEXT(""), TEXT(""), TEXT(""));
        }
        struct web_url url = {};
        if (!web_url_parse(target, &url, &error))
            return refusal(context, format("bad URL: {}", error), TEXT(""), TEXT(""), TEXT(""));
        if (url.username.length || url.password.some)
            return refusal(context, TEXT("URL must not contain userinfo"), TEXT(""), TEXT(""), TEXT(""));
        if (!grants_origin_of(target, &origin, &error))
            return refusal(context, format("bad URL: {}", error), TEXT(""), TEXT(""), TEXT(""));
        if (!slice_in(origin.scheme, "http", "https"))
            return refusal(context, TEXT("HTTP fetch requires http or https URL"), TEXT(""), TEXT(""), TEXT(""));
        struct grants_operation request = {
            .kind = GRANTS_OPERATION_FETCH_METHOD, .fetch_method = {origin, method.value},
        };
        if (!grant_set_permits(&self->grants->allowed, &request)) {
            EACH (candidate, HTTP_METHOD_ALL) {
                request.fetch_method.method = *candidate;
                if (grant_set_permits(&self->grants->allowed, &request))
                    return capability_denied(context, TEXT("net.fetch"), TEXT("method_denied"));
            }
            return capability_denied(context, TEXT("net.fetch"), outside);
        }
        if (count == 5 && self->actor)
            return script_actor_request(self, http_method_as_str(method.value), url.text, args[3], args[4]);
        if (count == 5 && self->fetch)
            return script_request(self, http_method_as_str(method.value), url.text, args[3], args[4]);
        self->withheld = true;
        return JSValueMakeBoolean(context, true);
    }
    struct grants_operation keep = {.kind = GRANTS_OPERATION_SECRET_KEEP, .secret_keep = {target}};
    if (!self->active || !grant_set_permits(&self->grants->allowed, &keep))
        return capability_denied(context, TEXT("secret.keep"), outside);
    const struct slice *policy = slice_slice_map_get(self->grants->presence, target);
    if (policy && policy->length)
        return refusal(context, format("`{}` needs a person's action and a prompt, which this host cannot show",
                                       target), TEXT("PresenceRequired"), TEXT(""), TEXT(""));
    if (!self->one_shot && !slice_is(operation, "read"))
        return capability_denied(context, TEXT("secret.keep"), outside);
    if (slice_is(operation, "write")) {
        struct slice text = value_text(context, args[2]);
        if (text.length > 65536)
            return refusal(context, format("`{}` takes at most 65536 UTF-8 bytes, not {}", target, text.length),
                           TEXT("TooLarge"), TEXT(""), TEXT(""));
        struct json value;
        struct slice why;
        if (json_parse(text, &value, &why)
            && (value.kind == JSON_STRING || value.kind == JSON_ARRAY || value.kind == JSON_OBJECT))
            remember_leaves(self, target, &value);
        else
            remember_text(self, target, text);
    }
    return JSValueMakeBoolean(context, true);
}

static bool script_js_open_internal(struct slice program, const struct script_grants *grants, bool actor,
                                    struct script_js **out, struct slice *error) {
    *out = nullptr;
    if (actor && grants->presence.count) {
        *error = TEXT("This host cannot load `exact:secrets`. Rebuild for a host that keeps secrets.");
        return false;
    }
    set_limit_fn limit = (set_limit_fn)dlsym(RTLD_DEFAULT, "JSContextGroupSetExecutionTimeLimit");
    if (!limit) {
        *error = TEXT("JavaScriptCore cannot bound execution of app.ts on this host");
        return false;
    }
    set_rejection_fn set_rejection =
        actor ? (set_rejection_fn)dlsym(RTLD_DEFAULT, "JSGlobalContextSetUnhandledRejectionCallback") : nullptr;
    if (actor && !set_rejection) {
        *error = TEXT("JavaScriptCore cannot capture unhandled promise rejections for dataActor on this host");
        return false;
    }
    struct script_js *self = NEW(struct script_js);
    *self = (struct script_js){.grants = grants, .actor = actor};
    self->group = JSContextGroupCreate();
    self->context = JSGlobalContextCreateInGroup(self->group, nullptr);
    limit(self->group, 1.0, stop_execution, nullptr);
    if (actor) {
        JSClassDefinition definition = kJSClassDefinitionEmpty;
        definition.callAsFunction = rejection_report;
        JSClassRef cls = JSClassCreate(&definition);
        JSObjectRef report = JSObjectMake(self->context, cls, self);
        JSClassRelease(cls);
        JSStringRef source = js_string(TEXT(
            "(report => {"
            " const getOwn = Object.getOwnPropertyDescriptor;"
            " const prototype = Object.getPrototypeOf;"
            " const names = new Map([Error, TypeError, RangeError, ReferenceError, SyntaxError,"
            "   EvalError, URIError, AggregateError].map(type => [type.prototype, type.name]));"
            " const errorName = names.get.bind(names);"
            " const take = Function.prototype.call.bind(String.prototype.slice);"
            " return function (promise, reason) {"
            "  let message = 'JavaScript promise rejected';"
            "  if (typeof reason === 'string') message = reason;"
            "  else if (reason !== null && (typeof reason === 'object' || typeof reason === 'function')) {"
            "   try {"
            "    const descriptor = getOwn(reason, 'message');"
            "    const data = descriptor && getOwn(descriptor, 'value');"
            "    if (data && typeof data.value === 'string') {"
            "     const name = errorName(prototype(reason));"
            "     const text = take(data.value, 0, 512);"
            "     message = name ? (text ? name + ': ' + text : name) : text;"
            "    }"
            "   } catch {}"
            "  }"
            "  report(take(message, 0, 512));"
            " };"
            "})"));
        JSValueRef callback_error = nullptr;
        JSValueRef factory_value =
            JSEvaluateScript(self->context, source, nullptr, nullptr, 1, &callback_error);
        JSStringRelease(source);
        if (callback_error || !factory_value || !JSValueIsObject(self->context, factory_value)) {
            *error = callback_error ? value_text(self->context, callback_error)
                                    : TEXT("Could not create the promise rejection callback");
            script_js_close(self);
            return false;
        }
        JSObjectRef factory = JSValueToObject(self->context, factory_value, nullptr);
        JSValueRef callback_args[] = {report};
        JSValueRef callback = JSObjectCallAsFunction(self->context, factory, nullptr, 1, callback_args,
                                                     &callback_error);
        if (callback_error || !callback || !JSValueIsObject(self->context, callback)) {
            *error = callback_error ? value_text(self->context, callback_error)
                                    : TEXT("Could not create the promise rejection callback");
            script_js_close(self);
            return false;
        }
        JSValueProtect(self->context, callback);
        set_rejection(self->context, JSValueToObject(self->context, callback, nullptr), &callback_error);
        JSValueUnprotect(self->context, callback);
        if (callback_error) {
            *error = value_text(self->context, callback_error);
            script_js_close(self);
            return false;
        }
    }
    struct builder script = {};
    put_format(&script, "((load) => (check) => {{\nconst codeLimit = {};\n", MAX_CALL_FAILURE_CODE_BYTES);
    put(&script, actor ? TEXT("const actor = true;\n") : TEXT("const actor = false;\n"));
    put(&script, TEXT(
        "const secrets = new Map();\n"
        "const stringify = JSON.stringify;\n"
        "const referenceError = ReferenceError.prototype;\n"
        "const {entries, freeze, getOwnPropertyDescriptor, getPrototypeOf, hasOwn} = Object;\n"
        "const denials = new WeakSet();\n"
        "const brand = denials.add.bind(denials), isDenial = denials.has.bind(denials);\n"
        "function sourceCode(error) {\n"
        "  if (error === null || (typeof error !== 'object' && typeof error !== 'function') || isDenial(error)) return;\n"
        "  let at = error;\n"
        "  for (let depth = 0; at != null && depth < 32; depth++) {\n"
        "    const field = getOwnPropertyDescriptor(at, 'code');\n"
        "    if (field) {\n"
        "      if (hasOwn(field, 'value') && typeof field.value === 'string' && field.value.length <= codeLimit)\n"
        "        return field.value;\n"
        "      return;\n"
        "    }\n"
        "    at = getPrototypeOf(at);\n"
        "  }\n"
        "}\n"
        "const TextDecoder = class {\n"
        "  decode(input = new Uint8Array()) {\n"
        "    const bytes = ArrayBuffer.isView(input)\n"
        "      ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength) : new Uint8Array(input);\n"
        "    return check('decode', bytes);\n"
        "  }\n"
        "};\n"
        "function admit(...args) {\n"
        "  const failure = check(...args);\n"
        "  if (failure === true) return;\n"
        "  if (actor && failure && typeof failure.then === 'function') return failure;\n"
        "  if (hasOwn(failure, 'status')) return failure;\n"
        "  const error = new TypeError(failure.message);\n"
        "  if (failure.code) error.code = failure.code;\n"
        "  if (hasOwn(failure, 'cap')) {\n"
        "    brand(error);\n"
        "    error.reason = failure.reason;\n"
        "    error.cap = failure.cap;\n"
        "    freeze(error);\n"
        "  }\n"
        "  throw error;\n"
        "}\n"
        "const transport = new Set(['connection','content-length','expect','host','keep-alive',\n"
        "                           'te','trailer','transfer-encoding','upgrade']);\n"
        "function transformHttpResponse(reply, request) {\n"
        "  if (actor && reply && typeof reply.then === 'function')\n"
        "    return reply.then(value => transformHttpResponse(value, request), message => { throw new TypeError(message); });\n"
        "  if (!reply) return new Promise(() => {});\n"
        "  const bytes = new Uint8Array(reply.body);\n"
        "  if (request === null || typeof request !== 'object') return new TextDecoder().decode(bytes);\n"
        "  reply.body = bytes.buffer;\n"
        "  freeze(Object.setPrototypeOf(reply.headers, null));\n"
        "  freeze(reply.setCookies);\n"
        "  return freeze(reply);\n"
        "}\n"
        "const __exact_http = Object.freeze({ fetch(url, request, text) {\n"
        "  if (actor && typeof url !== 'string') throw new TypeError('fetch requires a URL');\n"
        "  if (actor && (request === null || typeof request !== 'object'))\n"
        "    throw new TypeError('Use await fetch(url, {method, headers, body}) in dataActor');\n"
        "  if (typeof url !== 'string') throw new TypeError('http.fetch(url, method?) requires a URL');\n"
        "  const options = request !== null && typeof request === 'object' ? request : {\n"
        "    method: typeof request === 'string' ? request : 'GET',\n"
        "    body: typeof text === 'string' ? text : ''\n"
        "  };\n"
        "  const {method = 'GET', exactBodyFrom: file} = options;\n"
        "  if (typeof method !== 'string') throw new TypeError('fetch: method must be a string');\n"
        "  let path = file;\n"
        "  if (file !== undefined) {\n"
        "    if (/^(get|head)$/i.test(method)) throw new TypeError('fetch: a GET or HEAD request cannot have a body');\n"
        "    if (file !== null && typeof file === 'object') {\n"
        "      path = file.path;\n"
        "      const {start = 0, end} = file;\n"
        "      if (!Number.isSafeInteger(start) || start < 0) throw new TypeError('exactBodyFrom: invalid start');\n"
        "      if (end !== undefined && (!Number.isSafeInteger(end) || end < start))\n"
        "        throw new TypeError('exactBodyFrom: invalid end');\n"
        "    }\n"
        "    if (typeof path !== 'string') throw new TypeError('exactBodyFrom must be an app:/ path or { path, start, end }');\n"
        "  }\n"
        "  const body = options.body;\n"
        "  if (file !== undefined && body !== undefined)\n"
        "    throw new TypeError('fetch: a request has one body: body or exactBodyFrom');\n"
        "  if (options.exactBodyTo !== undefined) throw new Error('Unsupported HTTP file transfer');\n"
        "  if (body !== undefined && typeof body !== 'string' && !(body instanceof ArrayBuffer)\n"
        "      && !ArrayBuffer.isView(body)) throw new TypeError('fetch: invalid request body');\n"
        "  const {headers = {}} = options;\n"
        "  if (!headers || typeof headers !== 'object') throw new TypeError('fetch: headers must be an object');\n"
        "  const pairs = entries(headers);\n"
        "  for (const [,value] of pairs) if (typeof value !== 'string')\n"
        "      throw new TypeError('fetch: each header value must be a string');\n"
        "  admit('fetch', url);\n"
        "  for (const [name,value] of pairs) {\n"
        "    if (!name || /[^a-zA-Z0-9!#$%&'*+.^_`|~-]/.test(name) || /[\\x00-\\x08\\x0a-\\x1f\\x7f]/.test(value))\n"
        "      throw new TypeError('invalid request header ' + stringify(name));\n"
        "    const lower = name.toLowerCase();\n"
        "    if (transport.has(lower)) throw new TypeError('the transport sets the `' + lower + '` header');\n"
        "  }\n"
        "  const raw = body === undefined ? '' : typeof body === 'string' ? body\n"
        "    : ArrayBuffer.isView(body) ? new Uint8Array(body.buffer, body.byteOffset, body.byteLength)\n"
        "    : new Uint8Array(body);\n"
        "  const reply = file === undefined ? admit('fetch', url, method, stringify(pairs), raw)\n"
        "                                   : admit('fetch', url, method, path);\n"
        "  return transformHttpResponse(reply, request);\n"
        "}});\n"
        "const __exact_secrets = Object.freeze({\n"
        "  async read(name) {\n"
        "    if (typeof name !== 'string') throw new TypeError('secrets.read requires a string name');\n"
        "    admit('read', name);\n"
        "    return secrets.get(name) ?? null;\n"
        "  },\n"
        "  async write(name, value) {\n"
        "    if (typeof name !== 'string') throw new TypeError('secrets.write requires a string name');\n"
        "    if (typeof value !== 'string') throw new TypeError('secrets.write(name, value) requires a string value');\n"
        "    admit('write', name, value);\n"
        "    secrets.set(name, value);\n"
        "  },\n"
        "  async remove(name) {\n"
        "    if (typeof name !== 'string') throw new TypeError('secrets.remove requires a string name');\n"
        "    admit('remove', name);\n"
        "    secrets.delete(name);\n"
        "  }\n"
        "});\n"
        "const ExactApp = load(__exact_http, __exact_secrets, TextDecoder);\n"
        "return (name, args) => {\n"
        "  if (!hasOwn(ExactApp, name) || typeof ExactApp[name] !== 'function')\n"
        "    throw new Error('Missing app.ts export: ' + name);\n"
        "  let result;\n"
        "  (async () => {\n"
        "    try {\n"
        "      const value = await (0, ExactApp[name])(...args);\n"
        "      result = stringify({ok:true, value});\n"
        "    } catch (e) {\n"
        "      let code;\n"
        "      try { code = sourceCode(e); } catch {}\n"
        "      let message;\n"
        "      try { message = String(e); } catch { message = 'JavaScript exception'; }\n"
        "      try {\n"
        "        const prefix = \"ReferenceError: Can't find variable: \";\n"
        "        if (message.startsWith(prefix) && getPrototypeOf(e) === referenceError)\n"
        "          message = 'ReferenceError: ' + message.slice(prefix.length) + ' is not defined';\n"
        "      } catch {}\n"
        "      result = stringify({ok:false, message, code});\n"
        "    }\n"
        "  })();\n"
        "  return () => result;\n"
        "};\n})((__exact_http, __exact_secrets, TextDecoder) => {\n"));
    put(&script, program);
    put(&script, TEXT("\nreturn ExactApp;\n})"));
    JSStringRef source = js_string(built(&script));
    JSValueRef exception = nullptr;
    JSValueRef value = JSEvaluateScript(self->context, source, nullptr, nullptr, 1, &exception);
    JSStringRelease(source);
    if (!exception && value && JSValueIsObject(self->context, value)) {
        JSClassDefinition definition = kJSClassDefinitionEmpty;
        definition.callAsFunction = permits;
        JSClassRef cls = JSClassCreate(&definition);
        JSValueRef check = JSObjectMake(self->context, cls, self);
        JSClassRelease(cls);
        JSObjectRef load = JSValueToObject(self->context, value, nullptr);
        value = JSObjectCallAsFunction(self->context, load, nullptr, 1, &check, &exception);
    }
    if (exception || !value || !JSValueIsObject(self->context, value)) {
        *error = exception ? value_text(self->context, exception) : TEXT("Could not load app.ts");
        script_js_close(self);
        return false;
    }
    self->invoke = JSValueToObject(self->context, value, nullptr);
    JSValueProtect(self->context, self->invoke);
    *out = self;
    return true;
}

bool script_js_open(struct slice program, const struct script_grants *grants, struct script_js **out,
                    struct slice *error) {
    return script_js_open_internal(program, grants, false, out, error);
}

static bool call_arguments(JSContextRef context, struct slice source, const struct json *arguments,
                           JSValueRef args[2], struct slice *error) {
    JSStringRef name = js_string(source);
    JSStringRef encoded = js_string(json_print(*arguments));
    args[0] = JSValueMakeString(context, name);
    args[1] = JSValueMakeFromJSONString(context, encoded);
    JSStringRelease(encoded);
    JSStringRelease(name);
    if (!args[1] || !JSValueIsArray(context, args[1])) {
        *error = TEXT("Expected an argument list for app.ts");
        return false;
    }
    return true;
}

bool script_js_call(struct script_js *self, struct slice source, bool one_shot,
                    const struct script_fetch *fetch, const struct json *arguments,
                    struct json *result, struct slice *error) {
    JSContextRef context = self->context;
    JSValueRef args[2];
    TRY(call_arguments(context, source, arguments, args, error));
    JSValueRef exception = nullptr;
    self->one_shot = one_shot;
    self->fetch = fetch;
    self->active = true;
    JSValueRef read = JSObjectCallAsFunction(context, self->invoke, nullptr, 2, args, &exception);
    self->active = false;
    self->fetch = nullptr;
    if (self->fetch_error.length) {
        *error = self->fetch_error;
        return false;
    }
    if (self->withheld) {
        *result = OBJECT({TEXT("withheld"), json_bool(true)});
        return true;
    }
    if (exception || !read || !JSValueIsObject(context, read)) {
        *error = exception ? value_text(context, exception) : TEXT("app.ts did not return a result");
        return false;
    }
    // JavaScriptCore drains promise jobs when the outer call returns. This host has no I/O loop.
    JSObjectRef get = JSValueToObject(context, read, nullptr);
    JSValueRef answer = JSObjectCallAsFunction(context, get, nullptr, 0, nullptr, &exception);
    if (exception || !answer || !JSValueIsString(context, answer)) {
        *error = format("app.ts export {} did not settle without host I/O", source);
        return false;
    }
    return read_result(self, answer, result, error);
}

bool script_js_actor_open(struct slice program, const struct script_grants *grants, struct script_js **out,
                          struct slice *error) {
    return script_js_open_internal(program, grants, true, out, error);
}

bool script_js_actor_call(struct script_js *self, uint64_t id, struct slice source,
                          const struct json *arguments, struct script_actor_turn *turn, struct slice *error) {
    *turn = (struct script_actor_turn){};
    if (!self || !self->actor) {
        *error = TEXT("Expected a dataActor JavaScript context");
        return false;
    }
    JSContextRef context = self->context;
    JSValueRef args[2];
    TRY(call_arguments(context, source, arguments, args, error));
    JSValueRef exception = nullptr;
    self->active = true;
    self->actor_turn = turn;
    JSValueRef read = JSObjectCallAsFunction(context, self->invoke, nullptr, 2, args, &exception);
    if (exception || !read || !JSValueIsObject(context, read)) {
        self->active = false;
        self->actor_turn = nullptr;
        *error = exception ? value_text(context, exception) : TEXT("app.ts did not return a result");
        return false;
    }
    JSObjectRef getter = JSValueToObject(context, read, nullptr);
    JSValueProtect(context, getter);
    PUSH(&self->waiting_calls, {id, getter});
    bool ok = actor_poll(self, turn, error);
    self->active = false;
    self->actor_turn = nullptr;
    return ok;
}

bool script_js_actor_answer(struct script_js *self, uint64_t id, const struct api_reply *reply,
                            struct script_actor_turn *turn, struct slice *error) {
    *turn = (struct script_actor_turn){};
    if (!self || !self->actor) {
        *error = TEXT("Expected a dataActor JavaScript context");
        return false;
    }
    struct actor_waiting_request *request = actor_request_by_id(self, id);
    if (!request) {
        *error = format("Unknown dataActor request {}", id);
        return false;
    }
    JSContextRef context = self->context;
    JSObjectRef settle = request->resolve;
    JSValueRef value;
    if (reply->kind == API_REPLY_FAILED) {
        settle = request->reject;
        JSStringRef text = js_string(reply->failed.message);
        value = JSValueMakeString(context, text);
        JSStringRelease(text);
    } else if (reply->kind == API_REPLY_RESPONSE) {
        value = js_json(context,
                        http_response_json(reply->response.status, reply->response.headers, reply->response.body));
    } else {
        *error = TEXT("Expected an HTTP response or failure for a dataActor request");
        return false;
    }
    uint32_t index = (uint32_t)(request - self->waiting_requests.at);
    JSObjectRef resolve = request->resolve, reject = request->reject;
    REMOVE(&self->waiting_requests, index, 1);
    self->active = true;
    self->actor_turn = turn;
    JSValueRef exception = nullptr;
    JSObjectCallAsFunction(context, settle, nullptr, 1, &value, &exception);
    JSValueUnprotect(context, resolve);
    JSValueUnprotect(context, reject);
    bool ok = actor_poll(self, turn, error);
    self->active = false;
    self->actor_turn = nullptr;
    if (exception) {
        *error = value_text(context, exception);
        return false;
    }
    return ok;
}
#else
bool script_js_open(struct slice, const struct script_grants *, struct script_js **out, struct slice *error) {
    *out = nullptr;
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

bool script_js_call(struct script_js *, struct slice, bool, const struct script_fetch *,
                    const struct json *, struct json *, struct slice *error) {
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

bool script_js_actor_open(struct slice, const struct script_grants *, struct script_js **out, struct slice *error) {
    *out = nullptr;
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

bool script_js_actor_call(struct script_js *, uint64_t, struct slice, const struct json *,
                          struct script_actor_turn *, struct slice *error) {
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

bool script_js_actor_answer(struct script_js *, uint64_t, const struct api_reply *,
                            struct script_actor_turn *, struct slice *error) {
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

void script_js_close(struct script_js *) {}
#endif
