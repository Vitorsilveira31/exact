// The apps that `media-native-views-browser.test.mjs` publishes for its media tests.

/** Slides with a controlled player, an inert one and none. */
export const GALLERY = `component App
  state slide = 0
  state paused = true
  state events = ""
  state errors = ""
  state level = 1.0
  state whole = 1.0
  state start = 0.0
  state backup = false
  action tooLoud
    level = 3.0
  action unknown
    level = 0.0
    whole = 0.0
  action nextSlide
    slide = (slide + 1) % 3
  action togglePlay
    paused = !paused
    start = start * -1.0
  action onPlay
    events = events + "play;"
  action onPause
    events = events + "pause;"
  action onErr(code: string)
    errors = errors + code + ";"
    backup = !backup
  view
    column
      row
        button press=togglePlay testId="toggle"
          text (paused ? "Play" : "Pause")
        button press=nextSlide testId="next"
          text "Next"
        button press=tooLoud testId="loud"
          text "Louder"
        button press=unknown testId="unknown"
          text "Unknown"
      text \`slide:\${slide}|paused:\${paused}|events:\${events}|errors:\${errors}\` testId="status"
      if slide == 0
        video src=(backup ? "/clip.webm?backup" : "/clip.webm") poster="assets/poster.svg" muted=true volume=(level / whole) playbackRate=(level / whole) currentTime=(start / whole) playsinline=true loop=true paused=paused play=onPlay pause=onPause error=onErr testId="v0" width=160 height=90
      if slide == 1
        box inert=true testId="inert-wrap"
          video src="/clip.webm" muted=true playsinline=true paused=false testId="v1-inert" width=160 height=90
      if slide == 2
        text "photo-slide" testId="photo"
`;

/** Two players that take turns in the floating window. */
export const PICTURE = `type Page = { pictureInPictureEnabled: bool }
component App:
  resource page = exactPage() as shape Page
  state log = ""
  state shown = true
  action start:
    requestPictureInPicture("clip")
  action stop:
    exitPictureInPicture()
  action replaceClip:
    shown = false
    requestPictureInPicture("other")
  action cyclePip:
    requestPictureInPicture("clip")
    exitPictureInPicture()
    requestPictureInPicture("other")
  action toggle:
    shown = !shown
  action entered:
    log = log + "in "
  action left:
    log = log + "out "
  action refused(reason: string):
    log = log + reason + " "
  view:
    column:
      if shown:
        video "/clip.webm" id="clip" width=160 height=90 muted=true playsinline=true controls=true loop=true paused=false enterpictureinpicture=entered leavepictureinpicture=left pictureinpictureerror=refused
      video "/clip.webm" id="other" width=160 height=90 disablepictureinpicture=true pictureinpictureerror=refused
      text \`\${page.pictureInPictureEnabled}\` id="enabled"
      text log id="log"
      button "Start" press=start id="start"
      button "Stop" press=stop id="stop"
      button "Next" press=replaceClip id="next"
      button "Switch" press=cyclePip id="switch"
      button "Toggle" press=toggle id="toggle"
`;

/** A floating video whose route goes away. */
export const ROUTED = `routes nav:
  home "/" render=build
  other "/other" render=build
  notfound render=build

component App:
  state shown = true
  state log = ""
  action start:
    requestPictureInPicture("clip")
  action refused(reason: string):
    log = log + reason + " "
  action next:
    nav = go(nav, "/other")
  action remove:
    shown = false
  action left:
    log = log + "out "
  view:
    column:
      if top(nav).name == "home":
        if shown:
          video "/clip.webm" id="clip" leavepictureinpicture=left pictureinpictureerror=refused
        button "Start" press=start id="start"
        button "Remove" press=remove id="remove"
        button "Next" press=next id="next"
      text log id="log"
`;

/** A lesson whose speed the listener changes. */
export const LESSONS = `component App:
  state lesson = 1
  state speed = 1
  state selections = 0
  state changes = 0
  action changed(rate: number):
    speed = rate
    selections = selections + 1
  action counted:
    changes = changes + 1
  action next:
    lesson = lesson + 1
  action slow:
    speed = 0.75
  view:
    column:
      video src=\`/clip.webm?\${lesson}\` controls=true playbackRate=speed ratechange=changed testId="lesson"
      audio "/clip.webm" playbackRate=speed ratechange=counted
      text \`\${lesson}: \${speed}\` testId="speed"
      text \`\${selections}/\${changes}\` testId="changes"
      button "Next" press=next testId="next"
      button "Slow" press=slow testId="slow"
`;

/** Audible players that name what plays. */
export const STORIES = `component App:
  state title = "One"
  state cover = ""
  state silent = true
  state still = true
  state stays = true
  state shown = true
  action listen:
    silent = !silent
  action watch:
    still = !still
  action rename:
    title = (title == "One" ? "Two" : "Three")
    cover = "https://["
  action leave:
    stays = !stays
  action drop:
    shown = false
  view:
    column:
      audio "/clip.webm" loop=true paused=silent testId="sound" metadata=MediaMetadata(title=title, artist="Reader", album="Stories", artwork=cover)
      if shown:
        video "/clip.webm" loop=true paused=still testId="clip" audiovisualBackgroundPlaybackPolicy=(stays ? "continuesIfPossible" : "pauses") metadata=MediaMetadata(title="Film", artist="", album="", artwork="assets/poster.svg")
      video "/clip.webm" loop=true muted=true paused=still testId="muted" audiovisualBackgroundPlaybackPolicy="continuesIfPossible"
      button "Listen" press=listen testId="listen"
      button "Watch" press=watch testId="watch"
      button "Rename" press=rename testId="rename"
      button "Leave" press=leave testId="leave"
      button "Drop" press=drop testId="drop"
`;
