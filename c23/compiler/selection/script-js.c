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

#if defined(__APPLE__) && TARGET_OS_OSX

typedef void (*set_limit_fn)(JSContextGroupRef, double, bool (*)(JSContextRef, void *), void *);

struct script_js {
    JSContextGroupRef group;
    JSGlobalContextRef context;
    JSObjectRef invoke;
    const struct grant_set *grants;
    bool active, one_shot, withheld;
};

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

static JSValueRef permits(JSContextRef context, JSObjectRef function, JSObjectRef,
                          size_t count, const JSValueRef args[], JSValueRef *) {
    struct script_js *self = JSObjectGetPrivate(function);
    JSValueRef denied = JSValueMakeBoolean(context, false);
    if (!self || !self->active || count < 2)
        return denied;
    for (size_t i = 0; i < count; i++)
        if (!JSValueIsString(context, args[i]))
            return denied;
    struct slice operation = value_text(context, args[0]);
    struct slice target = value_text(context, args[1]);
    if (slice_is(operation, "fetch")) {
        if (!self->one_shot || (count != 3 && count != 4))
            return denied;
        struct grants_origin origin;
        struct slice error;
        struct http_method_option method = http_method_parse(value_text(context, args[2]));
        if (!method.some || !grants_origin_of(target, &origin, &error))
            return denied;
        struct grants_operation request = {
            .kind = GRANTS_OPERATION_FETCH_METHOD, .fetch_method = {origin, method.value},
        };
        if (!grant_set_permits(self->grants, &request))
            return denied;
        if (count == 4) {
            struct slice path = value_text(context, args[3]);
            struct grants_operation read = {.kind = GRANTS_OPERATION_FS_READ, .fs_read = {path}};
            if (method.value == HTTP_METHOD_GET || method.value == HTTP_METHOD_HEAD
                || !grant_set_permits(self->grants, &read))
                return denied;
        }
        self->withheld = true;
        return JSValueMakeBoolean(context, true);
    }
    if (!slice_is(operation, "read") && !(self->one_shot && slice_in(operation, "write", "remove")))
        return denied;
    if (slice_is(operation, "write") && (count != 3 || value_text(context, args[2]).length > 65536))
        return denied;
    struct grants_operation keep = {.kind = GRANTS_OPERATION_SECRET_KEEP, .secret_keep = {target}};
    return JSValueMakeBoolean(context, grant_set_permits(self->grants, &keep));
}

bool script_js_open(struct slice program, const struct grant_set *grants, struct script_js **out,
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
    put(&script, TEXT(
        "((load) => (permits) => {\n"
        "const secrets = new Map();\n"
        "const stringify = JSON.stringify;\n"
        "const __exact_http = Object.freeze({ fetch(url, options) {\n"
        "  if (options !== undefined && (options === null || typeof options !== 'object'))\n"
        "    throw new TypeError('http.fetch options must be an object');\n"
        "  const method = options?.method ?? 'GET';\n"
        "  const file = options?.exactBodyFrom;\n"
        "  if (options?.exactBodyTo !== undefined || (file !== undefined && options.body !== undefined))\n"
        "    throw new Error('Unsupported HTTP file transfer');\n"
        "  if (!(file === undefined ? permits('fetch', url, method) : permits('fetch', url, method, file)))\n"
        "    throw new Error('HTTP request refused');\n"
        "  return new Promise(() => {});\n"
        "}});\n"
        "const __exact_secrets = Object.freeze({\n"
        "  async read(name) {\n"
        "    if (!permits('read', name)) throw new Error('Secret read refused');\n"
        "    return secrets.get(name) ?? null;\n"
        "  },\n"
        "  async write(name, value) {\n"
        "    if (!permits('write', name, value)) throw new Error('Secret write refused');\n"
        "    secrets.set(name, value);\n"
        "  },\n"
        "  async remove(name) {\n"
        "    if (!permits('remove', name)) throw new Error('Secret removal refused');\n"
        "    secrets.delete(name);\n"
        "  }\n"
        "});\n"
        "const ExactApp = load(__exact_http, __exact_secrets);\n"
        "return (name, args) => {\n"
        "  if (!Object.hasOwn(ExactApp, name) || typeof ExactApp[name] !== 'function')\n"
        "    throw new Error('Missing app.ts export: ' + name);\n"
        "  let result;\n"
        "  (async () => {\n"
        "    try {\n"
        "      const value = await (0, ExactApp[name])(...args);\n"
        "      result = stringify({ok:true, value});\n"
        "    } catch (e) {\n"
        "      let code;\n"
        "      try { if (typeof e?.code === 'string') code = e.code; } catch {}\n"
        "      result = stringify({ok:false, message:String(e), code});\n"
        "    }\n"
        "  })();\n"
        "  return () => result;\n"
        "};\n})((__exact_http, __exact_secrets) => {\n"));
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
                    const struct json *arguments, struct json *result, struct slice *error) {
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
    self->active = true;
    JSValueRef read = JSObjectCallAsFunction(context, self->invoke, nullptr, 2, args, &exception);
    self->active = false;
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
    return json_parse(value_text(context, answer), result, error);
}
#else
bool script_js_open(struct slice, const struct grant_set *, struct script_js **out, struct slice *error) {
    *out = nullptr;
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

bool script_js_call(struct script_js *, struct slice, bool, const struct json *, struct json *,
                    struct slice *error) {
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

void script_js_close(struct script_js *) {}
#endif
