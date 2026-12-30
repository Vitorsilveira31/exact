// apple/tool/src/build/swift_link.rs
#include "ios-links.h"

static bool playback(struct ios_links *h) {
    struct builder *out = &h->out;
    bool mix = !h->playback.exclusive;
    // AVPlayer can keep an audio-only file playing even in a video element.
    bool policy = h->playback.video_policy || h->playback.background || h->playback.picture;
    put_format(out, "enum MediaPlayback {{\n"
                    "  static let background = {}\n"
                    "  static let mix = {}\n"
                    "  static let videoPolicy = {}\n"
                    "  static let audioReports = {}\n"
                    "  static let audioTicks = {}\n"
                    "  static let videoTicks = {}\n"
                    "  static let audioLevel = {}\n"
                    "}}\n",
               h->playback.background, mix, policy, h->playback.audio_reports, h->playback.audio_ticks,
               h->playback.video_ticks, h->playback.audio_level);
    if (!h->playback.background || mix) {
        put_text(out, "import AVFoundation\n"
                      "struct StoryPlayback {\n"
                      "  func source(_ raw: String, _ flags: UInt32) -> String { raw }\n"
                      "  func follow(_ player: AVPlayer?) {}\n"
                      "}\n");
        return true;
    }
    TRY(ios_include(h, "video/NowPlaying.swift"));
    if (h->playback.artwork)
        return ios_include(h, "video/NowPlayingArtwork.swift");
    put_text(out, "import MediaPlayer\n"
                  "struct NowPlayingArtwork {\n"
                  "  func at(_ address: String, loaded: () -> Void) -> MPMediaItemArtwork? { nil }\n"
                  "}\n");
    return true;
}

static void media_method(struct ios_links *h, const char *signature, const char *audio, const char *video) {
    put_format(&h->out, "@MainActor @inline(__always) func {} {{ {}{} }}\n", signature,
               h->playback.audio ? audio : "", h->video ? video : "");
}

bool ios_media_hooks(struct ios_links *h) {
    if (!h->video && !h->playback.audio)
        return true;
    TRY(playback(h));
    const char *kind = !h->video ? "SceneAudioView.self"
                       : h->playback.audio ? "view.audioType(id) ?? SceneVideoView.self"
                                           : "SceneVideoView.self";
    put_format(&h->out,
               "@MainActor @inline(__always) func videoViewType(_ view: SessionView, _ id: UInt32) "
               "-> UIView.Type? {{ {} }}\n", kind);
    const char *stop = "(child as? SceneAudioView)?.stop()\n";
    media_method(h, "videoFace(_ view: SessionView, _ id: UInt32)", "view.syncAudio(id)\n",
                 "view.syncVideoFace(id)");
    media_method(h, "retireVideo(_ view: SessionView, _ child: UIView, keepingDisplay: Bool)", stop,
                 "view.retireVideoView(child, keepingDisplay: keepingDisplay)");
    media_method(h, "disposeVideoViews(_ view: SessionView)",
                 "for case let audio as SceneAudioView in view.views.values { audio.stop() }\n",
                 "view.disposeAllVideoViews()");
    media_method(h, "resetRecycledVideo(_ view: SessionView, _ child: UIView)", stop,
                 "view.resetRecycledVideoView(child)");
    if (h->video)
        put_text(&h->out,
                 "@MainActor @inline(__always) func clipVideoCornersHook(_ view: SessionView, _ id: UInt32, "
                 "_ layer: CALayer?) { view.clipVideoCorners(id, layer) }\n"
                 "@MainActor @inline(__always) func isVideoViewHook(_ view: SessionView, _ child: UIView) "
                 "-> Bool { child is SceneVideoView }\n");
    return true;
}
