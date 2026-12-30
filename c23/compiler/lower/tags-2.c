// contract/lower/src/tags.rs
#include "lower.h"

struct tags_attr_row {
    struct slice name;
    struct attr_target target;
};

// The target of each name that `tags_attr` answers from its own table.
static const struct tags_attr_row TAGS_ATTR_ROWS[] = {
    {TEXT("-exact-lift-shape"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIFT_INSET}},
    {TEXT("-exact-lift-background"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIFT_BACKGROUND}},
    {TEXT("-exact-safe-area-extend"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SAFE_AREA_EXTEND}},
    {TEXT("datetime"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DATETIME}},
    {TEXT("format"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TIME_FORMAT}},
    {TEXT("start"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_START}},
    {TEXT("end"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_END}},
    // handlers (the web's events, LLP 1005 §3)
    {TEXT("loadedmetadata"), {ATTR_TARGET_HANDLER, .handler = TEXT("loadedmetadata")}},
    {TEXT("durationchange"), {ATTR_TARGET_HANDLER, .handler = TEXT("durationchange")}},
    {TEXT("timeupdate"), {ATTR_TARGET_HANDLER, .handler = TEXT("timeupdate")}},
    {TEXT("play"), {ATTR_TARGET_HANDLER, .handler = TEXT("play")}},
    {TEXT("playing"), {ATTR_TARGET_HANDLER, .handler = TEXT("playing")}},
    {TEXT("pause"), {ATTR_TARGET_HANDLER, .handler = TEXT("pause")}},
    {TEXT("ended"), {ATTR_TARGET_HANDLER, .handler = TEXT("ended")}},
    {TEXT("waiting"), {ATTR_TARGET_HANDLER, .handler = TEXT("waiting")}},
    {TEXT("seeking"), {ATTR_TARGET_HANDLER, .handler = TEXT("seeking")}},
    {TEXT("seeked"), {ATTR_TARGET_HANDLER, .handler = TEXT("seeked")}},
    {TEXT("ratechange"), {ATTR_TARGET_HANDLER, .handler = TEXT("ratechange")}},
    {TEXT("volumechange"), {ATTR_TARGET_HANDLER, .handler = TEXT("volumechange")}},
    {TEXT("error"), {ATTR_TARGET_HANDLER, .handler = TEXT("error")}},
    {TEXT("fullscreenchange"), {ATTR_TARGET_HANDLER, .handler = TEXT("fullscreenchange")}},
    // An `image` floated or stopped floating in picture in picture
    // (`requestPictureInPicture`, LLP 1042 §9).
    {TEXT("enterpictureinpicture"), {ATTR_TARGET_HANDLER, .handler = TEXT("enterpictureinpicture")}},
    {TEXT("leavepictureinpicture"), {ATTR_TARGET_HANDLER, .handler = TEXT("leavepictureinpicture")}},
    // The request failed: HTML's rejected promise, as an event with its reason.
    {TEXT("pictureinpictureerror"), {ATTR_TARGET_HANDLER, .handler = TEXT("pictureinpictureerror")}},
    {TEXT("canplay"), {ATTR_TARGET_HANDLER, .handler = TEXT("canplay")}},
    // @ref LLP 1098 D1, D2 — the media session: `metadata=` claims it,
    // the six actions by `setActionHandler`'s names, and the seconds a
    // seek moves when the platform gives none.
    {TEXT("metadata"), {ATTR_TARGET_MEDIA_METADATA}},
    {TEXT("requires"), {ATTR_TARGET_REQUIRED_LAYOUT}},
    {TEXT("-exact-fallback-title"), {ATTR_TARGET_FALLBACK_TITLE}},
    {TEXT("dataTransfer"), {ATTR_TARGET_DATA_TRANSFER}},
    {TEXT("decorations"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DECORATIONS}},
    // LLP 1045.000 D3: a Markdown node's atom kinds and faces (the
    // lowerer's `bind_atoms` and `bind_atom_faces` read them first).
    {TEXT("atoms"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ATOMS}},
    {TEXT("atomFaces"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ATOM_FACES}},
    // LLP 1045 D11: a Markdown editor's base direction per line.
    {TEXT("paragraphDirs"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PARAGRAPH_DIRS}},
    {TEXT("alertPart"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ALERT_PART}},
    {TEXT("defaultSurface"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DEFAULT_SURFACE}},
    {TEXT("seekbackward"), {ATTR_TARGET_HANDLER, .handler = TEXT("seekbackward")}},
    {TEXT("seekforward"), {ATTR_TARGET_HANDLER, .handler = TEXT("seekforward")}},
    {TEXT("seekto"), {ATTR_TARGET_HANDLER, .handler = TEXT("seekto")}},
    {TEXT("previoustrack"), {ATTR_TARGET_HANDLER, .handler = TEXT("previoustrack")}},
    {TEXT("nexttrack"), {ATTR_TARGET_HANDLER, .handler = TEXT("nexttrack")}},
    {TEXT("stop"), {ATTR_TARGET_HANDLER, .handler = TEXT("stop")}},
    {TEXT("seekbackwardOffset"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEEKBACKWARD_OFFSET}},
    {TEXT("seekforwardOffset"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEEKFORWARD_OFFSET}},
    {TEXT("press"), {ATTR_TARGET_HANDLER, .handler = TEXT("press")}},
    // @ref LLP 1069.001 D4 — HTML's two: `input` as the value moves (a
    // text field's every keystroke), `change` when it is committed.
    {TEXT("change"), {ATTR_TARGET_HANDLER, .handler = TEXT("change")}},
    {TEXT("input"), {ATTR_TARGET_HANDLER, .handler = TEXT("input")}},
    {TEXT("checked"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CHECKED}},
    // HTML's radio button group.
    {TEXT("name"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAME}},
    // @ref LLP 1069.002 D1, D2 — a file input's types and count, and
    // HTML's `cancel` when its picker is dismissed.
    {TEXT("accept"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCEPT}},
    {TEXT("multiple"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MULTIPLE}},
    // @ref LLP 1069.001 D1 — a range's and a date's bounds, HTML's.
    {TEXT("min"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MIN}},
    {TEXT("max"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MAX}},
    {TEXT("step"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_STEP}},
    {TEXT("-exact-neutral-value"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NEUTRAL_VALUE}},
    {TEXT("list"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIST}},
    {TEXT("rows"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ROWS}},
    {TEXT("maxlength"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MAXLENGTH}},
    {TEXT("cancel"), {ATTR_TARGET_HANDLER, .handler = TEXT("cancel")}},
    {TEXT("close"), {ATTR_TARGET_HANDLER, .handler = TEXT("close")}},
    {TEXT("toggle"), {ATTR_TARGET_HANDLER, .handler = TEXT("toggle")}},
    {TEXT("select"), {ATTR_TARGET_HANDLER, .handler = TEXT("select")}},
    {TEXT("hover"), {ATTR_TARGET_HANDLER, .handler = TEXT("hover")}},
    {TEXT("focus"), {ATTR_TARGET_HANDLER, .handler = TEXT("focus")}},
    {TEXT("blur"), {ATTR_TARGET_HANDLER, .handler = TEXT("blur")}},
    {TEXT("focusin"), {ATTR_TARGET_HANDLER, .handler = TEXT("focusin")}},
    {TEXT("accessibilityfocuschange"), {ATTR_TARGET_HANDLER, .handler = TEXT("accessibilityfocuschange")}},
    {TEXT("focusout"), {ATTR_TARGET_HANDLER, .handler = TEXT("focusout")}},
    {TEXT("keydown"), {ATTR_TARGET_HANDLER, .handler = TEXT("key")}},
    {TEXT("keycapture"), {ATTR_TARGET_HANDLER, .handler = TEXT("keycapture")}},
    // DOM's `keyup`: a key's release, bubbling as `keydown` does.
    {TEXT("keyup"), {ATTR_TARGET_HANDLER, .handler = TEXT("keyup")}},
    {TEXT("submit"), {ATTR_TARGET_HANDLER, .handler = TEXT("submit")}},
    {TEXT("load"), {ATTR_TARGET_HANDLER, .handler = TEXT("load")}},
    {TEXT("message"), {ATTR_TARGET_HANDLER, .handler = TEXT("message")}},
    {TEXT("contextmenu"), {ATTR_TARGET_HANDLER, .handler = TEXT("contextmenu")}},
    {TEXT("dblclick"), {ATTR_TARGET_HANDLER, .handler = TEXT("dblclick")}},
    // LLP 1005 §Events, DOM's own
    {TEXT("pointerdown"), {ATTR_TARGET_HANDLER, .handler = TEXT("pointerdown")}},
    {TEXT("pointerup"), {ATTR_TARGET_HANDLER, .handler = TEXT("pointerup")}},
    {TEXT("pointercancel"), {ATTR_TARGET_HANDLER, .handler = TEXT("pointercancel")}},
    // LLP 1056 §3 stage 3
    {TEXT("pointermove"), {ATTR_TARGET_HANDLER, .handler = TEXT("pointermove")}},
    {TEXT("beforeunload"), {ATTR_TARGET_HANDLER, .handler = TEXT("beforeunload")}},
    // @ref LLP 1125 D8 — Each mounted listener receives messages from its listed inputs.
    {TEXT("midimessage"), {ATTR_TARGET_HANDLER, .handler = TEXT("midimessage")}},
    {TEXT("midiinputs"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MIDI_INPUTS}},
    {TEXT("dropAccept"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DROP_ACCEPT}},
    {TEXT("dropReject"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DROP_REJECT}},
    {TEXT("wheel"), {ATTR_TARGET_HANDLER, .handler = TEXT("wheel")}},
    {TEXT("drop"), {ATTR_TARGET_HANDLER, .handler = TEXT("drop")}},
    {TEXT("dragenter"), {ATTR_TARGET_HANDLER, .handler = TEXT("dragenter")}},
    {TEXT("dragover"), {ATTR_TARGET_HANDLER, .handler = TEXT("dragover")}},
    {TEXT("dragleave"), {ATTR_TARGET_HANDLER, .handler = TEXT("dragleave")}},
    {TEXT("dragstart"), {ATTR_TARGET_HANDLER, .handler = TEXT("dragstart")}},
    {TEXT("dragend"), {ATTR_TARGET_HANDLER, .handler = TEXT("dragend")}},
    // A press on an inline atom (LLP 1045.000 D7).
    {TEXT("atompress"), {ATTR_TARGET_HANDLER, .handler = TEXT("atompress")}},
    {TEXT("copy"), {ATTR_TARGET_HANDLER, .handler = TEXT("copy")}},
    {TEXT("cut"), {ATTR_TARGET_HANDLER, .handler = TEXT("cut")}},
    {TEXT("paste"), {ATTR_TARGET_HANDLER, .handler = TEXT("paste")}},
    {TEXT("beforeinput"), {ATTR_TARGET_HANDLER, .handler = TEXT("beforeinput")}},
    {TEXT("compositionstart"), {ATTR_TARGET_HANDLER, .handler = TEXT("compositionstart")}},
    {TEXT("compositionend"), {ATTR_TARGET_HANDLER, .handler = TEXT("compositionend")}},
    {TEXT("selectionchange"), {ATTR_TARGET_HANDLER, .handler = TEXT("selectionchange")}},
    {TEXT("reachstart"), {ATTR_TARGET_HANDLER, .handler = TEXT("reachstart")}},
    {TEXT("intersect"), {ATTR_TARGET_HANDLER, .handler = TEXT("intersect")}},
    {TEXT("intersect-margin"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INTERSECT_MARGIN}},
    {TEXT("reachend"), {ATTR_TARGET_HANDLER, .handler = TEXT("reachend")}},
    {TEXT("swiperight"), {ATTR_TARGET_HANDLER, .handler = TEXT("swiperight")}},
    {TEXT("swipeleft"), {ATTR_TARGET_HANDLER, .handler = TEXT("swipeleft")}},
    {TEXT("refresh"), {ATTR_TARGET_HANDLER, .handler = TEXT("refresh")}},
    {TEXT("scroll"), {ATTR_TARGET_HANDLER, .handler = TEXT("scroll")}},
    {TEXT("scrollend"), {ATTR_TARGET_HANDLER, .handler = TEXT("scrollend")}},
    {TEXT("scrollsnapchange"), {ATTR_TARGET_HANDLER, .handler = TEXT("scrollsnapchange")}},
    {TEXT("scrolldragstart"), {ATTR_TARGET_HANDLER, .handler = TEXT("scrolldragstart")}},
    {TEXT("scrolldragend"), {ATTR_TARGET_HANDLER, .handler = TEXT("scrolldragend")}},
    {TEXT("pan"), {ATTR_TARGET_HANDLER, .handler = TEXT("pan")}},
    {TEXT("pancancel"), {ATTR_TARGET_HANDLER, .handler = TEXT("pancancel")}},
    {TEXT("panrelease"), {ATTR_TARGET_HANDLER, .handler = TEXT("panrelease")}},
    {TEXT("navigate"), {ATTR_TARGET_HANDLER, .handler = TEXT("navigate")}},
    // @ref LLP 1115.000 D5.5 — the history swipe the host tracks.
    {TEXT("historyswipe"), {ATTR_TARGET_HANDLER, .handler = TEXT("historyswipe")}},
    // @ref LLP 1020.002 D2 — an iframe's guest, by the Navigation API's
    // event names (an iframe's `navigate=` is its guest's too).
    {TEXT("currententrychange"), {ATTR_TARGET_HANDLER, .handler = TEXT("currententrychange")}},
    {TEXT("navigatesuccess"), {ATTR_TARGET_HANDLER, .handler = TEXT("navigatesuccess")}},
    {TEXT("navigateerror"), {ATTR_TARGET_HANDLER, .handler = TEXT("navigateerror")}},
    // @ref LLP 1020.002 D5 — a guest's window request and its downloads.
    {TEXT("newwindow"), {ATTR_TARGET_HANDLER, .handler = TEXT("newwindow")}},
    {TEXT("download"), {ATTR_TARGET_HANDLER, .handler = TEXT("download")}},
    // @ref LLP 1020.002 D7 — the answer to a frame's `captureScreenshot`.
    {TEXT("capture"), {ATTR_TARGET_HANDLER, .handler = TEXT("capture")}},
    // @ref LLP 1020.002 D9 — an agent-controlled frame's dialog.
    {TEXT("userpromptopened"), {ATTR_TARGET_HANDLER, .handler = TEXT("userpromptopened")}},
    {TEXT("detentrelease"), {ATTR_TARGET_HANDLER, .handler = TEXT("detentrelease")}},
    {TEXT("longpress"), {ATTR_TARGET_HANDLER, .handler = TEXT("longpress")}},
    {TEXT("keyboardgeometrychange"), {ATTR_TARGET_HANDLER, .handler = TEXT("keyboardgeometrychange")}},
    {TEXT("heightrelease"), {ATTR_TARGET_HANDLER, .handler = TEXT("heightrelease")}},
    {TEXT("transformgeometry"), {ATTR_TARGET_HANDLER, .handler = TEXT("transformgeometry")}},
    {TEXT("transformrelease"), {ATTR_TARGET_HANDLER, .handler = TEXT("transformrelease")}},
    {TEXT("reorderdrop"), {ATTR_TARGET_HANDLER, .handler = TEXT("reorderdrop")}},
    {TEXT("reorderFor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REORDER_FOR}},
    {TEXT("reorderGroup"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REORDER_GROUP}},
    {TEXT("transformDragFor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TRANSFORM_DRAG_FOR}},
    {TEXT("heightDragFor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEIGHT_DRAG_FOR}},
    // the canvas's surface (LLP 1009 D3)
    {TEXT("surface"), {ATTR_TARGET_SURFACE}},
    // props (HTML and ARIA attribute names; `testId` is Exact's)
    {TEXT("poster"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POSTER}},
    {TEXT("autoplay"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUTOPLAY}},
    {TEXT("controls"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CONTROLS}},
    {TEXT("loop"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LOOP}},
    {TEXT("muted"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MUTED}},
    {TEXT("preload"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PRELOAD}},
    {TEXT("playsinline"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PLAYSINLINE}},
    {TEXT("crossorigin"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CROSSORIGIN}},
    {TEXT("controlslist"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CONTROLSLIST}},
    {TEXT("disablepictureinpicture"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DISABLEPICTUREINPICTURE}},
    {TEXT("disableremoteplayback"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DISABLEREMOTEPLAYBACK}},
    {TEXT("volume"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_VOLUME}},
    {TEXT("playbackRate"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PLAYBACK_RATE}},
    {TEXT("currentTime"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CURRENT_TIME}},
    {TEXT("startTime"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_START_TIME}},
    {TEXT("endTime"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_END_TIME}},
    {TEXT("paused"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PAUSED}},
    {TEXT("alpha"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ALPHA}},
    {TEXT("audiovisualBackgroundPlaybackPolicy"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY}},
    {TEXT("playbackVisibilityThreshold"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PLAYBACK_VISIBILITY_THRESHOLD}},
    {TEXT("preservesPitch"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PRESERVES_PITCH}},
    {TEXT("canStartPictureInPictureAutomaticallyFromInline"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CAN_START_PICTURE_IN_PICTURE_AUTOMATICALLY_FROM_INLINE}},
    {TEXT("exitsFullScreenWhenPlaybackEnds"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_EXITS_FULL_SCREEN_WHEN_PLAYBACK_ENDS}},
    {TEXT("showsTimecodes"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SHOWS_TIMECODES}},
    {TEXT("allowsVideoFrameAnalysis"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ALLOWS_VIDEO_FRAME_ANALYSIS}},
    {TEXT("requiresLinearPlayback"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REQUIRES_LINEAR_PLAYBACK}},
    {TEXT("preferredPeakBitRate"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PREFERRED_PEAK_BIT_RATE}},
    {TEXT("preferredForwardBufferDuration"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PREFERRED_FORWARD_BUFFER_DURATION}},
    {TEXT("automaticallyWaitsToMinimizeStalling"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUTOMATICALLY_WAITS_TO_MINIMIZE_STALLING}},
    {TEXT("preventsDisplaySleepDuringVideoPlayback"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PREVENTS_DISPLAY_SLEEP_DURING_VIDEO_PLAYBACK}},
    // `head`'s fields (LLP 1048.003 D1); they belong to `head` alone.
    {TEXT("title"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_TITLE}},
    {TEXT("description"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_DESCRIPTION}},
    {TEXT("image"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_IMAGE}},
    {TEXT("canonical"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_CANONICAL}},
    {TEXT("robots"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_ROBOTS}},
    {TEXT("status"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_STATUS}},
    {TEXT("edited"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HEAD_EDITED}},
    // `scroll document=(expr)`: the page's scroller when it holds (LLP 1048.003 D4); bare is `=true`.
    {TEXT("document"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_DOCUMENT}},
    {TEXT("virtualized"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_VIRTUALIZED}},
    {TEXT("testId"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEST_ID}},
    {TEXT("navigationKey"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_KEY}},
    {TEXT("navigationBack"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_BACK}},
    {TEXT("navigationHistory"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_HISTORY}},
    {TEXT("navigationPresentation"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_PRESENTATION}},
    {TEXT("navigationDetent"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_DETENT}},
    {TEXT("navigationInitialDetent"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_INITIAL_DETENT}},
    {TEXT("navigationDetentRequest"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_DETENT_REQUEST}},
    {TEXT("navigationSelectedDetent"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_SELECTED_DETENT}},
    {TEXT("navigationGrabber"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_GRABBER}},
    // @ref LLP 1125 D11 — the Screen Wake Lock API's one type, on any element.
    {TEXT("wakelock"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_WAKELOCK}},
    // @ref LLP 1133.029 D1 — the Screen Orientation API's lock types, on any element.
    {TEXT("orientationlock"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ORIENTATIONLOCK}},
    // @ref LLP 1115.000 D5.2 — a route's say over the platform's bar:
    // `none` for a full-bleed screen.
    {TEXT("navigationBar"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_BAR}},
    {TEXT("navigationSource"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_SOURCE}},
    {TEXT("sharedElement"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SHARED_ELEMENT}},
    // @ref LLP 1075.003 §3.5 — the route's content scroll view, by HTML id.
    {TEXT("navigationScroll"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_SCROLL}},
    {TEXT("searchResultsPlacement"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEARCH_RESULTS_PLACEMENT}},
    {TEXT("searchScopeActivation"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEARCH_SCOPE_ACTIVATION}},
    {TEXT("searchBarPlacement"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEARCH_BAR_PLACEMENT}},
    // @ref LLP 1116.004 D1.2 — a wide window's split: "none", or the list column's width.
    {TEXT("navigationSplit"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NAVIGATION_SPLIT}},
    // @ref LLP 1075.003.000 — the node the app's native code receives.
    {TEXT("hatch"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HATCH}},
    {TEXT("closedby"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CLOSEDBY}},
    {TEXT("contextTarget"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CONTEXT_TARGET}},
    {TEXT("contextMagnify"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CONTEXT_MAGNIFY}},
    // @ref LLP 1021 §5.1 — the popover a node's context menu shows, and its preview row.
    {TEXT("contextPopover"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CONTEXT_POPOVER}},
    {TEXT("contextPreview"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CONTEXT_PREVIEW}},
    // @ref LLP 1035.006.000 D1, D2 — a tip over the element, and whether its lesson is done.
    {TEXT("tip"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TIP}},
    {TEXT("tipMessage"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TIP_MESSAGE}},
    {TEXT("tipImage"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TIP_IMAGE}},
    {TEXT("tipDone"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TIP_DONE}},
    {TEXT("emojiPicker"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_EMOJI_PICKER}},
    {TEXT("backgroundMaterial"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BACKGROUND_MATERIAL}},
    {TEXT("glassGroup"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_GLASS_GROUP}},
    {TEXT("glassInteractive"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_GLASS_INTERACTIVE}},
    {TEXT("progressiveBlurRadius"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS}},
    // The order a trigger's menu shows its rows in (LLP 1115 §2).
    {TEXT("menuOrder"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MENU_ORDER}},
    {TEXT("buttonStyle"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BUTTON_STYLE}},
    {TEXT("-exact-sizing-titles"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_RESERVATION}},
    {TEXT("listStyle"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIST_STYLE}},
    {TEXT("toolbarPlacement"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TOOLBAR_PLACEMENT}},
    {TEXT("navigationTabAccessory"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TOOLBAR_PLACEMENT}},
    {TEXT("retainFocus"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_RETAIN_FOCUS}},
    {TEXT("focusGuide"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FOCUS_GUIDE}},
    {TEXT("-exact-type-select"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TYPE_SELECT}},
    {TEXT("-exact-scroll-clip-margin"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_CLIP_MARGIN}},
    {TEXT("aria-live"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_LIVE}},
    {TEXT("aria-busy"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_BUSY}},
    {TEXT("aria-atomic"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ATOMIC}},
    {TEXT("autofocus"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUTOFOCUS}},
    {TEXT("-exact-accessibility-default-focus"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_DEFAULT_FOCUS}},
    {TEXT("-exact-input-labels"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_INPUT_LABELS}},
    {TEXT("-exact-accessibility-activation-point"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT}},
    {TEXT("-exact-accessibility-value"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_VALUE}},
    {TEXT("action"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACTION}},
    {TEXT("aria-label"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_LABEL}},
    {TEXT("aria-actions"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS}},
    {TEXT("aria-details"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_DETAILS}},
    {TEXT("speak-as"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS}},
    {TEXT("app-region"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_APP_REGION}},
    {TEXT("-exact-menu"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MENU_PLACEMENT}},
    {TEXT("-exact-menu-remove"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MENU_REMOVE}},
    {TEXT("-exact-menu-keys"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MENU_KEYS}},
    {TEXT("-exact-return-presses"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_RETURN_PRESSES}},
    {TEXT("-exact-button-role"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BUTTON_ROLE}},
    {TEXT("-exact-severity"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEVERITY}},
    {TEXT("aria-keyshortcuts"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS}},
    {TEXT("aria-description"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_HINT}},
    {TEXT("aria-level"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL}},
    {TEXT("role"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ROLE}},
    // `markup="markdown"` on a `text` or `textarea`: the host styles the
    // node's own string (LLP 1045 D3). Not CSS; there is none for this.
    {TEXT("markup"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MARKUP}},
    {TEXT("placeholder"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PLACEHOLDER}},
    {TEXT("type"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TYPE}},
    // HTML's attribute is `inputmode`; the kernel's prop keeps the DOM
    // property's spelling, as the schema does for every prop.
    {TEXT("inputmode"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INPUT_MODE}},
    {TEXT("enterkeyhint"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ENTER_KEY_HINT}},
    {TEXT("autocomplete"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUTOCOMPLETE}},
    {TEXT("alt"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_LABEL}},
    {TEXT("autocapitalize"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUTOCAPITALIZE}},
    {TEXT("autocorrect"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AUTOCORRECT}},
    {TEXT("spellcheck"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SPELLCHECK}},
    {TEXT("writingsuggestions"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_WRITING_SUGGESTIONS}},
    {TEXT("-exact-smart-quotes"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SMART_QUOTES}},
    {TEXT("-exact-text-axis"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_AXIS}},
    {TEXT("-exact-smart-dashes"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SMART_DASHES}},
    {TEXT("-exact-text-replacement"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_REPLACEMENT}},
    // The viewport meta's `viewport-fit=cover`, read from the first root
    // (LLP 1008 §9): the layout viewport becomes the whole screen and
    // `env(safe-area-inset-*)` lengths carry the insets.
    {TEXT("viewport-fit"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_VIEWPORT_FIT}},
    {TEXT("tab-bar-minimize"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TAB_BAR_MINIMIZE}},
    // The status bar's text over this node's screen, from state (LLP 1105).
    {TEXT("status-bar-style"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_STATUS_BAR_STYLE}},
    {TEXT("status-bar-animation"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_STATUS_BAR_ANIMATION}},
    // The status bar and the home indicator give way to this node's screen.
    {TEXT("system-bars-hidden"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SYSTEM_BARS_HIDDEN}},
    // The viewport meta's `interactive-widget`, read from the first root
    // (LLP 1008 §9): `resizes-content` shrinks the layout viewport to a
    // software keyboard's top, so what is pinned to the bottom rises with
    // it, iOS's default (LLP 1116 D2); `resizes-visual`, the web's
    // default and iOS's opt-out, insets the viewport instead.
    {TEXT("interactive-widget"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INTERACTIVE_WIDGET}},
    {TEXT("value"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_VALUE}},
    {TEXT("estimated-item-height"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT}},
    // The row-axis twin (LLP 1070 H2): a virtualized row list's estimate.
    {TEXT("estimated-item-width"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH}},
    // How many rows a virtualized list builds before its first layout
    // report — a served page's and the first window's (LLP 1010 §6.5).
    {TEXT("initial-item-count"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INITIAL_ITEM_COUNT}},
    // History's `scrollRestoration` values (LLP 1070 §4.2): whether a
    // nested list keeps its position across its row's retirement.
    {TEXT("scroll-restoration"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_RESTORATION}},
    // Where a virtualized list opens: at its start, or at its end (a
    // transcript), CSS Scroll Snap 2's container-level `scroll-start`.
    {TEXT("scroll-start"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_START}},
    {TEXT("-exact-max-zoom"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MAX_ZOOM}},
    // @ref LLP 1145 D4 — how far ahead a virtualized list's edges fire.
    {TEXT("reach-margin"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REACH_MARGIN}},
    // @ref LLP 1010 §6.11 — the rows a virtualized list keeps mounted.
    {TEXT("keep-mounted"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_KEEP_MOUNTED}},
    // @ref LLP 1056 D6: a canvas's explicit bitmap size, HTML's
    // `width`/`height` content attributes (Contract's are the CSS box).
    {TEXT("bitmap-width"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BITMAP_WIDTH}},
    {TEXT("bitmap-height"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BITMAP_HEIGHT}},
    // LLP 1100 D12a: getContext's settings.
    {TEXT("color-space"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_COLOR_SPACE}},
    {TEXT("color-type"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_COLOR_TYPE}},
    {TEXT("scrollTop"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_TOP}},
    {TEXT("scrollLeft"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_LEFT}},
    {TEXT("swipeContent"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SWIPE_CONTENT}},
    {TEXT("swipeLeading"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SWIPE_LEADING}},
    {TEXT("swipeTrailing"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SWIPE_TRAILING}},
    {TEXT("destructive"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DESTRUCTIVE}},
    {TEXT("scrollFollowEnd"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCROLL_FOLLOW_END}},
    {TEXT("refreshing"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REFRESHING}},
    {TEXT("keyboardDismissMode"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE}},
    // @ref LLP 1077 D12 — what a discrete symbol effect plays on.
    {TEXT("symbolEffectValue"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SYMBOL_EFFECT_VALUE}},
    {TEXT("href"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_HREF}},
    {TEXT("target"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TARGET}},
    {TEXT("springload"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SPRINGLOAD}},
    {TEXT("draggable"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DRAGGABLE}},
    {TEXT("disabled"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DISABLED}},
    {TEXT("inert"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INERT}},
    {TEXT("readonly"), {ATTR_TARGET_INVERTED_BOOL_PROP, .inverted_bool_prop = GENERATED_PROP_ID_EDITABLE}},
    {TEXT("lang"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LANG}},
    {TEXT("src"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SRC}},
    {TEXT("sandbox"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SANDBOX}},
    // @ref LLP 1020.002 D1, §9 — a top-level guest's own storage, and
    // `WKWebView`'s words under the platform's key (`frames.rs`).
    {TEXT("partition"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PARTITION}},
    {TEXT("messageOrigins"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MESSAGE_ORIGINS}},
    {TEXT("apple.allowsBackForwardNavigationGestures"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_APPLE_ALLOWS_BACK_FORWARD_NAVIGATION_GESTURES}},
    {TEXT("apple.allowsMagnification"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_APPLE_ALLOWS_MAGNIFICATION}},
    {TEXT("apple.inactiveSchedulingPolicy"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_APPLE_INACTIVE_SCHEDULING_POLICY}},
    // The Popover API, by its own names (LLP 1021 D1): a container with `popover` is
    // hidden until its invoker — a `button` whose `popovertarget` names the container's
    // `id` — toggles it; open state is the host's, never the plan's (D2). `aria-checked`
    // is the ARIA state a menu row's dot would hand-draw; a native menu renders it as the
    // platform's checkmark (D3).
    {TEXT("id"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ID}},
    {TEXT("popover"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POPOVER}},
    {TEXT("anchor-name"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ANCHOR_NAME}},
    {TEXT("position-anchor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POSITION_ANCHOR}},
    {TEXT("interestfor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INTERESTFOR}},
    {TEXT("popovertarget"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POPOVERTARGET}},
    {TEXT("popovertargetaction"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POPOVERTARGETACTION}},
    {TEXT("commandfor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_COMMANDFOR}},
    {TEXT("command"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_COMMAND}},
    {TEXT("aria-checked"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_CHECKED}},
    // @ref LLP 1039 D6 — vertical tablists retain authored layout.
    {TEXT("aria-orientation"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION}},
    // LLP 1075.003 §3.7: a tab names its tabpanel.
    {TEXT("aria-controls"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS}},
    // @ref LLP 1141.002 D1 — HTML's link types; on a root tab, `search` names the search tab.
    {TEXT("rel"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REL}},
    {TEXT("aria-activedescendant"),
     {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ACTIVE_DESCENDANT}},
    {TEXT("aria-selected"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_SELECTED}},
    {TEXT("aria-expanded"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED}},
    {TEXT("aria-pressed"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_PRESSED}},
    {TEXT("aria-disabled"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_DISABLED}},
    {TEXT("aria-modal"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_MODAL}},
    {TEXT("aria-hidden"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN}},
    {TEXT("aria-invalid"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_INVALID}},
    {TEXT("aria-describedby"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_DESCRIBED_BY}},
    // ARIA's name by reference: the ids, space-separated,
    // of the elements whose text names this one, before `aria-label`.
    {TEXT("aria-labelledby"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY}},
    // HTML's `tabindex`, no alias (LLP 1088 D7.3): present makes a box
    // focusable, `>= 0` a Tab stop; absent is never `0`.
    {TEXT("tabindex"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TAB_INDEX}},
    {TEXT("aria-required"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_REQUIRED}},
    {TEXT("aria-haspopup"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_HAS_POPUP}},
    // a navigation link's page
    {TEXT("aria-current"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_CURRENT}},
    {TEXT("aria-sort"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_SORT}},
    // @ref LLP 1153 D7 — a table cell's, held to its tag by `tables::check`.
    {TEXT("colspan"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_COL_SPAN}},
    {TEXT("rowspan"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ROW_SPAN}},
    {TEXT("scope"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SCOPE}},
    // @ref LLP 1116 D8 — a range role's value (`progressbar`, `slider`,
    // `meter`, …), numbers written as HTML writes them (`aria_values`).
    {TEXT("aria-valuenow"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_VALUE_NOW}},
    {TEXT("aria-valuemin"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MIN}},
    {TEXT("aria-valuemax"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MAX}},
    {TEXT("aria-valuetext"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT}},
    // SVG 2 attributes CSS cannot set (LLP 1055 D1/D2), by their SVG names.
    {TEXT("viewBox"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_VIEW_BOX}},
    {TEXT("preserveAspectRatio"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PRESERVE_ASPECT_RATIO}},
    {TEXT("points"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POINTS}},
    {TEXT("d"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_D}},
    {TEXT("pathLength"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PATH_LENGTH}},
    {TEXT("fx"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FX}},
    {TEXT("fy"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FY}},
    {TEXT("fr"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FR}},
    {TEXT("gradientUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_GRADIENT_UNITS}},
    {TEXT("gradientTransform"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_GRADIENT_TRANSFORM}},
    {TEXT("spreadMethod"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SPREAD_METHOD}},
    {TEXT("offset"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_OFFSET}},
    {TEXT("clipPathUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_CLIP_PATH_UNITS}},
    {TEXT("maskUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MASK_UNITS}},
    {TEXT("maskContentUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MASK_CONTENT_UNITS}},
    {TEXT("patternUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PATTERN_UNITS}},
    {TEXT("patternContentUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PATTERN_CONTENT_UNITS}},
    {TEXT("patternTransform"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PATTERN_TRANSFORM}},
    {TEXT("filterUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FILTER_UNITS}},
    {TEXT("primitiveUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PRIMITIVE_UNITS}},
    {TEXT("in"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_IN}},
    {TEXT("in2"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_IN2}},
    {TEXT("result"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_RESULT}},
    {TEXT("stdDeviation"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_STD_DEVIATION}},
    {TEXT("feDx"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FE_DX}},
    {TEXT("feDy"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FE_DY}},
    {TEXT("operator"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_OPERATOR}},
    {TEXT("k1"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_K1}},
    {TEXT("k2"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_K2}},
    {TEXT("k3"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_K3}},
    {TEXT("k4"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_K4}},
    {TEXT("mode"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MODE}},
    {TEXT("values"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_VALUES}},
    {TEXT("edgeMode"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_EDGE_MODE}},
    {TEXT("feRadius"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FE_RADIUS}},
    {TEXT("tableValues"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TABLE_VALUES}},
    {TEXT("slope"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SLOPE}},
    {TEXT("intercept"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_INTERCEPT}},
    {TEXT("amplitude"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AMPLITUDE}},
    {TEXT("exponent"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_EXPONENT}},
    {TEXT("baseFrequency"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BASE_FREQUENCY}},
    {TEXT("numOctaves"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_NUM_OCTAVES}},
    {TEXT("seed"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SEED}},
    {TEXT("stitchTiles"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_STITCH_TILES}},
    {TEXT("feScale"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FE_SCALE}},
    {TEXT("xChannelSelector"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_X_CHANNEL_SELECTOR}},
    {TEXT("yChannelSelector"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_Y_CHANNEL_SELECTOR}},
    {TEXT("feOrder"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_FE_ORDER}},
    {TEXT("kernelMatrix"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_KERNEL_MATRIX}},
    {TEXT("kernelUnitLength"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_KERNEL_UNIT_LENGTH}},
    {TEXT("divisor"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DIVISOR}},
    {TEXT("bias"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_BIAS}},
    {TEXT("targetX"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TARGET_X}},
    {TEXT("targetY"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TARGET_Y}},
    {TEXT("preserveAlpha"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_PRESERVE_ALPHA}},
    {TEXT("surfaceScale"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SURFACE_SCALE}},
    {TEXT("diffuseConstant"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_DIFFUSE_CONSTANT}},
    {TEXT("specularConstant"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SPECULAR_CONSTANT}},
    {TEXT("specularExponent"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_SPECULAR_EXPONENT}},
    {TEXT("azimuth"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_AZIMUTH}},
    {TEXT("elevation"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ELEVATION}},
    {TEXT("lightX"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIGHT_X}},
    {TEXT("lightY"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIGHT_Y}},
    {TEXT("lightZ"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIGHT_Z}},
    {TEXT("pointsAtX"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POINTS_AT_X}},
    {TEXT("pointsAtY"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POINTS_AT_Y}},
    {TEXT("pointsAtZ"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_POINTS_AT_Z}},
    {TEXT("limitingConeAngle"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_LIMITING_CONE_ANGLE}},
    {TEXT("markerWidth"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MARKER_WIDTH}},
    {TEXT("markerHeight"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MARKER_HEIGHT}},
    {TEXT("refX"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REF_X}},
    {TEXT("refY"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_REF_Y}},
    {TEXT("orient"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_ORIENT}},
    {TEXT("markerUnits"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_MARKER_UNITS}},
    // @ref LLP 1055.000 D11 — SVG text's positions (`x`, `y`, `dx`,
    // `dy` on `text`/`tspan` lower to these) and its alignment.
    {TEXT("textX"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_X}},
    {TEXT("textY"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_Y}},
    {TEXT("textDx"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_DX}},
    {TEXT("textDy"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TEXT_DY}},
    {TEXT("x1"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_X1}},
    {TEXT("y1"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_Y1}},
    {TEXT("x2"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_X2}},
    {TEXT("y2"), {ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_Y2}},
};

// tags.rs:405-407
bool tags_paragraph(struct slice tag) {
    return slice_in(tag, "text", "p");
}

// tags.rs:409-416
bool tags_style(struct slice name) {
    // A state part's row (`:disabled opacity`, LLP 1121 D8) is the row it is.
    struct slice_slice_pair_option state = state_of(name);
    struct attr_target_option target = tags_attr(state.some ? state.value.second : name);
    return target.some
           && (target.value.kind == ATTR_TARGET_STYLES || target.value.kind == ATTR_TARGET_FLEX
               || target.value.kind == ATTR_TARGET_SHORTHAND);
}

// tags.rs:424-954
struct attr_target_option tags_attr(struct slice name) {
    struct generated_prop_id_option prop = images_hint(name);
    if (!prop.some)
        prop = valued_insets(name);
    if (prop.some)
        return (struct attr_target_option){true, {ATTR_TARGET_PROP, .prop = prop.value}};
    struct slice_slice_pair_option state = state_of(name);
    if (state.some && slice_is(state.value.first, "active"))
        return states_active_target(state.value.second);
    struct attr_target_option style = style_names_lookup(name);
    if (style.some)
        return style;
    for (size_t i = 0; i < sizeof TAGS_ATTR_ROWS / sizeof *TAGS_ATTR_ROWS; i++)
        if (slice_equal(TAGS_ATTR_ROWS[i].name, name))
            return (struct attr_target_option){true, TAGS_ATTR_ROWS[i].target};
    // `PropId::WIDGET_ARIA`, the first row with this name, or no target.
    EACH (row, GENERATED_PROP_ID_WIDGET_ARIA)
        if (slice_equal(row->name, name))
            return (struct attr_target_option){true, {ATTR_TARGET_PROP, .prop = row->prop}};
    return (struct attr_target_option){};
}
