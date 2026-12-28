<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Recipe: tabs

Give an app tabs that each keep their own stack, or draw your own tab bar over the routes.

**Targets** Web, iOS, Android, macOS, Linux

[The tabs starter](../patterns/tabs/app.contract) (`contract vocab tabs`) gives tabs with separate stacks. iPhone and iPad draw a native tab bar. The web draws the row as you write it.

The Mac also draws the starter's row as written, because its tabs have
symbols. A tab row in the page becomes a segmented control there only
when it has at least two tabs, each tab holds only text, one is
selected and no gap separates them. The row and its buttons must also
have no background, border or `appearance="none"`, and the buttons no
key or hover action.

On iPhone with iOS 26 or later, set `tab-bar-minimize="on-scroll-down"` on
the root `row role="tablist"` to shrink the native bar as the user scrolls
down and expand it on the way back. Use `on-scroll-up` for a bottom-aligned
feed or `never` to keep the bar expanded. Omit the attribute or use
`automatic` to let UIKit decide. The route needs a vertical scroll view
that reaches the bottom edge. Other hosts keep their usual behavior.

On iOS and iPadOS, the native bar can show a photo in a tab in a
[standalone app](../../../../docs/site/pages/platforms/ios.md#build-a-standalone-simulator-app),
in `exact dev ios` and in a Simulator app that `exact build ios` stamps. For
the last two, the app must not link the
[module SDK](../../../../docs/site/pages/platforms/ios.md#build-the-app), as an
app with its own native module does.

Use a literal or bind the image source to a URL. Use lowercase `https://`,
an ASCII host with nonempty dot-separated labels of letters, digits and
interior hyphens and an optional numeric port, with no user info or fragment.
Write a character that an address cannot hold as a percent escape.
For a round avatar, use `image avatar width=28 height=28 border-radius=14`.
The slot crops the photo to fill and keeps its colours. Bundled PNGs still
ignore the radius.

Account and collection builds, apps with a canvas or a game world, stamped
device apps and other platforms show no photo in a native bar. If any tab
lacks an eligible icon, the app draws the bar. A photo with
`loading="only-if-cached"` is not eligible.

Use a different URL for each user and each new photo. The session image
loader can reuse a download or a cached response for the same URL, even
after sign-out. Bind a symbol such as `"symbol:person"` while signed out
to keep the native bar.

For an **app-drawn bar**, use `appearance="none"`: iOS lays routes full-height.
Overlay the bar and pad **every route** by its height plus the bottom safe inset.
Root `viewport-fit="cover"` exposes the insets. Label the badge for VoiceOver.

```contract
routes nav:
  tab today "/"
  tab history "/history":
    day "/day/:key"

component App:
  state count = 1
  action pick(name: string):
    nav = select(nav, name)
  action follow(url: string):
    nav = go(nav, url)
  view:
    main viewport-fit="cover"
      navigationKey=`${top(nav).id}`
      navigate=follow
      width="100%"
      height="100%"
      position="relative"
      column position="absolute" inset=0:
        for t in nav.tabs key=t.name:
          column role="tabpanel" id=`panel-${t.name}` position="absolute" inset=0:
            for e in t.stack key=e.id:
              column navigationKey=`${e.id}`
                navigationScroll=`content-${e.id}`
                position="absolute"
                inset=0
                box-sizing="border-box"
                display="flex"
                flex-direction="column"
                padding-bottom="calc(49px + env(safe-area-inset-bottom))"
                header:
                  text (e.name == "today" ? "Today" : e.name == "history" ? "History" : e.params.key)
                    role="heading"
                    aria-level=(e.name == "day" ? 2 : 1)
                scroll id=`content-${e.id}` flex=1 min-height=0:
                  if e.name == "history":
                    link href=path("day", "2026-10-09") testId="day-2026-10-09":
                      text "Yesterday"
                  elif e.name == "day":
                    text `Log for ${e.params.key}`
                  else:
                    text "Nothing logged yet."
      row role="tablist"
        appearance="none"
        position="absolute"
        left=0
        right=0
        bottom=0
        height="calc(49px + env(safe-area-inset-bottom))"
        box-sizing="border-box"
        padding-bottom="env(safe-area-inset-bottom)"
        background-color="-exact-background"
        testId="tabs"
        for t in nav.tabs key=t.name:
          button role="tab"
            aria-controls=`panel-${t.name}`
            aria-selected=(nav.tab == t.name)
            press=pick(t.name)
            testId=`tab-${t.name}`
            flex=1
            min-height=0
            padding=0
            position="relative"
            appearance="none"
            display="flex"
            flex-direction="column"
            align-items="center"
            justify-content="center"
            image (t.name == "today" ? "symbol:calendar" : "symbol:chart")
            text (t.name == "today" ? "Today" : "History")
            if t.name == "history":
              row position="absolute"
                top=2
                right=16
                aria-label=`${count}`
                testId="badge"
                background-color="-exact-system-red"
                border-radius=12
                text `${count}` font-variant-numeric="tabular-nums"
```

Tabs mount on selection and keep stacks, drafts and scroll. Reselecting pops.
Hide a tab with `display="none"`, never `if`; while hidden, drop route padding and gate its
resources with [`when`](../../../../docs/site/pages/contract.md#read-a-resource).

## Return from a search tab

**Targets** iOS, Android, macOS

On iOS, Cancel in a search field in a route's `header` sends the field's `cancel`.
To go back to the tab the search was opened from, keep that tab's name and
select it again. Its stack is kept, so a card opened from Library comes back
with the same Back button.

The field is mounted only while Search is selected, so `autofocus` opens it on
every visit. Clearing the text sends `input` and stays in Search. A link to
`/find` does not set `prior`, so Cancel then selects the tab it last held, at
first Library.

For an ordinary landing page, leave out `autofocus` and `cancel`: Cancel then
clears the text and stays in Search.

Only iOS sends `cancel` from this field. On other hosts, people leave Search by
selecting another tab. Linux and Windows refuse `rel` on any tab. The web
refuses it on a `button` tab and accepts it on a `link` tab. Leave it out in an
app for a host that refuses it.

```contract
routes nav:
  tab library "/":
    card "/card/:id"
  tab stats "/stats"
  tab find "/find"

component App:
  state prior = "library"
  state query = ""
  action pick(name: string):
    nav = select(nav, name)
  action follow(url: string):
    nav = go(nav, url)
  action edit(value: string):
    query = value
  action find:
    if nav.tab != "find":
      prior = nav.tab
    nav = select(nav, "find")
  action leave:
    if nav.tab == "find":
      query = ""
      nav = select(nav, prior)
  view:
    main navigationKey=`${top(nav).id}`
      navigationBack="back"
      navigate=follow
      width="100%"
      height="100%"
      display="flex"
      flex-direction="column"
      column flex=1 min-height=0 position="relative":
        for t in nav.tabs key=t.name:
          column role="tabpanel" id=`panel-${t.name}` position="absolute" inset=0:
            for e in t.stack key=e.id:
              column navigationKey=`${e.id}`
                navigationScroll=`content-${e.id}`
                position="absolute"
                inset=0
                display="flex"
                flex-direction="column"
                header:
                  text (e.name == "library" ? "Library" : e.name == "stats" ? "Stats" : e.name == "find" ? "Search" : `Card ${e.params.id}`)
                    role="heading"
                    aria-level=(e.name == "card" ? 2 : 1)
                  if e.name == "find" && nav.tab == "find":
                    input type="search"
                      autofocus=true
                      value=query
                      input=edit
                      cancel=leave
                      aria-label="Search"
                      testId="search"
                scroll id=`content-${e.id}` flex=1 min-height=0:
                  if e.name == "library":
                    link href=path("card", "1") testId="card-1":
                      text "Card 1"
                  elif e.name == "card":
                    link href=path("card", `${e.params.id}1`) testId=`related-${e.params.id}`:
                      text "Related card"
                  elif e.name == "find":
                    text `Results for ${query}`
                  else:
                    text "No reviews yet."
      row role="tablist":
        button role="tab"
          aria-controls="panel-library"
          aria-selected=(nav.tab == "library")
          press=pick("library")
          testId="tab-library"
          flex=1
          image "symbol:home"
          text "Library"
        button role="tab"
          aria-controls="panel-stats"
          aria-selected=(nav.tab == "stats")
          press=pick("stats")
          testId="tab-stats"
          flex=1
          image "symbol:chart"
          text "Stats"
        button role="tab"
          rel="search"
          press=find
          aria-controls="panel-find"
          aria-selected=(nav.tab == "find")
          testId="tab-find"
          flex=1
          image "symbol:search"
          text "Search"
```
