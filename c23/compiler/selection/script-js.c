#if defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_OSX
#include <JavaScriptCore/JavaScript.h>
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

bool script_js_open(struct slice program, struct script_js **out, struct slice *error) {
    *out = nullptr;
    set_limit_fn limit = (set_limit_fn)dlsym(RTLD_DEFAULT, "JSContextGroupSetExecutionTimeLimit");
    if (!limit) {
        *error = TEXT("JavaScriptCore cannot bound execution of app.ts on this host");
        return false;
    }
    struct script_js *self = NEW(struct script_js);
    self->group = JSContextGroupCreate();
    self->context = JSGlobalContextCreateInGroup(self->group, nullptr);
    limit(self->group, 1.0, stop_execution, nullptr);
    struct builder script = {};
    put(&script, TEXT("(() => {\n"));
    put(&script, program);
    put(&script, TEXT(
        "\nreturn (name, args) => {\n"
        "  if (!Object.hasOwn(ExactApp, name) || typeof ExactApp[name] !== 'function')\n"
        "    throw new Error('Missing app.ts export: ' + name);\n"
        "  let result;\n"
        "  (async () => {\n"
        "    try {\n"
        "      const value = await (0, ExactApp[name])(...args);\n"
        "      result = JSON.stringify({ok:true, value});\n"
        "    } catch (e) {\n"
        "      let code;\n"
        "      try { if (typeof e?.code === 'string') code = e.code; } catch {}\n"
        "      result = JSON.stringify({ok:false, message:String(e), code});\n"
        "    }\n"
        "  })();\n"
        "  return () => result;\n"
        "};\n})()"));
    JSStringRef source = js_string(built(&script));
    JSValueRef exception = nullptr;
    JSValueRef value = JSEvaluateScript(self->context, source, nullptr, nullptr, 1, &exception);
    JSStringRelease(source);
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

bool script_js_call(struct script_js *self, struct slice source, const struct json *arguments,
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
    JSValueRef read = JSObjectCallAsFunction(context, self->invoke, nullptr, 2, args, &exception);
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
bool script_js_open(struct slice, struct script_js **out, struct slice *error) {
    *out = nullptr;
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

bool script_js_call(struct script_js *, struct slice, const struct json *, struct json *,
                    struct slice *error) {
    *error = TEXT("Hostless app.ts execution requires JavaScriptCore on macOS");
    return false;
}

void script_js_close(struct script_js *) {}
#endif
