// android/shell/src/android.rs, android/world_surface.rs and boundary/handlers.rs
#include "host.h"
#include <android/api-level.h>
#include <android/asset_manager_jni.h>
#include <android/native_window_jni.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool bind(JNIEnv *env, struct world *w, jobject host) {
    jclass cls = (*env)->GetObjectClass(env, host);
    if (!cls)
        return false;
    return (w->status = (*env)->GetMethodID(env, cls, "onNativeStatus", "(Ljava/lang/String;)V"))
           && (w->record = (*env)->GetMethodID(env, cls, "onNativeRecord", "(Ljava/lang/String;)V"))
           && (w->haptics = (*env)->GetMethodID(env, cls, "onNativeHapticsAvailable", "()V"))
           && (w->shape = (*env)->GetMethodID(env, cls, "onNativeShapeLine", "(Ljava/lang/String;FZ)[B"))
           && (w->glyph = (*env)->GetMethodID(env, cls, "onNativeRasterizeGlyph", "(IIF)[B"));
}

static bool init_lock(struct world *w) {
    pthread_condattr_t attr;
    if (pthread_condattr_init(&attr))
        return false;
    bool ok = !pthread_condattr_setclock(&attr, CLOCK_MONOTONIC) && !pthread_mutex_init(&w->lock, nullptr);
    if (ok && pthread_cond_init(&w->changed, &attr)) {
        pthread_mutex_destroy(&w->lock);
        ok = false;
    }
    pthread_condattr_destroy(&attr);
    return ok;
}

static jlong open_world(JNIEnv *env, jclass, jobject host, jstring name, jobject assets, jstring files) {
    if (!host || !name || !assets || !files)
        return 0;
    struct world *w = calloc(1, sizeof *w);
    if (!w || !init_lock(w)) {
        free(w);
        return 0;
    }
    w->refs = 1;
    w->launch = world_now(CLOCK_REALTIME) - world_now(CLOCK_BOOTTIME);
    w->view.scale = 1;
    world_inputs(w);
    if ((*env)->GetJavaVM(env, &w->vm) != JNI_OK || !bind(env, w, host)
        || !(w->host = (*env)->NewWeakGlobalRef(env, host))
        || !(w->assets = (*env)->NewGlobalRef(env, assets))) {
        world_release(env, w);
        return 0;
    }
    struct world_bytes game = world_string(env, name);
    bool matches = game.size == sizeof EXACT_WORLD_NAME - 1
                   && !memcmp(game.data, EXACT_WORLD_NAME, game.size);
    free((void *)game.data);
    const char *failure = "The packaged game does not match the Android world table.";
    if (!matches || (*env)->ExceptionCheck(env))
        goto failed;
    struct world_bytes path = world_string(env, files);
    w->files = (char *)path.data;
    failure = "Cannot open the game's private files and assets.";
    if (!path.size || path.data[0] != '/' || memchr(path.data, 0, path.size)
        || !(w->manager = AAssetManager_fromJava(env, assets)))
        goto failed;
    w->product = exact_world_game();
    failure = "The Android world archive has an incompatible game interface.";
    if (!w->product || w->product->version != 1 || !w->product->name
        || strcmp(w->product->name, EXACT_WORLD_NAME) || !w->product->open || !w->product->close
        || !w->product->attach || !w->product->detach || !w->product->frame)
        goto failed;

    pthread_t thread;
    failure = "Cannot start the Android game thread.";
    w->refs = 2;
    if (pthread_create(&thread, nullptr, world_run, w)) {
        w->refs = 1;
        goto failed;
    }
    pthread_detach(thread);
    // Wait for thread attachment only. Shader I/O and the device mount stay off the UI thread.
    pthread_mutex_lock(&w->lock);
    while (!w->started)
        pthread_cond_wait(&w->changed, &w->lock);
    bool attached = w->attached;
    pthread_mutex_unlock(&w->lock);
    if (attached)
        return (jlong)w;
    w->refs = 1;
failed:
    if (!(*env)->ExceptionCheck(env))
        world_status(&(struct world_context){w, env}, failure);
    world_release(env, w);
    return 0;
}

static struct world_holder *holder(struct world *w, jlong token) {
    for (unsigned i = 0; i < WORLD_WINDOWS; i++)
        if (w->windows[i].token == token)
            return &w->windows[i];
    return nullptr;
}

static void created(JNIEnv *env, jclass, jlong handle, jlong token, jobject surface) {
    struct world *w = (struct world *)handle;
    if (!w || !token)
        return;
    ANativeWindow *window = surface ? ANativeWindow_fromSurface(env, surface) : nullptr;
    pthread_mutex_lock(&w->lock);
    if (!w->destroyed && !w->closed && !holder(w, token)) {
        struct world_holder *slot = holder(w, 0);
        if (!window || !slot) {
            w->failure = window ? "Too many live Android display surfaces." : "Restore the display surface.";
            world_signal(w);
        } else {
            *slot = (struct world_holder){.token = token, .window = window};
            w->staged = token;
            window = nullptr;
        }
    }
    pthread_mutex_unlock(&w->lock);
    if (window)
        ANativeWindow_release(window);
}

static void refuse(JNIEnv *env, const char *reason) {
    if (!(*env)->ExceptionCheck(env)) {
        jclass cls = (*env)->FindClass(env, "java/lang/IllegalStateException");
        if (cls)
            (*env)->ThrowNew(env, cls, reason);
    }
}

static bool publish(struct world *w, struct world_holder *slot, float density, const uint32_t safe[4]) {
    struct world_view view = {.pixels = {slot->width, slot->height}, .scale = density};
    if (!isfinite(density) || density <= 0)
        return false;
    for (unsigned i = 0; i < 2; i++) {
        float px = view.pixels[i];
        view.points[i] = px / density;
        if (roundf(view.points[i] * density) != px)
            return false;
    }
    for (unsigned i = 0; i < 4; i++) {
        view.safe[i] = safe[i] / density;
        if (!isfinite(view.safe[i]))
            return false;
    }
    if (w->observed && slot->token && slot->width && slot->height) {
        if (w->published != slot->token || memcmp(&w->view, &view, sizeof view)) {
            w->view = view;
            w->published = slot->token;
            w->revision++;
            world_signal(w);
        }
        if (w->staged == slot->token)
            w->staged = 0;
    }
    return true;
}

static void changed(JNIEnv *env, jclass, jlong handle, jlong token, jint, jint width, jint height,
                    jfloat density) {
    struct world *w = (struct world *)handle;
    if (!w || !token)
        return;
    bool valid = true;
    pthread_mutex_lock(&w->lock);
    struct world_holder *slot = holder(w, token);
    if (slot && !w->destroyed && (token == w->staged || token == w->published)) {
        valid = width > 0 && width <= 8192 && height > 0 && height <= 8192;
        slot->width = valid ? width : 0;
        slot->height = valid ? height : 0;
        if (valid)
            valid = publish(w, slot, density, w->safe);
        if (!valid && token == w->published) {
            w->published = 0;
            if (!w->staged)
                w->staged = token;
            world_signal(w);
        }
    }
    pthread_mutex_unlock(&w->lock);
    if (!valid)
        refuse(env, "The surface needs a supported size and a positive display density.");
}

static void insets(JNIEnv *env, jclass, jlong handle, jobject status, jobject navigation, jobject caption,
                   jobject cutout, jfloat density) {
    struct world *w = (struct world *)handle;
    if (!w)
        return;
    jobject sources[] = {status, navigation, caption, cutout};
    const char *sides[] = {"top", "right", "bottom", "left"};
    uint32_t safe[4] = {};
    jclass cls = (*env)->FindClass(env, "android/graphics/Insets");
    if (!cls)
        return;
    for (unsigned i = 0; i < 4; i++) {
        jfieldID field = (*env)->GetFieldID(env, cls, sides[i], "I");
        if (!field)
            return;
        for (unsigned j = 0; j < 4; j++) {
            jint value = sources[j] ? (*env)->GetIntField(env, sources[j], field) : -1;
            if (value < 0) {
                refuse(env, "Android display insets cannot be negative.");
                return;
            }
            if ((uint32_t)value > safe[i])
                safe[i] = value;
        }
    }
    pthread_mutex_lock(&w->lock);
    bool observed = w->observed;
    w->observed = true;
    struct world_holder *slot = w->staged ? holder(w, w->staged) : nullptr;
    if ((!slot || !slot->width) && w->published)
        slot = holder(w, w->published);
    struct world_holder initial = {.width = 1, .height = 1};
    bool valid = publish(w, slot ? slot : &initial, density, safe);
    if (valid) {
        memcpy(w->safe, safe, sizeof safe);
        if (!w->published)
            w->view.scale = density;
    } else {
        w->observed = observed;
    }
    pthread_mutex_unlock(&w->lock);
    if (!valid)
        refuse(env, "Cannot project Android insets at this density.");
}

// Java can deliver a holder callback after the Activity has been destroyed.
static jlong retire(JNIEnv *env, jlong handle, jlong token) {
    struct world *w = (struct world *)handle;
    if (!w)
        return 0;
    pthread_mutex_lock(&w->lock);
    struct world_holder *slot = token ? holder(w, token) : nullptr;
    if (!token) {
        w->destroyed = true;
        world_signal(w);
    } else if (slot) {
        if (w->staged == token)
            w->staged = 0;
        if (w->published == token)
            w->published = 0;
        ANativeWindow_release(slot->window);
        *slot = (struct world_holder){};
        world_signal(w);
        struct timespec until;
        clock_gettime(CLOCK_MONOTONIC, &until);
        until.tv_sec++;
        while (w->active == token && !w->closed)
            if (pthread_cond_timedwait(&w->changed, &w->lock, &until))
                break;
    }
    bool keep = !w->destroyed;
    for (unsigned i = 0; i < WORLD_WINDOWS; i++)
        keep |= w->windows[i].token != 0;
    pthread_mutex_unlock(&w->lock);
    if (!keep)
        world_release(env, w);
    return keep ? handle : 0;
}

static jlong surface_destroyed(JNIEnv *env, jclass, jlong handle, jlong token) {
    return token ? retire(env, handle, token) : handle;
}

static jlong destroy(JNIEnv *env, jclass, jlong handle) {
    return retire(env, handle, 0);
}

static void start(JNIEnv *, jclass, jlong h) {
    world_push((struct world *)h, (struct world_event){.kind = WORLD_START});
}

static void stop(JNIEnv *, jclass, jlong h) {
    world_push((struct world *)h, (struct world_event){.kind = WORLD_STOP});
}

static void pause_world(JNIEnv *, jclass, jlong h) {
    world_push((struct world *)h, (struct world_event){.kind = WORLD_PAUSE});
}

static void resume(JNIEnv *, jclass, jlong h) {
    world_push((struct world *)h, (struct world_event){.kind = WORLD_RESUME});
}

static void focus(JNIEnv *, jclass, jlong h, jboolean focused) {
    world_push((struct world *)h, (struct world_event){.kind = WORLD_FOCUS, .focus = focused});
}

static void trim(JNIEnv *, jclass, jlong h, jint level) {
    uint8_t pressure = 0;
    if (android_get_device_api_level() < 34)
        pressure = level == 5 ? 1 : level == 10 ? 2 : level == 15 ? 3 : 0;
    world_push((struct world *)h, (struct world_event){.kind = WORLD_PRESSURE,
                                                       .pressure = {pressure, UINT8_MAX}});
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *) {
    JNIEnv *env = nullptr;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK)
        return JNI_ERR;
    jclass cls = (*env)->FindClass(env, "dev/exact/shell/ExactWorldSurface");
    if (!cls)
        return JNI_ERR;
    static const JNINativeMethod methods[] = {
        {"nativeOpen", "(Ldev/exact/shell/ExactWorldSurface;Ljava/lang/String;"
                       "Landroid/content/res/AssetManager;Ljava/lang/String;)J", open_world},
        {"nativePostMessage", "(JLjava/lang/String;)I", world_post},
        {"nativeSurfaceCreated", "(JJLandroid/view/Surface;)V", created},
        {"nativeSurfaceChanged", "(JJIIIF)V", changed},
        {"nativeSurfaceDestroyed", "(JJ)J", surface_destroyed},
        {"nativeInsets", "(JLandroid/graphics/Insets;Landroid/graphics/Insets;"
                         "Landroid/graphics/Insets;Landroid/graphics/Insets;F)V", insets},
        {"nativeStart", "(J)V", start},
        {"nativeStop", "(J)V", stop},
        {"nativePause", "(J)V", pause_world},
        {"nativeResume", "(J)V", resume},
        {"nativeDestroy", "(J)J", destroy},
        {"nativeWindowFocus", "(JZ)V", focus},
        {"nativeTrimMemory", "(JI)V", trim},
        {"nativeTouch", "(JLandroid/view/MotionEvent;)Z", world_touch},
        {"nativeKey", "(JLandroid/view/KeyEvent;)Z", world_key},
        {"nativeGenericMotion", "(JLandroid/view/MotionEvent;)Z", world_motion},
        {"nativePadRemoved", "(JI)V", world_pad_removed},
        {"nativeTakeHaptics", "(J[B[F[F)I", world_haptics},
    };
    jint status = (*env)->RegisterNatives(env, cls, methods, sizeof methods / sizeof *methods);
    (*env)->DeleteLocalRef(env, cls);
    return status == JNI_OK ? JNI_VERSION_1_6 : JNI_ERR;
}
