// apple/tool/src/build/moments.rs
#include "moments.h"
#include "../base/file.h"

struct moment {
    const char *signature;
    const char *const *calls;
};

// Each moment calls its linked features in this order, regardless of source order.
#define MOMENT(signature, ...) {signature, (const char *const[]){__VA_ARGS__, nullptr}}
static const struct moment moments[] = {
    MOMENT("closeLinkedHosts(_ host: SessionView)",
           "closeSharedElements(host)",
           "closeDeliveryHost(host)",
           "closeRowRasterHost(host)",
           "closeWorkerHost(host)",
           "closeHapticCommands(host)",
           "closeContextClick(host)",
           "closeClipboardWriter(host)",
           "closeSounds(host)",
           "closeEventStreams(host)",
           "closeScreenRequests(host)",
           "closeFoldHost(host)",
           "disposeVideoViews(host)",
           "disposeNativeViews(host)",
           "closeReaders(host)",
           "closeMaterialHost(host)",
           "closeBoxShadowHost(host)",
           "closeTransformHost(host)",
           "closeScrollEdgeHost(host)",
           "closeRefreshHost(host)",
           "closeMotionHost(host)",
           "closeArrangements(host)",
           "closeTabBarHost(host)",
           "closeCustomFontsHook(host)",
           "closeIbexCarrierHost(host)",
           "closeImageLoadHost(host)"),
    MOMENT("drainLinkedCommands(_ host: SessionView)",
           "drainHapticCommands(host)",
           "drainDeliveryChecks(host)",
           "drainClipboardWrites(host)",
           "drainSounds(host)",
           "drainEventStreams(host)"),
    MOMENT("syncLinkedFaces(_ host: SessionView, _ id: UInt32)",
           "videoFace(host, id)",
           "nativeViewFace(host, id)",
           "materialFace(host, id)",
           "scrollEdgeFaceHook(host, id)",
           "refreshFaceHook(host, id)"),
    MOMENT("retireLinkedView(_ host: SessionView, _ id: UInt32, _ view: UIView, departing: Bool, held: Bool)",
           "retireVideo(host, view, keepingDisplay: departing)",
           "retireNativeView(host, view)",
           "retireReader(host, view, keepingDisplay: departing || held)",
           "retireMaterial(host, id, view, keepingDisplay: departing || held)",
           "retireBoxShadowHook(host, id)",
           "retireTransformHook(host, id)",
           "retireTabBarAccessoryHook(host, id)"),
    MOMENT("resetLinkedView(_ host: SessionView, _ id: UInt32, _ view: UIView)",
           "resetRecycledVideo(host, view)",
           "resetRecycledNativeView(host, view)",
           "resetRecycledReader(host, view)",
           "resetRecycledMaterial(host, id, view)",
           "resetRecycledBoxShadow(host, id)",
           "resetRecycledTransform(host, id, view)",
           "resetRecycledScrollEdge(host, id, view)",
           "resetRecycledRefreshHook(host, id, view)"),
    MOMENT("refreshLinkedStyles(_ host: SessionView)",
           "refreshRadioGroups(host)",
           "refreshHeaderGrounds(host)",
           "refreshMaterialAppearanceHook(host)",
           "refreshBoxShadowAppearanceHook(host)",
           "refreshMotionAppearanceHook(host)"),
    MOMENT("settleLinkedHosts(_ host: SessionView, _ revision: Revision, _ shown: Snapshot, "
           "_ changed: @autoclosure () -> Set<UInt32>)",
           "flushPendingBeginRefreshingHook(host)",
           "applyTransformDeltaHook(host, revision)",
           "syncMotionApplyHook(host, changed())",
           "reapplyMotionTransformsHook(host, revision)",
           "stageListPlacementsHook(host)",
           "finishRowRasterApply(host, shown)",
           "applySystemBars(host, revision)"),
};
#undef MOMENT

static void declared(struct slice_set *linked, struct slice source) {
    EACH (line, slice_lines(source)) {
        struct slice before, after, name, parameters;
        if (slice_split_once(*line, TEXT("func "), &before, &after)
            && slice_split_once(after, TEXT("("), &name, &parameters)
            && !slice_contains(before, TEXT("private")) && !slice_starts(parameters, TEXT(")")))
            slice_set_add(linked, name);
    }
}

static void emit_moment(struct builder *out, const struct moment *moment, struct slice_set linked) {
    bool started = false;
    for (const char *const *line = moment->calls; *line; line++) {
        struct slice call = slice_of(*line), name, args;
        if (!slice_split_once(call, TEXT("("), &name, &args) || !slice_set_has(linked, name))
            continue;
        if (!started) {
            put(out, TEXT("@MainActor func "));
            put_text(out, moment->signature);
            put(out, TEXT(" {\n"));
            started = true;
        }
        put(out, TEXT("  "));
        put(out, call);
        put_byte(out, '\n');
    }
    if (started)
        put(out, TEXT("}\n"));
}

bool apple_moments(int count, char **paths, struct slice output, struct slice *error) {
    struct file_error io;
    struct slice_set linked = {};
    for (int i = 0; i < count; i++) {
        struct slice path = slice_of(paths[i]), source;
        struct slice_option ext = path_extension(path);
        if (!ext.some || !slice_is(ext.value, "swift"))
            continue;
        if (!file_read_text(path, &source, &io)) {
            *error = format("read {}: {}", path, io.text);
            return false;
        }
        declared(&linked, source);
    }
    struct builder out = {};
    put(&out, TEXT("import UIKit\n"));
    for (size_t i = 0; i < sizeof moments / sizeof *moments; i++)
        emit_moment(&out, &moments[i], linked);
    if (!file_write_text(output, built(&out), &io)) {
        *error = format("write {}: {}", output, io.text);
        return false;
    }
    return true;
}
