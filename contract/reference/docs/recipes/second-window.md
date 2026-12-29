<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Recipe: a second window

Open a second window from a link on the Mac, with the same saved state as the first window.

**Targets** iOS, Android, macOS

A `link` whose `target` names a window opens that window at the link's route,
as HTML's does. On the Mac it is its own session, rooted at the
route (that screen alone, no sidebar), sharing the app's store. The next press
brings it forward, at the link's route. iPhone, iPad and Android navigate in place.

```contract
routes nav:
  inbox "/":
    compose "/compose"

type Page = {
  name: string,
}

component App:
  state draft = "" persist
  resource page = exactPage() as shape Page
  action follow(url: string):
    nav = go(nav, url)
  action edit(v: string):
    draft = v
  view:
    main navigationKey=`${top(nav).id}` navigate=follow width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "inbox":
          column navigationKey=`${e.id}` position="absolute" inset=0:
            header display="flex" align-items="center":
              text "Inbox" role="heading" aria-level=1 flex=1
              link href="/compose" target="compose" aria-label="New Message" testId="new-message":
                image "symbol:compose"
            text (draft == "" ? "No draft" : `Draft: ${draft}`) testId="draft-line"
        if e.name == "compose":
          column navigationKey=`${e.id}` position="absolute" inset=0 padding=16 gap=12:
            header display="flex" align-items="center":
              text "New Message" role="heading" aria-level=1 flex=1
            textarea value=draft input=edit aria-label="Message" flex=1 testId="draft"
            text `This window is ${page.name}` testId="window-name"
```

Run it on the Mac with `exact dev macos` or `exact build macos`, or check the
route transitions in a hostless session (`exact open /`, `exact press new-message`,
`exact show`).

What to know:

- **Names.** Empty, `_self`, `_parent` and `_top`, in any case, navigate in
  place. `_blank` requests a new unnamed window on each press. A literal name
  that starts with `_` and is no keyword, or is `window-<n>` (the agent's label
  for a window with no name), is refused; a bound one that starts with `_`
  navigates in place.
- **iPad.** The link above runs `follow` and opens New Message in the
  current window. To open a second scene, replace `nav = go(nav, url)` in
  `follow` with `openWindow(url)`. A standalone `core` build opens New Message
  as the only page in that scene and shares the saved draft. In a stamped
  app (`exact build ios --host-pack`), Back leads to Inbox in the new scene.
  Typing a message leaves the original Inbox showing “No draft”.
- **Which window.** On the Mac, `exactPage().name` is `main` in the first
  window, the `target` in a named window and empty in a `_blank` window.
  On iPad it is empty in every scene. Each window runs the root's tasks.
  If a saved value changes an enabled task's key, the task restarts in
  each window that takes the value. To limit a task to the Mac's first
  window, use `task sync when page.name == "main"`.
- **One store.** On the Mac and in a standalone `core` build on iPad, store
  writes reach readers in the other windows. Saving a root `persist` state
  wakes the other windows. Each reads the latest
  saved value before its next action. If two windows append to the draft in
  turn, both edits survive. Concurrent replacements keep the last save.
  Web tabs share these settings too.
- **Window state.** Ordinary root state keeps a selection separate in each open
  window, even when both names are empty. Write
  `state selection = "" restore` and `state collapsed = false restore` to
  keep the values with their window. On the web they survive a reload and
  Back in the same tab. On Android they return when the system recreates the
  activity, unless the app uses Exact's sign-in. On Linux, macOS, iOS and
  iPadOS they last while the window is open, and a relaunch does not bring
  them back. Windows refuses `restore`. A fresh window starts with the declared
  values. See [the size limits](../../../../docs/site/pages/data.md#keep-a-value-with-its-window).
- **Closing.** Closing a window ends its session. `main` holds the app: under
  `keepRunning` or with a status item placed, closing it hides it, and a Dock
  click shows it again.
- For the Mac's Settings window, see [a Settings window](settings-window.md).
