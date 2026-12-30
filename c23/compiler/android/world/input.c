// android/shell/src/android/events.rs and game/android/src/input.rs
#include "host.h"
#include <dlfcn.h>
#include <math.h>
#include <string.h>

void world_inputs(struct world *w) {
    w->motion = dlsym(RTLD_DEFAULT, "AMotionEvent_fromJava");
    w->key = dlsym(RTLD_DEFAULT, "AKeyEvent_fromJava");
    w->release_event = dlsym(RTLD_DEFAULT, "AInputEvent_release");
    if (!w->release_event || !w->motion || !w->key) {
        w->motion = nullptr;
        w->key = nullptr;
    }
    for (unsigned i = 0; i < 16; i++)
        w->pointers[i] = -1;
}

static bool moving(struct world_event event) {
    return (event.kind == WORLD_TOUCH && event.touch.phase == WORLD_MOVE) || event.kind == WORLD_AXIS;
}

static bool append(struct world *w, struct world_event event) {
    if (w->event_count == WORLD_EVENTS) {
        // Make room for terminal events before admitting a new sample.
        size_t i = 0;
        while (i < w->event_count && !moving(w->events[i]))
            i++;
        if (i == w->event_count) {
            if (!moving(event)) {
                w->failure = "The Android game could not drain its event queue.";
                world_signal(w);
            }
            return false;
        }
        w->event_count--;
        memmove(&w->events[i], &w->events[i + 1], (w->event_count - i) * sizeof event);
    }
    w->events[w->event_count++] = event;
    world_signal(w);
    return true;
}

static bool contact(struct world *w, struct world_event event) {
    int32_t id = event.touch.id;
    if (id < 0 || id >= 32)
        return false;
    unsigned count = EXACT_GAME_MULTI_TOUCH ? 16 : 1;
    unsigned slot = count, free_slot = count;
    bool held = false;
    for (unsigned i = 0; i < count; i++) {
        held |= w->pointers[i] >= 0;
        if (w->pointers[i] == id)
            slot = i;
        if (w->pointers[i] < 0 && free_slot == count)
            free_slot = i;
    }
    float x = event.touch.x / w->view.scale, y = event.touch.y / w->view.scale;
    bool finite = isfinite(x) && isfinite(y);
    if (event.touch.phase == WORLD_DOWN) {
        if (!finite || (!EXACT_GAME_MULTI_TOUCH && !event.touch.primary))
            return false;
        if (event.touch.primary) {
            if (held)
                append(w, (struct world_event){.kind = WORLD_CANCEL,
                                               .input_ns = event.input_ns, .wall_ns = event.wall_ns});
            for (unsigned i = 0; i < count; i++)
                w->pointers[i] = -1;
            slot = 0;
        } else if (slot == count) {
            slot = free_slot;
        } else {
            struct world_event cancel = event;
            cancel.touch.id = slot;
            cancel.touch.phase = WORLD_CANCELLED;
            cancel.touch.x = w->last[slot][0];
            cancel.touch.y = w->last[slot][1];
            append(w, cancel);
        }
        if (slot < count)
            w->pointers[slot] = id;
    }
    if (slot == count || (!finite && event.touch.phase == WORLD_MOVE))
        return false;
    if (finite) {
        w->last[slot][0] = x;
        w->last[slot][1] = y;
    }
    event.touch.x = w->last[slot][0];
    event.touch.y = w->last[slot][1];
    event.touch.id = slot;
    if (event.touch.phase == WORLD_UP || event.touch.phase == WORLD_CANCELLED)
        w->pointers[slot] = -1;
    return append(w, event);
}

bool world_push(struct world *w, struct world_event event) {
    if (!w)
        return false;
    if (!event.input_ns)
        event.input_ns = world_now(CLOCK_MONOTONIC);
    event.wall_ns = world_wall(w);
    pthread_mutex_lock(&w->lock);
    bool accepted = false;
    if (!w->closed && !w->destroyed) {
        if (event.kind == WORLD_RESUME)
            w->resumed = true;
        if (event.kind == WORLD_PAUSE || event.kind == WORLD_STOP)
            w->resumed = false;
        if (event.kind == WORLD_FOCUS)
            w->focused = event.focus;
        if (event.kind == WORLD_CANCEL || !w->focused || !w->resumed)
            for (unsigned i = 0; i < 16; i++)
                w->pointers[i] = -1;
        if (event.kind == WORLD_START)
            w->memory = 0;
        if (event.kind == WORLD_PRESSURE) {
            if (event.pressure.memory != UINT8_MAX)
                w->memory = event.pressure.memory;
            if (event.pressure.thermal != UINT8_MAX)
                w->thermal = event.pressure.thermal;
            event.pressure.memory = w->memory;
            event.pressure.thermal = w->thermal;
        }
        if (event.kind < WORLD_TOUCH || event.kind == WORLD_PAD_REMOVED || (w->focused && w->resumed))
            accepted = event.kind == WORLD_TOUCH ? contact(w, event) : append(w, event);
    }
    pthread_mutex_unlock(&w->lock);
    return accepted;
}

struct input {
    JNIEnv *env;
    jobject event;
    jclass cls;
    const AInputEvent *ndk;
};

static jmethodID lookup(struct input *e, const char *name, const char *signature) {
    JNIEnv *env = e->env;
    if ((*env)->ExceptionCheck(env))
        return nullptr;
    return (*env)->GetMethodID(env, e->cls, name, signature);
}

static jint number(struct input *e, const char *name) {
    jmethodID id = lookup(e, name, "()I");
    return id ? (*e->env)->CallIntMethod(e->env, e->event, id) : 0;
}

static uint64_t stamp(struct input *e, bool motion) {
    if (e->ndk)
        return motion ? AMotionEvent_getEventTime(e->ndk) : AKeyEvent_getEventTime(e->ndk);
    jmethodID id = lookup(e, "getEventTime", "()J");
    return id ? (uint64_t)(*e->env)->CallLongMethod(e->env, e->event, id) * 1000000 : 0;
}

static bool connected(struct input *e) {
    jmethodID id = lookup(e, "getDevice", "()Landroid/view/InputDevice;");
    return id && (*e->env)->CallObjectMethod(e->env, e->event, id);
}

static bool claims(jint key) {
    return (key >= 7 && key <= 16) || (key >= 19 && key <= 22) || (key >= 29 && key <= 54)
           || (key >= 57 && key <= 62) || key == 66 || key == 67 || key == 111 || key == 113 || key == 114;
}

static bool key(struct world *w, struct input *e) {
    const AInputEvent *a = e->ndk;
    jint source = a ? AInputEvent_getSource(a) : number(e, "getSource");
    jint code = a ? AKeyEvent_getKeyCode(a) : number(e, "getKeyCode");
    jint action = a ? AKeyEvent_getAction(a) : number(e, "getAction");
    jint repeat = a ? AKeyEvent_getRepeatCount(a) : number(e, "getRepeatCount");
    if (action != 0 && action != 1)
        return false;
    struct world_event event = {.input_ns = stamp(e, false)};
    event.device = a ? AInputEvent_getDeviceId(a) : number(e, "getDeviceId");
    if (source & 0x01000600) {
        static const int buttons[] = {96, 97, 99, 100, 102, 103, 104, 105, 109, 108, 106,
                                      107, 19, 20, 21, 22, 110};
        if (!connected(e))
            return false;
        for (unsigned i = 0; i < sizeof buttons / sizeof *buttons; i++) {
            if (buttons[i] == code) {
                event.kind = WORLD_BUTTON;
                event.control.index = i;
                event.control.value = action == 0;
                return (action == 0 && repeat > 0) || world_push(w, event);
            }
        }
        return false;
    }
    if (!claims(code))
        return false;
    jint flags = a ? AKeyEvent_getFlags(a) : number(e, "getFlags");
    event.kind = WORLD_KEY;
    event.key.code = code;
    event.key.repeat = repeat;
    event.key.scan = a ? AKeyEvent_getScanCode(a) : number(e, "getScanCode");
    event.key.phase = action == 0 ? WORLD_DOWN : flags & 32 ? WORLD_CANCELLED : WORLD_UP;
    return !(*e->env)->ExceptionCheck(e->env) && world_push(w, event);
}

static float axis(struct input *e, jmethodID id, jint which) {
    if (e->ndk)
        return AMotionEvent_getAxisValue(e->ndk, which, 0);
    return (*e->env)->CallFloatMethod(e->env, e->event, id, which);
}

static bool joystick(struct world *w, struct input *e) {
    int source = e->ndk ? AInputEvent_getSource(e->ndk) : number(e, "getSource");
    if (!(source & 0x01000000) || !connected(e))
        return false;
    struct world_event event = {.kind = WORLD_AXIS, .input_ns = stamp(e, true)};
    event.device = e->ndk ? AInputEvent_getDeviceId(e->ndk) : number(e, "getDeviceId");
    jmethodID method = e->ndk ? nullptr : lookup(e, "getAxisValue", "(I)F");
    if (!method && !e->ndk)
        return false;
    static const int axes[] = {0, 1, 11, 14, 17, 18};
    bool accepted = false;
    for (int i = 0; i < 6; i++) {
        float value = axis(e, method, axes[i]);
        if ((*e->env)->ExceptionCheck(e->env))
            return false;
        if (i >= 4 && value == 0)
            value = axis(e, method, i == 4 ? 23 : 22);
        if ((*e->env)->ExceptionCheck(e->env))
            return false;
        if (isfinite(value)) {
            event.control.index = i;
            event.control.value = value;
            accepted |= world_push(w, event);
        }
    }
    return accepted;
}

static bool touch(struct world *w, struct input *e) {
    JNIEnv *env = e->env;
    const AInputEvent *a = e->ndk;
    int action = a ? AMotionEvent_getAction(a) : number(e, "getAction");
    int flags = a ? AMotionEvent_getFlags(a) : number(e, "getFlags");
    int count = a ? (int)AMotionEvent_getPointerCount(a) : number(e, "getPointerCount");
    int history = a ? (int)AMotionEvent_getHistorySize(a) : number(e, "getHistorySize");
    if (count < 0 || count > 32 || history < 0 || history > INT16_MAX)
        return false;
    int index = (action >> 8) & 255;
    action &= 255;
    if (action > 6 || action == 4)
        return false;
    jmethodID pid = nullptr, px = nullptr, py = nullptr, hx = nullptr, hy = nullptr, ht = nullptr;
    if (!a) {
        pid = lookup(e, "getPointerId", "(I)I");
        px = lookup(e, "getX", "(I)F");
        py = lookup(e, "getY", "(I)F");
        hx = lookup(e, "getHistoricalX", "(II)F");
        hy = lookup(e, "getHistoricalY", "(II)F");
        ht = lookup(e, "getHistoricalEventTime", "(I)J");
        if (!pid || !px || !py || !hx || !hy || !ht)
            return false;
    }
    bool accepted = false;
    for (int h = 0; h <= history; h++) {
        bool past = h < history;
        uint64_t time = past ? a ? (uint64_t)AMotionEvent_getHistoricalEventTime(a, h)
                                 : (uint64_t)(*env)->CallLongMethod(env, e->event, ht, h) * 1000000
                             : stamp(e, true);
        if ((*env)->ExceptionCheck(env))
            return false;
        int kind = past ? 2 : action;
        if (kind == 3 || (!count && kind == 0)) {
            accepted |= world_push(w, (struct world_event){.kind = WORLD_CANCEL, .input_ns = time});
            continue;
        }
        for (int p = 0; p < count; p++) {
            if (kind != 2 && p != (kind <= 1 ? 0 : index))
                continue;
            struct world_event event = {.kind = WORLD_TOUCH, .input_ns = time};
            event.touch.primary = kind == 0;
            event.touch.phase = kind == 2 ? WORLD_MOVE : kind == 0 || kind == 5 ? WORLD_DOWN
                                      : flags & 32 ? WORLD_CANCELLED : WORLD_UP;
            if (a) {
                event.touch.id = AMotionEvent_getPointerId(a, p);
                event.touch.x = past ? AMotionEvent_getHistoricalX(a, p, h) : AMotionEvent_getX(a, p);
                event.touch.y = past ? AMotionEvent_getHistoricalY(a, p, h) : AMotionEvent_getY(a, p);
            } else {
                event.touch.id = (*env)->CallIntMethod(env, e->event, pid, p);
                if ((*env)->ExceptionCheck(env))
                    return false;
                event.touch.x = past ? (*env)->CallFloatMethod(env, e->event, hx, p, h)
                                     : (*env)->CallFloatMethod(env, e->event, px, p);
                if ((*env)->ExceptionCheck(env))
                    return false;
                event.touch.y = past ? (*env)->CallFloatMethod(env, e->event, hy, p, h)
                                     : (*env)->CallFloatMethod(env, e->event, py, p);
                if ((*env)->ExceptionCheck(env))
                    return false;
            }
            accepted |= world_push(w, event);
        }
    }
    return accepted;
}

static bool dispatch(JNIEnv *env, jlong handle, jobject raw, bool (*apply)(struct world *, struct input *)) {
    struct world *w = (struct world *)handle;
    if (!w || !raw)
        return false;
    struct input e = {.env = env, .event = raw, .cls = (*env)->GetObjectClass(env, raw)};
    if (!e.cls)
        return false;
    if (w->motion) {
        e.ndk = (apply == key ? w->key : w->motion)(env, raw);
        if (!e.ndk)
            return false;
    }
    bool accepted = apply(w, &e);
    if (e.ndk)
        w->release_event(e.ndk);
    return accepted;
}

jboolean world_key(JNIEnv *env, jclass, jlong handle, jobject event) {
    return dispatch(env, handle, event, key);
}

jboolean world_touch(JNIEnv *env, jclass, jlong handle, jobject event) {
    return dispatch(env, handle, event, touch);
}

jboolean world_motion(JNIEnv *env, jclass, jlong handle, jobject event) {
    return dispatch(env, handle, event, joystick);
}

void world_pad_removed(JNIEnv *, jclass, jlong handle, jint device) {
    world_push((struct world *)handle, (struct world_event){.kind = WORLD_PAD_REMOVED, .device = device});
}
