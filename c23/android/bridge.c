#include <string.h>
#include <stdlib.h>
#include "dev_exact_c23_Native.h"
#include "exact.h"
#define EX_CONFIG
#include <app.h>
#undef EX_CONFIG

static_assert(EX_COLUMN == dev_exact_c23_Native_COLUMN && EX_ROW == dev_exact_c23_Native_ROW &&
              EX_TEXT == dev_exact_c23_Native_TEXT && EX_BUTTON == dev_exact_c23_Native_BUTTON &&
              EX_INPUT == dev_exact_c23_Native_INPUT && EX_TOGGLE == dev_exact_c23_Native_TOGGLE);
static_assert(EX_SCROLL_EVENT == dev_exact_c23_Native_SCROLL);

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_inputEvents(JNIEnv *, jclass) {
#ifdef EX_NATIVE_INPUT_EVENTS
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fieldFocus(JNIEnv *, jclass, jint node,
                                                             jint related, jint entering) {
    return ex_field_focus(node, related, entering);
}

#ifdef EX_WORKER_READS
static JavaVM *worker_vm;
static jbyteArray utf8(JNIEnv *env, const char *s);

static int android_worker(const char *name, const char *args, int mutation, char *reply, int cap) {
    JNIEnv *env;
    if ((*worker_vm)->GetEnv(worker_vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK ||
        (*env)->ExceptionCheck(env) || (*env)->PushLocalFrame(env, 5) < 0) return -1;
    int length = -1;
    jclass host = (*env)->FindClass(env, "dev/exact/c23/Native");
    jmethodID method = host ? (*env)->GetStaticMethodID(env, host, "invokeWorker", "([B[BZ)[B") : NULL;
    jbyteArray op = method ? utf8(env, name) : NULL;
    jbyteArray input = op ? utf8(env, args) : NULL;
    if (input) {
        jbyteArray bytes = (*env)->CallStaticObjectMethod(env, host, method, op, input, (jboolean)mutation);
        if (!(*env)->ExceptionCheck(env) && bytes) {
            length = (*env)->GetArrayLength(env, bytes);
            if (length > 0 && length < cap)
                (*env)->GetByteArrayRegion(env, bytes, 0, length, (jbyte *)reply);
        }
    }
    (*env)->PopLocalFrame(env, NULL);
    return length;
}
#endif

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_initLanguage(JNIEnv *env, jclass, jstring tag) {
#ifdef EX_WORKER_READS
    if ((*env)->GetJavaVM(env, &worker_vm) != JNI_OK) return;
    ex_set_worker(android_worker);
#endif
#ifdef EX_LANGUAGES
    const char *language = (*env)->GetStringUTFChars(env, tag, NULL);
    if (!language) return;
    ex_language(language);
    (*env)->ReleaseStringUTFChars(env, tag, language);
#else
    (void)env; (void)tag;
#endif
    ex_init();
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_beginGeometry(JNIEnv *, jclass, jint source) {
#ifdef EX_BOX_COUNT
    return ex_read_boxes(source) != 0;
#else
    (void)source;
    return JNI_FALSE;
#endif
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_setGeometry(JNIEnv *, jclass, jint i,
                                                            jfloat x, jfloat y, jfloat w, jfloat h) {
#ifdef EX_BOX_COUNT
    ex_box(i, x, y, w, h, w, h);
#else
    (void)i; (void)x; (void)y; (void)w; (void)h;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_count(JNIEnv *, jclass) {
    return ex_count();
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_modern(JNIEnv *, jclass) {
    return ex_modern() != 0;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_prevented(JNIEnv *, jclass) {
    return ex_prevented() != 0;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_chatHistory(JNIEnv *, jclass) {
#ifdef EX_CHAT_HISTORY
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_playlist(JNIEnv *, jclass) {
#ifdef EX_PLAYER
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_openDocument(JNIEnv *env, jclass, jbyteArray bytes) {
    int n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n <= 0 || n > 1048576) return ex_open_document(NULL, 0);
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return 0;
    int result = ex_open_document((const char *)data, n);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_shortcut(JNIEnv *env, jclass, jint i, jstring key, jint modifiers) {
    const char *name = (*env)->GetStringUTFChars(env, key, NULL);
    if (!name) return 0;
    int result = ex_shortcut(i, name, modifiers);
    (*env)->ReleaseStringUTFChars(env, key, name);
    return result;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_localChat(JNIEnv *, jclass) {
#ifdef EX_LOCAL_CHAT
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_chatFeed(JNIEnv *env, jclass, jint i, jint token,
                                                          jbyteArray bytes, jboolean last) {
    int n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n > dev_exact_c23_Native_MAX_RESPONSE) return 0;
    if (!n) return ex_chat_feed(i, token, NULL, 0, last);
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return 0;
    int result = ex_chat_feed(i, token, (const char *)data, n, last);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return result;
}

JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_meterFraction(JNIEnv *, jclass, jint i) {
    return ex_meter_fraction(i);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_meterPinch(JNIEnv *, jclass, jint i, jdouble scale) {
    return ex_meter_pinch(i, scale);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_meterTap(JNIEnv *, jclass, jint i) {
    return ex_message(i, "tap");
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_requestCount(JNIEnv *, jclass) {
    return ex_request_count();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_streamCount(JNIEnv *, jclass) {
    return ex_stream_count();
}

JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_streamTimestamp(JNIEnv *, jclass, jint i) {
    return ex_stream_timestamp(i);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_streamData(JNIEnv *env, jclass, jint i, jint token,
                                                           jbyteArray bytes, jint size, jint boundary) {
    if (!bytes || size < 0 || size > (*env)->GetArrayLength(env, bytes)) return 0;
    if (!size) return ex_stream_data(i, token, NULL, 0, boundary);
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return 0;
    int result = ex_stream_data(i, token, (const unsigned char *)data, size, boundary);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_streamError(JNIEnv *env, jclass, jint i, jint token,
                                                            jstring reason) {
    const char *code = reason ? (*env)->GetStringUTFChars(env, reason, NULL) : NULL;
    if (reason && !code) return 0;
    int result = ex_stream_error(i, token, code);
    if (reason) (*env)->ReleaseStringUTFChars(env, reason, code);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_geoToken(JNIEnv *, jclass) {
    return ex_geo_token();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_takeFocus(JNIEnv *, jclass) {
    return ex_take_focus();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_frameCount(JNIEnv *, jclass) {
    return ex_frame_count();
}

static jbyteArray copy_data(JNIEnv *env, int length, const unsigned char *data) {
    if (length <= 0 || !data) return NULL;
    jbyteArray bytes = (*env)->NewByteArray(env, length);
    if (bytes) (*env)->SetByteArrayRegion(env, bytes, 0, length, (const jbyte *)data);
    return bytes;
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_asset(JNIEnv *env, jclass, jint i) {
    return copy_data(env, ex_asset_size(i), ex_asset_data(i));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_faceCount(JNIEnv *, jclass) {
    return ex_face_count();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_faceWeight(JNIEnv *, jclass, jint j) {
    return ex_face_weight(j);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_faceItalic(JNIEnv *, jclass, jint j) {
    return ex_face_italic(j);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_faceData(JNIEnv *env, jclass, jint i) {
    return copy_data(env, ex_face_size(i), ex_face_data(i));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_wantsViewport(JNIEnv *, jclass) {
    return ex_wants_viewport();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_flowLine(JNIEnv *, jclass, jint i, jdouble x, jdouble y,
                                                         jdouble width, jdouble height) {
    return ex_flow_line(i, x, y, width, height);
}

JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_flowLeft(JNIEnv *, jclass, jint i) {
    return ex_flow_left(i);
}

JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_flowRight(JNIEnv *, jclass, jint i) {
    return ex_flow_right(i);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_viewport(JNIEnv *, jclass, jint width, jint height,
                                                         jint reduced, jint pointer) {
    return ex_viewport(width, height, reduced, pointer);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_pointer(JNIEnv *, jclass, jint i, jint kind,
                                                        jdouble x, jdouble y) {
    return ex_pointer(i, kind, x, y);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_key(JNIEnv *env, jclass, jint i, jstring key, jint shift) {
    if (!key) return 0;
    // Logical names such as ArrowRight are ASCII.
    const char *name = (*env)->GetStringUTFChars(env, key, NULL);
    if (!name) return 0;
    int result = ex_key(i, name, shift);
    (*env)->ReleaseStringUTFChars(env, key, name);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_timerCount(JNIEnv *, jclass) {
    return ex_timer_count();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_geoStatus(JNIEnv *, jclass, jint available, jint state,
                                                          jint accuracy) {
    return ex_geo_status(available, state, accuracy);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_geoReply(JNIEnv *env, jclass, jint token,
                                                         jdouble lat, jdouble lon, jstring error) {
    // The module's error codes are ASCII. A successful fix passes NULL.
    const char *code = error ? (*env)->GetStringUTFChars(env, error, NULL) : NULL;
    if (error && !code) return 0;
    int result = ex_geo_reply(token, lat, lon, code);
    if (error) (*env)->ReleaseStringUTFChars(env, error, code);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_respond(JNIEnv *env, jclass, jint slot, jint token,
                                                       jbyteArray bytes) {
    jsize n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (!n || n > dev_exact_c23_Native_MAX_RESPONSE) return ex_respond(slot, token, NULL, 0);
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return 0;
    int accepted = ex_respond(slot, token, (const char *)data, n);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return accepted;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_canBack(JNIEnv *, jclass) {
    return ex_can_back();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_back(JNIEnv *, jclass) {
    return ex_back();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_dialog(JNIEnv *, jclass) {
    return ex_dialog();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_dismiss(JNIEnv *, jclass) {
    return ex_dismiss();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_modal(JNIEnv *, jclass) {
    return ex_modal();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_wake(JNIEnv *, jclass) {
    return ex_wake();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_orientation(JNIEnv *, jclass) {
    return ex_orientation();
}

#define INT_AS(name, fn)                                                               \
    JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_##name(JNIEnv *, jclass, jint i) { \
        return ex_##fn(i);                                                            \
    }
#define INT_METHOD(name) INT_AS(name, name)

INT_METHOD(kind)
INT_METHOD(parent)
INT_METHOD(start)
INT_METHOD(width)
INT_METHOD(height)
INT_AS(fullWidth, full_width)
INT_AS(fullHeight, full_height)
INT_AS(fontSize, font_size)
INT_AS(marginTop, margin_top)
INT_AS(minZero, min_zero)
INT_METHOD(gap)
INT_METHOD(padding)
INT_METHOD(flex)
INT_METHOD(heading)
INT_METHOD(visible)
INT_AS(surfaceCount, surface_count)
INT_METHOD(disabled)
INT_METHOD(checked)
INT_METHOD(selected)
INT_METHOD(absolute)
INT_METHOD(inset)
INT_AS(eventMask, event_mask)
INT_METHOD(radio)
INT_METHOD(pressed)
INT_METHOD(press)
INT_METHOD(submit)
INT_AS(fieldCommit, field_commit)
INT_AS(acceptsSubmit, accepts_submit)

INT_AS(isSwitch, switch)
INT_AS(commitOnly, commit_only)
INT_AS(hasText, has_text)
INT_AS(paddingTop, padding_top)
INT_AS(paddingX, padding_x)
INT_AS(richButton, rich_button)
INT_METHOD(tabular)
INT_AS(framePercent, frame_percent)
INT_AS(timerDelay, timer_delay)
INT_AS(timerToken, timer_token)
INT_AS(timerFire, timer_fire)
INT_METHOD(svg)
INT_METHOD(pressable)
INT_AS(listRows, list_rows)
INT_AS(listEnd, list_end)
INT_AS(textFragments, text_fragments)
INT_AS(listCount, list_count)

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_listBind(JNIEnv *, jclass, jint i, jint row) {
    return ex_list_bind(i, row);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_listOffset(JNIEnv *, jclass, jint i, jint row) {
    return ex_list_offset(i, row);
}
INT_AS(requestToken, request_token)
INT_AS(streamToken, stream_token)
INT_AS(streamFrames, stream_frames)
INT_AS(styleCount, style_count)
INT_AS(gestureMask, gesture_mask)
INT_AS(terminalFrame, terminal_frame)

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_terminalTick(JNIEnv *, jclass, jint i, jdouble ms) {
    return ex_terminal_tick(i, ms);
}
JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_terminalSize(JNIEnv *, jclass, jint i) {
    return ex_terminal_size(i);
}
JNIEXPORT void JNICALL Java_dev_exact_c23_Native_terminalZoom(JNIEnv *, jclass, jint i, jdouble factor) {
    ex_terminal_zoom(i, factor);
}
JNIEXPORT void JNICALL Java_dev_exact_c23_Native_terminalScroll(JNIEnv *, jclass, jint i, jdouble lines) {
    ex_terminal_scroll(i, lines);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_gesture(JNIEnv *, jclass, jint i, jint kind,
        jdouble x, jdouble y, jdouble scale, jdouble vx, jdouble vy, jdouble vs) {
    return ex_gesture(i, kind, x, y, scale, vx, vy, vs);
}

static jbyteArray utf8(JNIEnv *env, const char *s) {
    jsize size = (jsize)strlen(s);
    jbyteArray bytes = (*env)->NewByteArray(env, size);
    if (bytes && size) (*env)->SetByteArrayRegion(env, bytes, 0, size, (const jbyte *)s);
    return bytes;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_duo(JNIEnv *,jclass) {
#ifdef EX_DUO
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_duoSegments(JNIEnv *,jclass,jint h,jint v) {
    return ex_duo_segments(h,v);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_duoFocus(JNIEnv *,jclass,jint node,jint focused) {
    return ex_duo_focus(node,focused);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_duoTakeBlur(JNIEnv *,jclass) {
    return ex_duo_take_blur();
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_duoFrame(JNIEnv *,jclass,jint node,jdouble x,
                                                          jdouble y,jdouble width,jdouble height) {
    ex_duo_frame(node,x,y,width,height);
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_caltrain(JNIEnv *,jclass) {
#ifdef EX_CALTRAIN
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_trainFocus(JNIEnv *,jclass,jint node,jint focused) {
    return ex_train_focus(node,focused);
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_shop(JNIEnv *, jclass) {
#ifdef EX_SHOP
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_shopMore(JNIEnv *, jclass, jint node) {
    return ex_shop_more(node);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_shopScroll(JNIEnv *, jclass, jint node,
                                                          jdouble x,jdouble width) {
    return ex_shop_scroll(node,x,width);
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_sheet(JNIEnv *, jclass) {
#ifdef EX_SHEET
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_sheetToken(JNIEnv *, jclass, jint slot) {
    return ex_sheet_token(slot);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_sheetArgs(JNIEnv *env, jclass, jint slot) {
    return utf8(env,ex_sheet_args(slot));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_sheetReply(JNIEnv *env, jclass, jint slot, jint token, jbyteArray bytes) {
    jsize n=bytes ? (*env)->GetArrayLength(env,bytes) : 0;
    if (n<=0 || n>4194304) return ex_sheet_reply(slot,token,NULL,0);
    jbyte *data=(*env)->GetByteArrayElements(env,bytes,NULL);
    if (!data) return 0;
    int result=ex_sheet_reply(slot,token,(const char *)data,n);
    (*env)->ReleaseByteArrayElements(env,bytes,data,JNI_ABORT);
    return result;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_files(JNIEnv *, jclass) {
#ifdef EX_FILES
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_filesToken(JNIEnv *, jclass, jint slot) {
    return ex_files_token(slot);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_filesArgs(JNIEnv *env, jclass, jint slot) {
    return utf8(env,ex_files_args(slot));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_filesReply(JNIEnv *env, jclass, jint slot, jint token, jbyteArray bytes) {
    jsize n=bytes ? (*env)->GetArrayLength(env,bytes) : 0;
    if (n<=0 || n>1048576) return ex_files_reply(slot,token,NULL,0);
    jbyte *data=(*env)->GetByteArrayElements(env,bytes,NULL);
    if (!data) return 0;
    int result=ex_files_reply(slot,token,(const char *)data,n);
    (*env)->ReleaseByteArrayElements(env,bytes,data,JNI_ABORT);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_mousePress(JNIEnv *, jclass, jint node, jint modifiers) {
    return ex_mouse_press(node,modifiers);
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_fieldbook(JNIEnv *, jclass) {
#ifdef EX_FIELDBOOK
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_bookVersion(JNIEnv *, jclass) {
    return ex_book_version();
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_bookData(JNIEnv *env, jclass) {
    return utf8(env,ex_book_data());
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_bookRestore(JNIEnv *env, jclass, jbyteArray bytes) {
#ifdef EX_FIELDBOOK
    jsize n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n <= 0 || n > 1048576 || ex_book_dirty()) return JNI_FALSE;
    jbyte *data=(*env)->GetByteArrayElements(env,bytes,NULL);
    if (!data) return JNI_FALSE;
    int ok=!memchr(data,0,n) && ex_book_restore((const char *)data,n);
    (*env)->ReleaseByteArrayElements(env,bytes,data,JNI_ABORT);
    return ok;
#else
    (void)env;
    (void)bytes;
    return JNI_FALSE;
#endif
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_bookDirty(JNIEnv *, jclass) {
    return ex_book_dirty() != 0;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_bookFocus(JNIEnv *, jclass, jboolean focused) {
    return ex_book_focus(focused) != 0;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_sdui(JNIEnv *, jclass) {
#ifdef EX_SDUI
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_demoText(JNIEnv *env, jclass, jint index) {
    return utf8(env, ex_demo_text(index));
}

JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_demoValue(JNIEnv *, jclass, jint index) {
    return ex_demo_value(index);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_demoData(JNIEnv *env, jclass, jint index) {
    return copy_data(env, ex_demo_size(index), ex_demo_data(index));
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_demoAction(JNIEnv *, jclass, jint kind) {
    return ex_demo_action(kind) != 0;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_demoSlider(JNIEnv *, jclass, jint index, jdouble value) {
    return ex_demo_slider(index, value) != 0;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fenceToken(JNIEnv *, jclass) {
    return ex_fence_token();
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_mapConfig(JNIEnv *env, jclass) {
    return utf8(env, ex_map_config());
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_detents(JNIEnv *env, jclass) {
    return utf8(env, ex_detents());
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_persistCount(JNIEnv *, jclass) {
#ifdef EX_PERSIST
    return ex_persist_count();
#else
    return 0;
#endif
}

#ifdef EX_PERSIST
JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_persistKey(JNIEnv *env, jclass, jint index) {
    return utf8(env, ex_persist_key(index));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_persistJson(JNIEnv *env, jclass, jint index) {
    return utf8(env, ex_persist_json(index));
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_persistBegin(JNIEnv *, jclass) {
    ex_persist_begin();
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_persistLoad(JNIEnv *env, jclass, jint index, jbyteArray bytes) {
    int size = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (size < 1 || size >= EX_PERSIST_BYTES) return JNI_FALSE;
    char *data = ex_persist_buffer();
    (*env)->GetByteArrayRegion(env, bytes, 0, size, (jbyte *)data);
    return !(*env)->ExceptionCheck(env) && ex_persist_load(index, data, size);
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_persistApply(JNIEnv *, jclass) {
    return ex_persist_apply() != 0;
}
#endif

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_usesStore(JNIEnv *, jclass) {
    return ex_store_buffer() != NULL;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_storeVersion(JNIEnv *, jclass) {
    return ex_store_version();
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_storeData(JNIEnv *env, jclass) {
    int size = ex_store_size();
    return size > 0 && size <= 4 * 1024 * 1024 ? copy_data(env, size, ex_store_data()) : NULL;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_storeLoad(JNIEnv *env, jclass, jbyteArray bytes) {
    int n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n <= 0 || n > 4 * 1024 * 1024) return 0;
    unsigned char *data = ex_store_buffer();
    if (!data) return 0;
    (*env)->GetByteArrayRegion(env, bytes, 0, n, (jbyte *)data);
    if ((*env)->ExceptionCheck(env)) return 0;
    return ex_store_load(data, n);
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_storeClient(JNIEnv *env, jclass, jstring id) {
    const char *client = id ? (*env)->GetStringUTFChars(env, id, NULL) : NULL;
    if (client) {
        ex_store_client(client);
        (*env)->ReleaseStringUTFChars(env, id, client);
    }
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_socketUrl(JNIEnv *env, jclass) {
    return utf8(env, ex_socket_url());
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_socketToken(JNIEnv *, jclass) {
    return ex_socket_token();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_socketEvent(JNIEnv *env, jclass, jint token,
                                                             jstring type, jbyteArray bytes) {
    char data[16385];
    int n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n >= (int)sizeof data) return 0;
    if (n) (*env)->GetByteArrayRegion(env, bytes, 0, n, (jbyte *)data);
    if ((*env)->ExceptionCheck(env) || memchr(data, 0, n)) return 0;
    data[n] = 0;
    const char *event = type ? (*env)->GetStringUTFChars(env, type, NULL) : NULL;
    if (!event) return 0;
    int changed = ex_socket_event(token, event, data);
    (*env)->ReleaseStringUTFChars(env, type, event);
    return changed;
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_socketFrame(JNIEnv *env, jclass) {
    return utf8(env, ex_socket_frame());
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_socketPop(JNIEnv *, jclass) {
    ex_socket_pop();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_listVersion(JNIEnv *, jclass, jint node) {
    return ex_list_version(node);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_listKey(JNIEnv *env, jclass, jint node, jint row) {
    return utf8(env, ex_list_key(node, row));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_scroll(JNIEnv *, jclass, jint node, jdouble x, jdouble y) {
    return ex_scroll(node, x, y);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_effectKind(JNIEnv *env, jclass) {
    return utf8(env, ex_effect_kind());
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_effectArgs(JNIEnv *env, jclass) {
    return utf8(env, ex_effect_args());
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_effectPop(JNIEnv *, jclass) {
    ex_effect_pop();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_event(JNIEnv *env, jclass, jint i, jint kind,
                                                       jbyteArray bytes) {
    char data[4096];
    int n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n >= (int)sizeof data) return 0;
    if (n) (*env)->GetByteArrayRegion(env, bytes, 0, n, (jbyte *)data);
    data[n] = 0;
    return ex_event(i, kind, data);
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fenceStatus(JNIEnv *, jclass, jint available, jint state) {
    return ex_fence_status(available, state);
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fenceRemove(JNIEnv *, jclass) {
    return ex_fence_remove();
}
JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_fenceName(JNIEnv *env, jclass) {
    return utf8(env, ex_fence_name());
}
JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_fenceLatitude(JNIEnv *, jclass) {
    return ex_fence_latitude();
}
JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_fenceLongitude(JNIEnv *, jclass) {
    return ex_fence_longitude();
}
JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_fenceRadius(JNIEnv *, jclass) {
    return ex_fence_radius();
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fenceAck(JNIEnv *, jclass, jint token, jint ok) {
    return ex_fence_ack(token, ok);
}
static int short_name(JNIEnv *env, jbyteArray bytes, char out[128]) {
    int n = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (n <= 0 || n >= 128) return 0;
    (*env)->GetByteArrayRegion(env, bytes, 0, n, (jbyte *)out);
    out[n] = 0;
    return !memchr(out, 0, n);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_rowKey(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_row_key(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_location(JNIEnv *env, jclass) {
    return utf8(env, ex_location());
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_takeFocusId(JNIEnv *env, jclass) {
    return utf8(env, ex_take_focus_id());
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_go(JNIEnv *env, jclass, jbyteArray path) {
    char value[128];
    if (!short_name(env, path, value) || value[0] != '/' || value[1] == '/') return 0;
    return ex_go(value);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_terminalRow(JNIEnv *env, jclass, jint i, jint row, jint shown) {
    return utf8(env, ex_terminal_row(i, row, shown));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_reorder(JNIEnv *env, jclass, jint target,
        jbyteArray item, jbyteArray before, jbyteArray from) {
    char key[128], next[128] = {0}, src[128];
    return short_name(env, item, key) && short_name(env, from, src)
        && before && (!(*env)->GetArrayLength(env, before) || short_name(env, before, next))
        && ex_reorder(target, key, next, src);
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fenceRestore(JNIEnv *env, jclass, jbyteArray bytes,
                                                            jdouble lat, jdouble lon, jdouble radius) {
    char name[128];
    return short_name(env, bytes, name) && ex_fence_restore(name, lat, lon, radius);
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_fenceEvent(JNIEnv *env, jclass, jbyteArray bytes,
                                                          jint inside, jdouble ms) {
    char name[128];
    return short_name(env, bytes, name) && ex_fence_event(name, inside, ms);
}
JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_notificationTitle(JNIEnv *env, jclass) {
    return utf8(env, ex_notification_title());
}
JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_notificationBody(JNIEnv *env, jclass) {
    return utf8(env, ex_notification_body());
}
JNIEXPORT void JNICALL Java_dev_exact_c23_Native_notificationDone(JNIEnv *, jclass) {
    ex_notification_done();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_activityToken(JNIEnv *, jclass) {
    return ex_activity_token();
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_activityEnable(JNIEnv *, jclass, jdouble epoch) {
    return ex_activity_enable(epoch);
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_activityOp(JNIEnv *, jclass) {
    return ex_activity_op();
}
#define ACTIVITY_STRING(name, member)                                                        \
    JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_activity##name(JNIEnv *env, jclass) { \
        return utf8(env, ex_activity_##member());                                            \
    }
ACTIVITY_STRING(Kind, kind)
ACTIVITY_STRING(Id, id)
ACTIVITY_STRING(Title, title)
ACTIVITY_STRING(Detail, detail)
ACTIVITY_STRING(Chip, chip)
ACTIVITY_STRING(Alert, alert)
#undef ACTIVITY_STRING
JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_activityTime(JNIEnv *, jclass) {
    return ex_activity_time();
}
JNIEXPORT jdouble JNICALL Java_dev_exact_c23_Native_activityProgress(JNIEnv *, jclass) {
    return ex_activity_progress();
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_activityReset(JNIEnv *, jclass) {
    return ex_activity_reset();
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_activityAck(JNIEnv *env, jclass, jint token, jstring id,
                                                           jint promoted) {
    // Notification tags are host-generated UUIDs or the empty refusal.
    const char *value = (*env)->GetStringUTFChars(env, id, NULL);
    if (!value) return 0;
    int result = ex_activity_ack(token, value, promoted);
    (*env)->ReleaseStringUTFChars(env, id, value);
    return result;
}
JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_activityRestore(JNIEnv *env, jclass, jstring id,
                                                               jint ended, jint promoted) {
    const char *value = (*env)->GetStringUTFChars(env, id, NULL);
    if (!value) return 0;
    int result = ex_activity_restore(value, ended, promoted);
    (*env)->ReleaseStringUTFChars(env, id, value);
    return result;
}

#define STRING_METHOD(name)                                                                    \
    JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_##name(JNIEnv *env, jclass, jint i) { \
        return utf8(env, ex_##name(i));                                                        \
    }

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_text(JNIEnv *env, jclass, jint i) {
    int length=ex_text_length(i);
    if (!length) return (*env)->NewByteArray(env,0);
    return copy_data(env,length,(const unsigned char *)ex_text(i));
}
STRING_METHOD(label)
JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_labelId(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_label_id(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_requestMethod(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_request_method(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_requestBody(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_request_body(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_requestHeader(JNIEnv *env, jclass, jint i,
                                                                   jint pair, jint value) {
    return utf8(env, ex_request_header(i, pair, value));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_serviceCount(JNIEnv *, jclass) {
    return ex_service_count();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_serviceToken(JNIEnv *, jclass, jint i) {
    return ex_service_token(i);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_serviceName(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_service_name(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_serviceArgs(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_service_args(i));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_serviceReply(JNIEnv *env, jclass, jint i, jint token,
                                                             jbyteArray bytes) {
    int size = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (size <= 0 || size > 65535) return ex_service_reply(i, token, NULL, 0);
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return 0;
    int result = ex_service_reply(i, token, (const char *)data, size);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return result;
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_serviceRefresh(JNIEnv *, jclass, jint i) {
    return ex_service_refresh(i);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_stockUpdate(JNIEnv *env, jclass, jint i, jint token,
                                                                  jbyteArray bytes) {
    int size = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (size <= 0 || size > dev_exact_c23_Native_MAX_RESPONSE) return utf8(env, "");
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return NULL;
    const char *next = ex_stock_update(i, token, (const char *)data, size);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return utf8(env, next);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_stockCommit(JNIEnv *, jclass, jint i, jint token, jint saved) {
    return ex_stock_commit(i, token, saved);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_reportStart(JNIEnv *, jclass, jint i, jint token, jdouble ms) {
    return ex_report_start(i, token, ms);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_reportEnvelope(JNIEnv *env, jclass, jint i, jint token,
                                                                     jbyteArray bytes, jdouble ms) {
    char id[128];
    return utf8(env, short_name(env, bytes, id) ? ex_report_envelope(i, token, id, ms) : "");
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_reportFinish(JNIEnv *, jclass, jint i, jint token, jint ok) {
    return ex_report_finish(i, token, ok);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_page(JNIEnv *env, jclass, jbyteArray bytes) {
    char path[128];
    return utf8(env, short_name(env, bytes, path) ? ex_page_html(path) : "");
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_respondStatus(JNIEnv *env, jclass, jint slot, jint token,
                                                             jint status, jbyteArray bytes) {
    int size = bytes ? (*env)->GetArrayLength(env, bytes) : 0;
    if (size <= 0 || size > dev_exact_c23_Native_MAX_RESPONSE)
        return ex_respond_status(slot, token, status, NULL, size);
    jbyte *data = (*env)->GetByteArrayElements(env, bytes, NULL);
    if (!data) return 0;
    int result = ex_respond_status(slot, token, status, (const char *)data, size);
    (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
    return result;
}
STRING_METHOD(placeholder)
STRING_METHOD(id)
STRING_METHOD(role)
STRING_METHOD(icon)
STRING_METHOD(tag)
STRING_METHOD(font)
STRING_METHOD(color)
STRING_METHOD(option)

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_surfaceName(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_surface_name(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_surfaceArgName(JNIEnv *env, jclass, jint i, jint j) {
    return utf8(env, ex_surface_arg_name(i, j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_surfaceArgType(JNIEnv *env, jclass, jint i, jint j) {
    return utf8(env, ex_surface_arg_type(i, j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_surfaceArgJson(JNIEnv *env, jclass, jint i, jint j) {
    return utf8(env, ex_surface_arg_json(i, j));
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_surfacePost(JNIEnv *env, jclass, jint i,
                                                                jboolean publish, jbyteArray payload) {
    if (!ex_visible(i)) return JNI_FALSE;
    const char *name = ex_surface_name(i);
    if (!*name) return JNI_FALSE;
    if (!payload) return publish && ex_surface_update(name, NULL);
    jsize n = (*env)->GetArrayLength(env, payload);
    if (n > (publish ? dev_exact_c23_Native_MAX_RESPONSE : 1023)) return JNI_FALSE;
    char *data = malloc((size_t)n + 1);
    if (!data) return JNI_FALSE;
    (*env)->GetByteArrayRegion(env, payload, 0, n, (jbyte *)data);
    data[n] = 0;
    int accepted = 0;
    if (!(*env)->ExceptionCheck(env) && !memchr(data, 0, n))
        accepted = publish ? ex_surface_update(name, data) : ex_message(i, data);
    free(data);
    return accepted != 0;
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_streamUrl(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_stream_url(i));
}

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_setTime(JNIEnv *, jclass, jdouble ms) {
    ex_set_time(ms);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_takeFocusTarget(JNIEnv *, jclass) {
    return ex_take_focus_target();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_takeFullscreen(JNIEnv *, jclass) {
    return ex_take_fullscreen();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_videoEvent(JNIEnv *env, jclass, jint i, jint kind,
                                                           jdouble value, jstring error) {
    // Android media error codes are formatted as ASCII by Player.
    const char *message = error ? (*env)->GetStringUTFChars(env, error, NULL) : NULL;
    if (error && !message) return 0;
    int result = ex_video_event(i, kind, value, message);
    if (error) (*env)->ReleaseStringUTFChars(env, error, message);
    return result;
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_faceName(JNIEnv *env, jclass, jint j) {
    return utf8(env, ex_face_name(j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_frameName(JNIEnv *env, jclass, jint j) {
    return utf8(env, ex_frame_name(j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_frameKey(JNIEnv *env, jclass, jint j) {
    return utf8(env, ex_frame_key(j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_frameValue(JNIEnv *env, jclass, jint j) {
    return utf8(env, ex_frame_value(j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_styleKey(JNIEnv *env, jclass, jint i, jint j) {
    return utf8(env, ex_style_key(i, j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_styleValue(JNIEnv *env, jclass, jint i, jint j) {
    return utf8(env, ex_style_value(i, j));
}

JNIEXPORT jfloat JNICALL Java_dev_exact_c23_Native_boxEdge(JNIEnv *, jclass, jint i, jint edge,
                                                          jfloat rem, jfloat fallback) {
    return ex_box_edge(i, edge, rem, fallback);
}

JNIEXPORT jfloat JNICALL Java_dev_exact_c23_Native_inlineOffset(JNIEnv *, jclass, jint i, jint right,
                                                               jfloat width, jfloat rem, jfloat fallback) {
    return ex_inline_offset(i, right, width, rem, fallback);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_tokenCount(JNIEnv *, jclass) {
    return ex_token_count();
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_tokenName(JNIEnv *env, jclass, jint j) {
    return utf8(env, ex_token_name(j));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_tokenValue(JNIEnv *env, jclass, jint i, jint j,
                                                                 jint dark) {
    return utf8(env, ex_token_value(i, j, dark));
}

JNIEXPORT jboolean JNICALL Java_dev_exact_c23_Native_inheritedDial(JNIEnv *, jclass, jint i, jint j, jint dark) {
    return ex_inherited_dial(i, ex_token_name(j), dark);
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_dark(JNIEnv *, jclass, jint i, jint dark) {
    return ex_dark(i, dark);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_requestUrl(JNIEnv *env, jclass, jint slot) {
    return utf8(env, ex_request_url(slot));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_domId(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_dom_id(i));
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_navKey(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_nav_key(i));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_captureToken(JNIEnv *, jclass) {
    return ex_capture_token();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_captureNode(JNIEnv *, jclass) {
    return ex_capture_node();
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_capturePath(JNIEnv *env, jclass) {
    return utf8(env, ex_capture_path());
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_captureDone(JNIEnv *, jclass, jint token, jint width,
                                                            jint height, jdouble scale) {
    return ex_capture_done(token, width, height, scale);
}

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_buttonStyle(JNIEnv *env, jclass, jint i) {
    // Preserve the distinction between a plain canvas caption and an
    // explicitly requested border. Older hosts default both to bordered.
    if (ex_modern() && !ex_explicit_style(i) && (!*ex_icon(i) || !*ex_text(i))) return utf8(env, "");
    return utf8(env, ex_button_style(i));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_input(JNIEnv *env, jclass, jint i, jbyteArray bytes) {
    // The Contract-specific length limit is enforced by ex_input.
#if defined(EX_SHEET)
    char value[65537];
#elif defined(EX_FIELDBOOK)
    char value[16385];
#elif defined(EX_LOCAL_CHAT)
    char value[4096 * 3 + 1]; // At most 4096 UTF-16 units in the draft.
#else
    char value[4096];
#endif
    jsize n = (*env)->GetArrayLength(env, bytes);
    if (n >= (jsize)sizeof(value)) return 0;
    (*env)->GetByteArrayRegion(env, bytes, 0, n, (jbyte *)value);
    if ((*env)->ExceptionCheck(env) || memchr(value, 0, n)) return 0;
    value[n] = 0;
    return ex_input(i, value);
}
