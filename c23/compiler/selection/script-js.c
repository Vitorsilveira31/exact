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
#include "../base/file.h"
#include "../base/outside.h"

#if defined(__APPLE__) && TARGET_OS_OSX

typedef void (*set_limit_fn)(JSContextGroupRef, double, bool (*)(JSContextRef, void *), void *);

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
    bool active, one_shot, withheld;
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
    struct json fields = {};
    struct slice why = {};
    struct slice_slice_pair_list headers = {};
    if (!json_parse(value_text(context, pairs), &fields, &why) || fields.kind != JSON_ARRAY)
        return refusal(context, TEXT("invalid HTTP headers"), TEXT(""), TEXT(""), TEXT(""));
    EACH (pair, fields.array) {
        if (pair->kind != JSON_ARRAY || pair->array.count != 2
            || pair->array.at[0].kind != JSON_STRING || pair->array.at[1].kind != JSON_STRING)
            return refusal(context, TEXT("invalid HTTP header"), TEXT(""), TEXT(""), TEXT(""));
        PUSH(&headers, {pair->array.at[0].string, pair->array.at[1].string});
    }
    struct u8_list body = {};
    if (JSValueIsString(context, data))
        body = bytes_of_text(value_text(context, data));
    else if (!js_bytes(context, data, &body))
        return refusal(context, TEXT("invalid HTTP body"), TEXT(""), TEXT(""), TEXT(""));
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
    struct json received = json_object();
    struct slice_list cookies = {};
    EACH (header, reply.response.headers) {
        struct slice name = slice_ascii_lower(header->first);
        if (slice_is(name, "set-cookie"))
            PUSH(&cookies, header->second);
        struct json *prior = json_get(&received, name);
        struct slice value = prior ? format("{}, {}", prior->string, header->second) : header->second;
        json_set(&received, name, json_text(value));
    }
    return js_json(context, OBJECT({TEXT("status"), json_u64(reply.response.status)},
                                   {TEXT("headers"), received},
                                   {TEXT("setCookies"), json_texts(cookies)},
                                   {TEXT("body"), session_json_bytes(reply.response.body)}));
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
        if (!self->active || !self->one_shot)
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
            if (self->fetch)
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

bool script_js_open(struct slice program, const struct script_grants *grants, struct script_js **out,
                    struct slice *error) {
    *out = nullptr;
    set_limit_fn limit = (set_limit_fn)dlsym(RTLD_DEFAULT, "JSContextGroupSetExecutionTimeLimit");
    if (!limit) {
        *error = TEXT("JavaScriptCore cannot bound execution of app.ts on this host");
        return false;
    }
    struct script_js *self = NEW(struct script_js);
    *self = (struct script_js){.grants = grants};
    self->group = JSContextGroupCreate();
    self->context = JSGlobalContextCreateInGroup(self->group, nullptr);
    limit(self->group, 1.0, stop_execution, nullptr);
    struct builder script = {};
    put_format(&script, "((load) => (check) => {{\nconst codeLimit = {};\n", MAX_CALL_FAILURE_CODE_BYTES);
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
        "const __exact_http = Object.freeze({ fetch(url, request, text) {\n"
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
        "  if (!reply) return new Promise(() => {});\n"
        "  const bytes = new Uint8Array(reply.body);\n"
        "  if (request === null || typeof request !== 'object') return new TextDecoder().decode(bytes);\n"
        "  reply.body = bytes.buffer;\n"
        "  freeze(Object.setPrototypeOf(reply.headers, null));\n"
        "  freeze(reply.setCookies);\n"
        "  return freeze(reply);\n"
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

bool script_js_call(struct script_js *self, struct slice source, bool one_shot,
                    const struct script_fetch *fetch, const struct json *arguments,
                    struct json *result, struct slice *error) {
    JSContextRef context = self->context;
    JSStringRef name = js_string(source);
    JSStringRef encoded = js_string(json_print(*arguments));
    JSValueRef args[] = {JSValueMakeString(context, name), JSValueMakeFromJSONString(context, encoded)};
    JSStringRelease(encoded);
    JSStringRelease(name);
    if (!args[1] || !JSValueIsArray(context, args[1])) {
        *error = TEXT("Expected an argument list for app.ts");
        return false;
    }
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
    TRY(json_parse(value_text(context, answer), result, error));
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

void script_js_close(struct script_js *) {}
#endif
