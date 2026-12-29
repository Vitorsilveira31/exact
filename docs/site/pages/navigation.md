# Navigation bars, tabs and split views

A route's `header` becomes the platform's navigation bar on iOS and macOS. Tabs keep a stack of screens each, and a split shows a list beside its detail when the window is wide enough. This guide builds a mail app with all three.

[Routes and overlays](contract.md#routes-and-overlays) covers how to declare routes and move between them. Read it first if `routes`, `push` and `outlet` are new to you.

## A mail app

```contract
routes nav:
  tab mail "/" split width=320 minWidth=700 empty=NoMessage Mail:
    message "/message/:id" Message
    compose "/compose" modal Compose
  tab search "/search" Search
  notfound render=build

type Mail = {
  id: string,
  from: string,
  subject: string,
}

fn mails() -> Mail[] = [
  Mail(id="1", from="Garden club", subject="Lunch on Friday"),
  Mail(id="2", from="Study group", subject="Compiler notes"),
]

component App:
  action pick(name: string):
    nav = select(nav, name)
  action follow(url: string):
    nav = top(nav).name == "message" && url.startsWith("/message/") ? replace(nav, url) : go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" navigate=follow width="100%" height="100%" display="flex" flex-direction="column":
      column flex=1 min-height=0 position="relative":
        outlet
      row role="tablist":
        button role="tab" aria-controls="panel-mail" aria-selected=(nav.tab == "mail") press=pick("mail") testId="tab-mail" flex=1:
          image "symbol:mail"
          text "Mail"
        button role="tab" aria-controls="panel-search" aria-selected=(nav.tab == "search") press=pick("search") testId="tab-search" flex=1:
          image "symbol:search"
          text "Search"

component Mail:
  view:
    column testId="inbox" navigationScroll="mail-list" position="absolute" inset=0 display="flex" flex-direction="column":
      header display="flex" align-items="center" padding="8px 16px":
        text "Inbox" role="heading" aria-level=1 flex=1
        link href=path("compose") aria-label="New message" testId="new":
          image "symbol:compose"
      list id="mail-list" listStyle="inset-grouped" flex=1 min-height=0:
        section:
          for m in mails() key=m.id:
            link href=path("message", m.id) testId=`mail-${m.id}`:
              text m.subject

component Message(id: string):
  action leave:
    nav = back(nav)
  view:
    column testId="message" position="absolute" inset=0:
      header display="flex" align-items="center" gap=8 padding="8px 16px":
        button id="back" press=leave aria-label="Back" testId="back":
          image "symbol:back"
        text "Message" role="heading" aria-level=2 flex=1
      for m in mails().filter(x => x.id == id) key=m.id:
        text `${m.from}: ${m.subject}` padding=16 testId="body"

component NoMessage:
  view:
    column align-items="center" justify-content="center" height="100%":
      text "No message selected" testId="empty"

component Compose:
  action cancel:
    nav = back(nav)
  view:
    column testId="compose" position="absolute" inset=0:
      header display="flex" align-items="center" padding="8px 16px":
        button "Cancel" id="back" press=cancel testId="cancel"
        text "New message" role="heading" aria-level=2 flex=1
      textarea value="" aria-label="Message" placeholder="Message" height=200

component Search:
  view:
    column testId="search" position="absolute" inset=0:
      header padding="8px 16px":
        text "Search" role="heading" aria-level=1
```

The screens of a stack share the `outlet`. Here the outermost element of each one has `position="absolute"` and `inset=0`, so it fills the box around the `outlet`. A screen without them starts where the screen below it started, and is as tall as its content.

The `column` around the `outlet` leaves room for the tab bar. In an app without tabs, put the `outlet` directly in `main` with `position="relative"` on `main`, as the example under [Grow a screen out of what was pressed](#grow-a-screen-out-of-what-was-pressed) does. `exact check` refuses a box between them (`lower-route-place`).

This app passes `exact check` on the web, iOS, macOS, Android and Linux. For Windows, remove `empty=NoMessage`.

`follow` replaces an open message at the top of the stack, so `back(nav)` returns to the list. The browser keeps its own history. After you follow links to two messages, the browser's Back button returns to the first message.

## What a header becomes

Put a `header` first in the route's component, after an optional `head`. Give it one heading for the title. A header with only bar controls can omit the heading.

| In the header | On iOS and macOS |
| --- | --- |
| The heading | The title. On iOS, `aria-level=1` is a large title and any other level a small one. macOS has one size. |
| A group containing only an `image "assets/mark.png" alt=""` followed by an `h2 "Library"` | On iOS the image replaces the centered inline title. macOS keeps the heading. |
| On a pushed screen, the control that [`navigationBack`](#going-back) names | The platform's Back button, which presses that control. With no such control, the platform adds its own. |
| Other buttons and links before the heading | Items on the leading side |
| The same after the heading | Items on the trailing side |
| `role="status"` text | An item on the corresponding side on iOS. The Mac toolbar skips it. |
| The first other text after the heading | The subtitle, on macOS and on iOS 26 and later |
| The first `input type="search"` | The search field |
| The first `role="tablist"` | A segmented control, one segment for each tab: in place of the title on iOS, in the middle of the toolbar on macOS. Keep the heading. It still names the page for the Back button’s history and for screen readers. |
| A menu or a `dialog`, and on macOS another `popover` | Nothing in the bar. It opens from its button, as it does elsewhere in the page. |

For a wordmark, put the image and heading together in their own row. Use a transparent image whose opaque pixels form the lettering. UIKit fits it at 24 points high, preserves its proportions and tints it with the system label color. The heading still names the page for VoiceOver and Back history. Keep the buttons outside the row and leave the title position free of tabs.

```text
header:
  row:
    image "assets/mark.png" alt="" height=24
    h2 "Library"
  button "Edit" press=edit
```

The web, Android and Linux draw the header in the page as you wrote it. Before a [`scroll document`](#going-back), the web also keeps it at the top of the window. None of them adds a Back button, so write one in each pushed screen, as `Message` does above. Without it, a person on Android has only the system gesture. Beside the inbox in a wide window, the same control closes the message.

On these hosts the `header` is an ordinary box, so its title and buttons stand under each other until you lay them out. Write `display="flex" align-items="center"` on the `header` and `flex=1` on the title to put them in one row, as this app does. To keep a subtitle under the title, put both in a `column` with `flex=1`. With `viewport-fit="cover"` on the root, give the `header` `padding-top="var(--exact-safe-area-inset-top)"` to keep it clear of the status bar. On a screen that does not scroll, put this padding [on the route](pitfalls.md#a-safe-area-inset-is-zero-inside-a-route) instead, so that the content also starts below the bar on iOS.

- On iOS, tapping the selected segment in the title runs that tab’s `press` again. Check whether the tab is already selected in your action to scroll its list back to the top.
- `exact check` warns [`lower-header-unplaced`](#warnings-and-refusals) for anything else in the header, such as a second search field. iOS leaves it out.
- On iOS, a large title shrinks into the bar as the page scrolls. In an app with `viewport-fit="cover"`, iOS finds the scroller by itself if one vertical `scroll` or `list` starts at the top of the page. Otherwise, set `navigationScroll` on the route's outer element to the `id` of the scroller. Without it, the large title stays in place, and in a `cover` app the content shows through behind it.
- For a small title on iOS and a level 1 heading elsewhere, choose the level by platform: `aria-level=(page.platform == "ios" ? 2 : 1)`, with `page` from [`exactPage()`](../../@main/modules/BUILTINS.md).
- The bar has one line for the title and ends a longer one with “…”. `overflow-wrap` has no effect there. On iOS, a small title stops growing at 21 points, so about 25 letters fit beside a Back button at every text size. A large title keeps growing. At the larger accessibility sizes it shows about 13 letters. Put a longer name in a heading of the page.
- In an iOS app with `viewport-fit="cover"`, a vertical `scroll` or `list` that reaches under the bar starts its content below it, and a short page bounces. Content exactly as tall as its `scroll`, for example with `min-height="100%"`, starts under the bar. Set `navigationScroll` to move it below.
- To be told when a refactor takes the bar away, add `requires="navigation-bar"` to the `header`, for example in a component that your screens share. `exact check` then refuses the header with the reason, such as a view that comes before it. The attribute adds nothing to the app.
- On iOS and macOS, a pushed screen with no `header` still gets a bar with a Back button. The first screen of a stack gets none.
- A `header` in the navigation root, beside the screens, is no bar. Every host draws it as you wrote it, and it stays when the screen changes. On iOS, it starts below the navigation bar of the current screen. With `viewport-fit="cover"` on the root, or `navigationBar="transparent"` on that screen, the bar takes no space from the root, so a header at the top overlaps it. It also overlaps the bar if the header itself reads `var(--exact-safe-area-inset-top)`, which starts it at the top of the window. To show only the shared header, set `navigationBar="none"` on the screens.

### Offer recent searches on macOS

Write `-exact-menu="search"` on a button to list it in the menu of the search field's magnifying glass. The app keeps the list of queries, so it decides what is worth repeating:

```contract
routes nav:
  home "/"

component App:
  state query = ""
  state recent: string[10] = []
  action find(value: string):
    query = value
  action search:
    if query.trim() != "":
      recent = recent.filter(q => q != query).prepend(query, 10)
  action forget:
    recent = []
  view:
    main navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationBar="auto":
          header:
            h1 "Cards"
            input type="search" value=query input=find submit=search aria-label="Search cards" placeholder="Search"
            for q in recent key=q:
              button q -exact-menu="search" press=find(q)
            if recent.length > 0:
              button "Clear Recent Searches" -exact-menu="separator search" press=forget
          text `Cards matching ${query}`
```

On macOS, a button in the `header` shows only in that menu, and a button in the page shows in both places. The other hosts draw the buttons where you write them. For an app that also runs on a phone, put them in the page, for example while the query is empty.

### Put actions and search at the bottom

In a native header on macOS or iOS, write `button "Undo" -exact-visibility-priority="high" press=undo` to keep Undo visible longer as space shrinks. The system moves `low` items into overflow before `standard` items (the default), then `high` items. This preference preserves the order of the buttons. It also applies to the iOS bottom toolbar. Before iOS 27, UIKit uses its default order.

On iOS 16 and later, `button "Done" toolbarPlacement="pinned-trailing" press=done` stays at the trailing edge of the header, past search and More. Keep the pinned group small because it cannot move into More. Use `button "Archive" toolbarPlacement="overflow" press=archive` for a command that belongs only in More. A disabled command stays in the menu. On macOS use a high priority for Done and an explicit menu for Archive.

On iOS 27.1 or later, give a header or bottom toolbar button `-exact-bar-axis="horizontal-only"` to hide it when no horizontal bar is available, or `"vertical-preferred"` to favor the side bar. `"automatic"` restores the default.

On iOS, the buttons of a toolbar row at the end of the route become the platform's bottom toolbar. Put an `input type="search"` between them to choose where search goes:

```contract
routes nav:
  home "/"

component App:
  state query = ""
  state filtered = false
  action search(value: string):
    query = value
  action filter:
    filtered = !filtered
  action add:
    query = ""
  view:
    main navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationScroll="cards" flex=1 min-height=0:
          header:
            h1 "Cards"
          scroll id="cards" flex=1 min-height=0:
            text `Cards matching ${query}`
          row role="toolbar" toolbarPlacement="bottom" aria-label="Card actions":
            button "Filter" press=filter aria-pressed=filtered
            input type="search" value=query input=search aria-label="Search cards" placeholder="Search"
            button "Add" press=add
```

On iOS 26 and later, an iPhone shows search as a field or a button to fit the width. The other actions leave while a person searches and return on Cancel. On iPad, inside a tab and on earlier versions, the search field is in the navigation bar and the buttons stay at the bottom.

The row must be the last child of the route's outer element, and the screen needs a navigation bar. Use one search field for each screen, here or in the `header`. The web, macOS and Android draw the row where you wrote it. Linux and Windows refuse `toolbarPlacement`.

### Put controls beside the search field

On iOS and macOS, one control can stand with the search field and choose what it searches. Write it next to the `input`, with `toolbarPlacement="search"` and the field's `id` in `aria-controls`. A `select` becomes a row of scopes. On iOS, [`select multiple`](controls.md#choose-several-values-on-the-web) puts a removable token in the field for each selected option. A `button` with `aria-pressed` turns one scope on and off, and shows its image if it has one.

```contract
routes nav:
  home "/"

component App:
  state query = ""
  state scope = "book"
  state pad = false
  action search(value: string):
    query = value
  action choose(value: string):
    scope = value
  action searching(event: ToggleEvent):
    pad = event.newState == "open"
  action done:
    close("words")
  view:
    main width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` flex=1:
          header:
            h1 "Words"
            row:
              input id="words" type="search" value=query input=search toggle=searching aria-label="Search words"
              select value=scope change=choose aria-controls="words" aria-label="Search in" toolbarPlacement="search" searchScopeActivation="text-entry":
                option "This Book" value="book"
                option "Library" value="library"
          text `${query} in ${scope}`
          if pad:
            button "Done" press=done
```

These choices are for the search of a route's `header` on iOS. `exact check` refuses them on the other hosts.

| Write | Result |
| --- | --- |
| `searchScopeActivation="text-entry"` on the `select` | The scopes appear with the first character and stay until the search ends. Without it they appear with the search. |
| `searchBarPlacement="stacked"` on the `input` | The field has a row of its own below the title at every width. Without it, or with `"automatic"`, the system chooses the place. A change during a search takes effect when the search closes. |
| `toggle` on the `input` | A `ToggleEvent` when the search opens or closes. The search stays open while the keyboard is away or the query is empty. |
| `close("words")` in an action | Ends the search as Cancel does. The field's `cancel` runs, and `preventDefault()` in it keeps the query. |

An `option` with `disabled` stays visible and cannot be chosen, on macOS and in a page on iOS. The search bar of an iOS `header` cannot show that, so leave the option out with an `if` there.

### Hide the bar or make it clear

`navigationBar` on the route's outer element takes one of five values:

| Value | Result |
| --- | --- |
| `auto` | The platform's bar. This is the default. |
| `none` | No bar. iOS and Android draw your `header` in the page, and the iOS edge swipe still goes back. Linux hides the `header`. |
| `transparent` | A clear bar over the top of the scrolling content, for a screen that starts with a photo. The background returns as the content scrolls. |
| `clear` | The title and buttons without a background, also while the content scrolls behind them, for a reading screen. |
| `opaque` | A background behind the title and buttons, also at the top of the content. |

From iOS 26 an `opaque` bar has no background behind a large title, because UIKit would draw it over the title. It appears when the title shrinks. For a background from the start, give the heading a small title, such as `aria-level=2`.

On iOS, a solid `background-color` on the route's outer element continues behind the bar and the home indicator when that element covers the screen. The bar's title, the clock and the battery turn light or dark where the system's colour would be hard to read on it. For the clock and the battery, your own `status-bar-style` comes first. In a [sheet](#sheets), an `opaque` bar takes the page's colour too.

The system's colour stays in these cases:

- **Title, before iOS 26:** while the content scrolls under the bar, unless the bar is `clear`, or `opaque` in a sheet.
- **Title on an `opaque` bar outside a sheet:** the bar keeps its own background, and its title keeps the system's colour. From iOS 26, a large title with no background behind it still changes.
- **Clock and battery, before iOS 26:** when the app's content area reaches the top of the window, as with `viewport-fit="cover"` on the root element.
- **Clock and battery, on iOS 26:** when the content area reaches the top of the window and the screen's bar is `opaque`.

`clear` and `opaque` change the iOS bar. Android, the web and macOS show your `header` as with `auto`, and Linux draws it without its background for `clear`.

A `chrome` block in the route's component sets the same things in one place:

```contract
routes nav:
  tab photos "/" Photos:
    photo "/photo/:id" Photo
  tab albums "/albums" Albums
  notfound render=build

component App:
  action pick(name: string):
    nav = select(nav, name)
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow width="100%" height="100%" display="flex" flex-direction="column":
      column flex=1 min-height=0 position="relative":
        outlet
      row role="tablist":
        button role="tab" aria-controls="panel-photos" aria-selected=(nav.tab == "photos") press=pick("photos"):
          text "Photos"
        button role="tab" aria-controls="panel-albums" aria-selected=(nav.tab == "albums") press=pick("albums"):
          text "Albums"

component Photos:
  view:
    column position="absolute" inset=0:
      header:
        text "Photos" role="heading" aria-level=1
      link "Open the lake photo" href=path("photo", "lake")

component Photo(id: string):
  chrome:
    title = `Photo: ${id}`
    bar = "none"
    tab-bar = false
  view:
    column position="absolute" inset=0:
      header:
        text id role="heading" aria-level=2

component Albums:
  view:
    column position="absolute" inset=0:
      header:
        text "Albums" role="heading" aria-level=1
```

`title` is the document's title, `bar` is `navigationBar`, and `tab-bar = false` hides the tabs while this screen shows. `scroll-edge = primary` names the screen's first vertical `scroll` or `list` as its `navigationScroll`.

### Grow a screen out of what was pressed

On iOS 18 and later and on Android, a new screen can grow out of the photo or card that opened it. Set `navigationSource` on the route's outer element to the `id` of that element:

```contract
routes nav:
  home "/" Photos
  photo "/photo/:id" Photo

component App:
  view:
    main navigationBack="back" width="100%" height="100%" position="relative":
      outlet

component Photos:
  view:
    column position="absolute" inset=0:
      header padding=16:
        text "Photos" role="heading" aria-level=1
      for n in ["1", "2", "3", "4"] key=n:
        link `Photo ${n}` id=`photo-${n}` href=path("photo", n) width="8rem" height="6rem"

component Photo(id: string):
  action leave:
    nav = back(nav)
  view:
    column navigationSource=`photo-${id}` position="absolute" inset=0:
      header display="flex" align-items="center" gap=8 padding=16:
        button id="back" press=leave aria-label="Back":
          image "symbol:back"
        text `Photo ${id}` role="heading" aria-level=2 flex=1
```

The element must be on the screen right below. On iOS, Back returns the screen to it, and a person can also pinch the screen or drag it down. On Android, Back moves as it does everywhere else.

A screen opens as usual when the element is missing or when the person has asked for less motion. On Android this also goes for an element that is scrolled out of sight, and for a screen with a text field, a video or a native view. On iOS, a screen whose element is out of sight zooms from the middle, and a `modal` zooms only the screens after its first. The web, macOS, Linux and Windows open every screen as usual.

### Going back

Back removes the top screen and does nothing on the first one. iOS adds the edge swipe, macOS a toolbar button, Android its system gesture, and Linux the Back key, Alt+Left and Escape.

A screen under another one stays mounted and its values stay up to date. Nobody can press or type there, but a [module's view](../../@main/modules/AUTHORING.md#build-a-widget) on it can still send its events.

`navigationBack="back"` on the root names a control by its `id`. While that control is on screen, Back presses it instead, so Back and Cancel do the same thing in the example's compose screen. The value is an `id`, not the name of an action: `lower-navigation-back-id` warns when nothing has it.

On iOS the bar shows a chevron for that control. Write `navigationBackDisplay="text"` beside a pushed screen's `navigationKey`, or on the root for every pushed screen, to show the control's own title instead, such as Cancel in an editor. The edge swipe works as it does with the chevron: it goes back when the control's action is only `nav = back(nav)`, and is off when the action does more. `"automatic"` on a screen brings its chevron back. The other hosts refuse the word, so put it in an arm for iOS if the app has other targets.

On iOS, adding `testId="detail-back"` to that control keeps the system Back button and its history menu. In an XCTest on iOS 17 or later, use `app.navigationBars.buttons["detail-back"]`. On iOS 16, find the system button with `app.navigationBars["detail-back"].buttons["BackButton"]`. If the control is disabled or has a nonblank `aria-label`, the bar shows a custom button with the identifier on the button itself.

On Android, Back on the first screen of any tab leaves the app.

A screen that opens or closes on Android slides a short way in the reading direction while the old screen fades out and the new one fades in. On Android 14 and later, a Back gesture moves the screen with the finger instead, where the screen can follow it. If one of the two screens has a text field, a video, a frame or another native view, the new screen is in its place at once, and the old one slides away over it without that view. The change shows at once in these cases:

- The action replaces the screen, selects another tab or goes back more than one screen, or it sets `motion(transition="none")`.
- One of the two screens is a sheet, a `modal` or a column of its own.
- The screen under the one that closes gets its first text field, video, frame or other native view in the same change.
- The screen that closes has a `translate`, a `rotate` or a `scale` of its own, or another place than the screen under it.
- Animations are off in the settings of the device, or the person explores the screen by touch, as with TalkBack.

To give a screen a movement of its own, such as a fade, [choose how it opens and closes](motion.md#choose-how-a-screen-opens-and-closes).

On the web, Back and Forward put the page and each `scroll`, `list` or `overflow="auto"` box where the reader left it. Write `scroll-restoration="manual"` on a box that your app places itself, such as a carousel with a bound `scrollLeft`.

Within the same web document, Back and Forward also return focus to the control that had it, such as the link that opened the next page. If that control is gone, hidden or disabled, focus moves to the page's first heading. An action that goes back can focus another control instead with `focus` or `selectText`, as [Sheets](#sheets) shows.

To link to a part of a page, give the part an `id`, as in `h2 "Install" id="install"`, and write `link "Install" href="/guide#install"`. On a standalone web page or an embedded app with document history, the link scrolls the window and any scroll box around the part, if the part is there when the page opens. For a part that appears later, such as with its data, read `fragment(top(nav))` in the view. The page then scrolls when the part appears, unless the reader clicks, types or scrolls first.

Back and Forward within the same document use the reader's saved position instead of the part. A reload does too, unless the app reads `fragment(top(nav))`: it then goes to the part again.

On the web, `scroll document` makes a screen's scroller the page itself: the window scrolls it, so Page Down works from the first moment and a phone's browser hides its toolbar. Around it, use `column` boxes with the height of the window, with `height="100%"`, `flex=1 min-height=0` or `position="absolute" inset=0`. A `header` before the scroller stays at the top. A box with `position="fixed"` can stand beside it too. Move any other box into the header or into the scroller, where `position="sticky"` with `bottom=0` pins it. A web app built with `--embed` can use the word when it also has `--history document`, and its offsets then begin where the app is mounted. On the other platforms the word changes nothing.

### Step from one item to the next

A "Next" button on a page can change the page in place. Both of these leave the list under the new page:

- `nav = replace(nav, path("message", id))` changes the page on top. If the address is another one, the page is a new visit: its state starts anew, and it opens at its top. If the address is the same, nothing changes.
- `nav = go(back(nav), path("message", id))` takes the page away and opens another in one step. The page is a new visit even at the same address.

Neither tells a screen reader that the page is a different one. On iOS, VoiceOver stays where the button was and says nothing. Say it in a [live region](accessibility.md#announce-a-result) of the root component, outside the `outlet`, because a region on the page itself is new too. Set its text in the action that steps, as in `heard = "Message 3 of 12"`.

## Tabs

`tab mail "/"` declares a tab, and the routes indented under it belong to its stack. `select(nav, "mail")` shows a tab as the person left it. Selecting the tab that already shows returns it to its first screen. With `outlet`, each tab button needs `aria-controls="panel-<tab name>"`.

The first tab's path must be `/`, or the app needs a `notfound` route.

A tab bar is native on iOS and on macOS, but each asks for different content:

| Host | When it draws its own control |
| --- | --- |
| iOS | A horizontal bar with at least two visible tabs becomes a `UITabBarController` when each tab has a name and an icon: a symbol, a bundled PNG or a photo from the web. For an icon alone, supply the name with `aria-label`. |
| macOS | A row of at least two text-only tabs, one of them selected and with no gap between them, can become an `NSSegmentedControl`. [Tabs and segmented choices](controls.md#tabs-and-segmented-choices) lists what else keeps it a drawn row. |
| Web, Android, Linux, Windows | Never. The row is drawn as you wrote it. |

So the example has a native tab bar on iOS and a drawn row on the Mac. Without the images it is the other way around.

- On iOS, a tab's icon can be [a photo at an `https://` address](../../@main/contract/reference/docs/recipes/tabs.md) in a [standalone app](platforms/ios.md#build-a-standalone-simulator-app), in `exact dev ios` and in a Simulator app that `exact build ios` stamps. For the last two, the app must not link the [module SDK](platforms/ios.md#build-the-app), as an app with its own native module does.
- A photo leaves the bar as you wrote it in a stamped device app, and in an app with a canvas, a collection or a declared game world.
- Text inside a box in a tab, such as `row: text "3"`, is its badge on iOS.
- `aria-label` on a tab is what VoiceOver says in place of the visible text. The bar and the sidebar keep showing the text.
- `inert` on a tab, or on the `tablist`, keeps it in the bar and in the sidebar, but VoiceOver and the keyboard pass it. The screens in the tab stay.
- `rel="search"` marks one tab as the search tab on iOS 18 and later. On the web, Linux and Windows, which draw the row as you wrote it, that tab looks and works like the others. On iOS, to let Cancel in the search field go back to the tab that the search was opened from, see [Return from a search tab](../../@main/contract/reference/docs/recipes/tabs.md#return-from-a-search-tab).
- iOS 26 sets the search tab apart from the others. iOS 27 keeps it among them. Write `tabPlacement="separate"` on the tab to set it apart there too. Before iOS 26 there is no such look. The other hosts refuse the word, and so does a tab without `rel="search"`.
- `appearance="none"` on the `tablist` keeps your own drawing on iOS.
- iOS does not show a row between the pages and its tab bar, such as "No connection" or a player. The bar covers the row, and its space stays empty. Write `navigationTabAccessory=true` on the row, and iOS 26 and later show it in a capsule above the tabs. For an earlier iOS, put the row inside each page.
- To adapt a player in a standalone UIKit app without Canvas, give the accessory row `id="player"` and declare `type Bars = { tabAccessoryEnvironment: string? }`. Inside the component, read `resource bars = exactGeometry("player") as shape Bars`. Keep Play in the row and hide secondary text when `(bars.tabAccessoryEnvironment ?? "regular") == "inline"`. UIKit reports `"regular"` when the accessory has its own row. Before iOS 26 or outside an active accessory, the value is `none`. To test both placements, override the accessory trait on the mounted UIKit strip. In the iOS 27 simulator probe, programmatic scrolling kept the strip regular at both text sizes. Explicit trait overrides changed the reading to inline and back while Play kept focus.
- `toolbarPlacement="sidebar-adaptable"` on the `tablist` asks for a sidebar. On iOS 18 and later a person can turn the tab bar of a wide iPad window into one and back. iPadOS picks the one that shows first. The selected tab and the screens in it stay, also if other tabs come, go or change their names. A narrow window and an iPhone keep the ordinary bar.
- On iPadOS 18 and later, use `row role="tablist" id="workspace" toolbarPlacement="sidebar-adaptable customizable"` for the first native tab bar outside the keyed screens. Each visible tab needs an icon and a name, either visible text or an `aria-label`. Keep the row’s literal `id` and each tab’s distinct literal `id` stable across updates. For example, give Library `id="library" toolbarPlacement="fixed"` to keep it in place and Stats `id="stats" toolbarPlacement="optional"` to start it in the sidebar. UIKit remembers where people put Stats even if you translate its label. Reset restores the current defaults. One `rel="search"` tab can omit its ID and uses the system placement.
- A long press or a secondary click on a tab opens the menu that its [`contextPopover`](interactions.md#open-a-menu-from-a-tab) names, and a tab with `dropAccept` [takes what is dragged](interactions.md#drop-on-a-tab), in the bar and in the sidebar.
- On iOS 18 and later, a tab of the native bar can leave the bar while the window has a compact width. For example, give Library `id="library"` and History `id="history" toolbarPlacement="compact-in(library)"`. At a compact width, the bar leaves History out and highlights Library while History is selected. Put a link to History on a Library page, so people can still reach it. While Library itself is hidden, History shows in the bar.
- For `compact-in`, both tabs need unique literal `id`s in the same horizontal `tablist`, and the named tab takes no `toolbarPlacement` of its own. The web, Android, macOS, Linux and Windows refuse it, and every host refuses a value chosen by a condition. In a shared app, write the History button twice: with the placement under `if page.platform == "ios":`, and without the placement and the `id` under `else:`, with `page` from [`exactPage()`](../../@main/modules/BUILTINS.md).
- To hide a tab, set `display="none"` on it. An `if` around it changes which tabs exist.

On macOS, `toolbarPlacement="sidebar-adaptable"` moves a tab bar whose tabs each have a symbol or bundled PNG out of the page and into the sidebar of the window, with their images, badges and order. The page gets the rest of the width. The arrow keys choose a tab. The button in the toolbar, **View > Show Sidebar** and Control-Command-S hide the sidebar and show it again. The main window and each [named window](windows.md#three-ways-to-open-one) remember the width of their sidebar and whether it was hidden. A page that hides the `tablist` hides the sidebar with it, and the button too.

On a Mac, if any tab has an `https://` photo, the whole bar stays in the page.

On iOS 18 and later, the sidebar of a wide iPad window can also list links below the tabs, such as favorites. After the `tablist` with `toolbarPlacement="sidebar-adaptable"`, add one `column toolbarPlacement="sidebar"` in the same parent. Name each section with `aria-label`:

```text
column toolbarPlacement="sidebar":
  section id="favorites" aria-label="Favorites" toolbarPlacement="sidebar-collapsed":
    for d in decks key=d.id:
      link d.name href=path("deck", d.id)
    button "New Deck" press=newDeck
```

- Put each `link` and `button` directly in the section. A `link` becomes a row, and a `button` becomes an action of the section.
- `sidebar-collapsed` starts the section closed on iOS 26.1 and later.
- These rows appear only in the sidebar. Repeat important links in a page for an iPhone and for windows that show the tab bar.
- The web, Android, macOS, Linux and Windows refuse `sidebar` and `sidebar-collapsed`. In a shared app, write the column under `if page.platform == "ios":`, with `page` from [`exactPage()`](../../@main/modules/BUILTINS.md), and show ordinary links in the page on the other hosts.

The `tablist` itself can keep `sidebar-adaptable` on both iOS and macOS.

The web, Android, Linux and Windows refuse the word, so an app for them too writes `toolbarPlacement=(page.platform == "ios" || page.platform == "macos" ? "sidebar-adaptable" : "")`, with `page` from `exactPage()`. For a Mac that keeps the row in the page, leave `"macos"` out.

[Recipe: tabs](../../@main/contract/reference/docs/recipes/tabs.md) has a tab bar that shrinks as the page scrolls.

## Show a list beside its detail

`split` on a route's line shows that route and the screen below it side by side:

```text
tab mail "/" split width=320 minWidth=700 empty=NoMessage Mail:
```

| Field | Meaning | Default |
| --- | --- | --- |
| `width` | The list's width | 320 |
| `minWidth` | The window width at which the split opens | 600 |
| `minPane`, `maxPane` | The smallest and largest list widths. Set both to allow resizing. | |
| `empty` | A component for the detail side while nothing is open. It can have no state. | Blank |

For example, `library "/" split Library width=440 minPane=390 maxPane=610 empty=Empty:` starts the list at 440 points. Drag its edge to give the list between 390 and 610 points. The article wraps to fit the remaining space. Opening another article keeps the chosen width. A smaller window can temporarily narrow the list.

| Host | List width |
| --- | --- |
| Web | Drag the divider. |
| iPadOS 26 or later | Drag the edge between two columns in a regular-width window. |
| macOS | Drag the divider or use Tab to focus it and press Left or Right. Double-click to return to `width`. |
| Earlier iPadOS, Android, Linux and Windows | The declared width stays fixed where the host shows a split. |

On iPad, `exact dev ios` and apps stamped by `exact build ios` show both columns when the window is wide enough. Dragging the edge between columns on iPad requires a [standalone build](platforms/ios.md#link-the-whole-app-from-a-checkout). If Exact warns that an older host lacks the split presenter, [update the host pack](platforms/ios.md#build-the-app).

Below `minWidth`, the app shows one screen at a time, and the message opens on top of the list. An open message stays open when the window changes size. Without `minWidth`, an iPad also shows one screen while its window is compact, as in Slide Over.

- The split needs a route line. A list and a detail in one window do not split by themselves.
- The detail must be a route indented under the split route, and not a `modal` one (`route-split-leaf`).
- A split can hold one more split, for three columns.
- Windows refuses `empty`.

A page can change its own column while the split is open. In a hand-written stack, give the list's pane a computed `navigationSplit`:

```text
derive pane = closed ? "collapsed" : wide > 0 ? `${wide}` : "none"
```

```text
column navigationKey=`${e.id}` navigationSplit=pane:
```

- `"collapsed"` hides the column, and the page above it takes the room. The list keeps its state. With three columns, the second list stays beside the detail.
- A width such as `"280"` replaces `width`, between `minPane` and `maxPane` if the route has them. If the columns ask for more than the window has, the later ones get what is left. The list cannot be dragged while its page sets the width.
- `"none"` returns to `width`, or to the width the person chose.

The columns move at once, and the URL stays the same. Each visit to the list has its own value. `splitCollapsed` does not change when a page hides its column.

`navigationSplit="split"` on the first pane of a hand-written stack means the same as the route line. Without a split route, `navigationSplit=320`, with a number, splits only the published web page, from 900 pixels. iOS, macOS and Android ignore it, and Linux and Windows refuse it. Linux takes `"none"` there.

### Hide the list

On an iPad and a Mac, a person can hide the list to read at the full width of the window. Give them a button, or let the system's own controls do it:

```text
component Article:
  derive hidden = paneHidden(nav, "library")
  action toggle:
    if hidden:
      showPane("library")
    else:
      hidePane("library")
  view:
    button (hidden ? "Show Library" : "Hide Library") press=toggle
```

`paneHidden(nav, "library")` is true while the person has the list hidden, whether they used your button, the system's button, a swipe or a menu. All three calls take the literal name of a route with `split`.

- Hiding the list is no navigation. The address, Back, and the article's scroll position and state stay as they are. The hidden list keeps its own scroll position and state.
- The choice does not depend on the width of the window. While the app shows one screen at a time, `splitCollapsed` is true, `paneHidden` keeps its value, and `showPane` and `hidePane` set what happens when there is room for both again.
- On iPadOS 26 or later the bar has the system's sidebar button. An app that uses one of the three calls keeps the two side by side in portrait too. Where the system has no room for both, it shows the list over the article, and `paneHidden` is false while the list is on screen.
- On macOS an app that uses one of the three calls also has **View > Hide Sidebar** and Control-Command-S. They act on the key window. Your own command with the same shortcut wins, and the menu item then has no shortcut.
- `navigationSplit="collapsed"`, with which a page hides its own column, does not change `paneHidden`. The list is on screen only while neither hides it.
- Only the first column can hide. Each window has its own choice, and a new launch starts with the list shown.
- The component in `empty` can ask `paneHidden(nav, "library")` and call `showPane`. It reads `nav` but cannot assign it.
- On iOS, run `exact dev ios` with a CLI built from an Exact checkout, which [links the whole app](platforms/ios.md#link-the-whole-app-from-a-checkout), or build [a standalone `core` app](platforms/ios.md#build-the-app). The `exact dev ios` of an installed toolchain and stamped `exact build ios` builds refuse the three calls. Every iOS build refuses them in an app that draws a canvas or declares `surfaces` or `worlds`.
- Android, Linux, Windows and the web refuse the three calls (`route-split-target`).

A covered or hidden page keeps its timers and requests running. To pause one of them, use [`visitVisible()`](contract.md#pause-while-a-page-is-covered).

## Sheets

Write `modal` on the route to open a sheet on the web, iOS, macOS and Android. Give the sheet a heading, as in `Compose` above. To choose the opening height on the web, iOS and Android, put it first in `detents`.

```text
settings "/settings" modal detents="medium,large" Settings
```

On iOS, a solid `background-color` on the route's outer element fills the whole sheet, also behind the bar and the home indicator. The bar's title turns light or dark where the system's colour would be hard to read on it. Before iOS 26 it does so only while the page is at its top, unless the bar is `clear` or `opaque`. An element that is translucent, rounded, faded or inset colours only its own box, and the sheet keeps its own background around it. Without a `background-color`, the sheet's look depends on the iOS version:

- From iOS 26, the system's sheet material shows through the page, and through pages without a `background-color` that are pushed inside the same sheet.
- Before iOS 26, the sheet has the background of the system: white in light mode and black in dark mode.

A page that scrolls a list with `listStyle="grouped"` or `"inset-grouped"` gets the system's background for grouped lists instead.

For a solid sheet on every version, write `background-color="-exact-background"` on the outer element of each page in it.

[`color-scheme`](forma.md#light-and-dark) on the same element picks light or dark for the page, its bar and the buttons in it, but not for the sheet material. Set a `background-color` with it, so that light text does not end up on a light sheet.

The bar and the toolbar of a pushed screen follow the `color-scheme` of its outer element too. If such a screen has no `background-color` and its title could not be read on the app's background, the screen gets the background of the system.

In a browser narrower than 840 pixels, `medium` opens halfway up the window. `large` leaves a gap at the top. `120` is 120 pixels high and `45%` is a share of the window’s height. `fit-content` fits the contents. No sheet passes the limit of `large`. With two stops, press Resize or drag the handle to switch heights. From 840 pixels on, the sheet is a centered card.

The browser names the dialog after its heading and moves focus inside. Escape and a press on the dimmed page use the sheet's Back control, if present. Going back in a browser returns focus to the opener, unless the action also calls `focus` or `selectText`:

```text
action choose:
  nav = back(nav)
  focus("draft")
```

The focus then goes to `draft` at once, and it stays there or where the person moves it next. This also holds for a pushed page and for an action that opens a sheet. In a browser, a modal route is a sheet only over a page that was already on the screen.

Otherwise it shows as a full page, so include a way back such as Cancel. For example, this happens when:

- Someone opens the address directly or reloads it.
- An action starts a new stack with the modal route, as in `nav = reset(nav, path("login"))` after a sign-out.
- An action uses `open` to show the modal route together with a parent page that was not on the screen.
- A guard redirects to the modal route, and no page that was on the screen is left under it.

In a stack that you write with `for e in stack(nav)`, a sheet can change its height while it is open on iOS and Android. Bind `navigationSelectedDetent` on the page's outer element, the one with `navigationKey`, to one of the route's `detents`. The sheet moves when the value changes, and a person can still drag it elsewhere. To ask for the same height again, also bind `navigationDetentRequest` to a number and raise it. `navigationGrabber="visible"` or `"hidden"` shows or hides the handle:

```text
column navigationKey=`${e.id}` navigationSelectedDetent=(editing ? "large" : "medium") navigationGrabber="hidden":
```

On iOS, Android and the web, a page can also change which heights its sheet offers while it is open. List every height on the route line, then bind `navigationDetent` on the page's outer element to the ones available now. This sheet has no 120-point stop while its text is being edited:

```text
lookup "/lookup" modal detents="120 medium large" undimmed="120"
```

```text
column navigationKey=`${e.id}` navigationDetent=(editing ? "medium large" : "120 medium large"):
```

- Name heights from the route's `detents`, spelled the same way and each once. Every possible value must be written out in the app, and none can be empty. In a conditional, either branch can list the heights in any order. The route sets their order.
- In a tab, put the same binding on the keyed page inside `for e in t.stack key=e.id:` under `for t in nav.tabs key=t.name:`. If a page serves several sheet routes, each needs `detents` for a computed list. Use a test such as `if e.name == "lookup" || e.name == "notes":` to limit the binding to those routes.
- For a single literal, write the heights from shortest to tallest, as in `navigationDetent="medium large"`. In that literal, keep point heights separate from `medium` and percentages.
- If the current height is no longer offered, the sheet moves to the next taller one, or to the tallest that is left. When the height is offered again, the sheet stays where it is. To move it back on iOS and Android, also bind `navigationSelectedDetent`.
- On iOS, while the `undimmed` height is not offered, the page behind is dimmed and takes no touches. On Android and the web it never takes them.
- A `navigationSelectedDetent` that is not offered is ignored.
- The page stays open and keeps its text and scroll position.
- In a browser at least 840 pixels wide the sheet is a centered card, and the list changes nothing.
- In a browser, a page that computes `navigationPresentation`, or sets it on a `modal-on-compact` route, has no Resize handle. If its list starts with `medium` or `fit-content`, it has that height. Otherwise it is as tall as `large`.

On Android a sheet ends at the status bar and the navigation bar, also with `viewport-fit="cover"`, so `var(--exact-safe-area-inset-top)` is 0 on its pages.

To let the sheet reach the top edge of the screen on Android, add `navigationFullSizeContent="true"` to the same outer element:

```text
column navigationKey=`${e.id}` navigationFullSizeContent="true" background-color="-exact-background" position="absolute" inset=0:
```

- At a stop as tall as the window, such as `large`, the sheet's background goes on behind the status bar and the camera cutout. The page, or its `header`, still starts below the status bar, so do not add padding for it. A lower stop looks the same as without the attribute.
- The upper corners are square at the top of the screen and round again as the sheet is dragged down. A `border-radius` on the page keeps its own corners.
- The status bar icons become light or dark to suit the sheet's background, and change back when the sheet moves down or closes. On a sheet narrower than the window they stay as they are.
- The first page of the sheet decides for the pages pushed inside it. The value can be computed.
- iOS, macOS and the web accept the attribute on a sheet, and it changes nothing there.

On Android a modal route without `detents` covers the whole window, and so does one that shows a `video`. With `viewport-fit="cover"` such a page starts under the status bar. Add `padding-top="var(--exact-safe-area-inset-top)"` to its outer element. On Android a page’s `navigationDetent` can only choose among the `detents` of its route. On macOS, Linux and Windows a page cannot set it.

Three other route options change the presentation.

- `fullscreen` covers the whole window.
- `modal-on-compact` is a sheet below 600 pixels and an ordinary pushed screen above that.
- `inspector` is a column at the trailing edge, beside the page it belongs to. macOS and iOS 26 or later show the column when that page is the second column of a `split` and the window has room. Everywhere else the route is a sheet, as with `modal`. Nest it under the route of that page.

On iOS, put `-exact-defer-system-gestures="bottom"` on a full-screen drawing page to let a stroke start at the bottom edge. A repeated swipe can still go Home. The home indicator keeps its usual visibility. Dismissing the page restores the presenter's preference. To request several edges, separate their names with spaces, as in `"left bottom"`. Use physical edges (`top`, `right`, `bottom`, `left`) or `"none"` to clear an ancestor's request.

[Recipe: edit in a sheet](../../@main/contract/reference/docs/recipes/edit-sheet.md) fills a form from a row and saves it.

### Let a page ask for a sheet

In a stack that you write with `for e in stack(nav)`, a page whose route line has no `modal` can still open as a sheet on iOS and macOS. Set `navigationPresentation` to `"modal"` on the page's outer element, the one with `navigationKey`. The value can be computed for each visit:

```text
main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
  for e in stack(nav) key=e.id:
    column navigationKey=`${e.id}` navigationPresentation=(e.name == "add" ? "modal" : "") background-color="-exact-background" position="absolute" inset=0:
```

- On iOS, a keyed page with `navigationPresentation="modal"` can set a literal `navigationDetent="large"`, `"fit-content"` or a list such as `"fit-content large"`. If every sheet route that can show this page declares `detents`, the list chooses among those heights. If any sheet route omits `detents`, the list supplies heights only for routes that omit them. On those routes, `navigationSelectedDetent` selects a height from the page’s list. For `fit-content`, leave out `height` and a full-height `min-height` such as `"100%"` or `"100vh"` so the children set the page’s height. Even with `position="absolute" inset=0` the page measures its content at the sheet’s width. The key must identify a stack entry for UIKit to present a sheet.
- With an empty value, a page whose route line has no `modal` opens as an ordinary pushed screen.
- On iOS, macOS and Android, a computed value works only inside a navigation root: put `navigationKey` on the app's outer root element, or `navigationBack` on an enclosing element. Outside one, the page opens in place.
- The value can read state or `exactViewport()`. An open page then changes its presentation when the value changes.
- On Android the page covers the whole window, as a `modal` route without `detents` does. For a sheet with heights there, write `modal` and `detents` on the route line.
- In a browser, a computed `"modal"` makes the page a modal dialog with the size that you give it, not a sheet. The page below stays visible behind it, so set a `background-color`. For a sheet in the browser, write `modal` on the route line and leave out `navigationPresentation`.
- Linux and Windows refuse the attribute.

### Return a choice from a sheet

A screen can open a picker and get the person's choice back. Name the action that receives it in `push`, and pass the value to `back`:

```contract
routes nav:
  card "/" Card:
    decks "/decks" modal Decks

component App:
  view:
    main width="100%" height="100%":
      outlet

component Card:
  state deck = "Inbox"
  action choose(name: string):
    deck = name
  action pick:
    nav = push(nav, path("decks"), result=choose)
  view:
    button `Deck: ${deck}` press=pick testId="deck"

component Decks:
  action travel:
    nav = back(nav, result="Travel")
  action cancel:
    nav = back(nav)
  view:
    column gap=8 padding=16:
      h2 "Choose a deck"
      button "Travel" press=travel testId="travel"
      button "Cancel" press=cancel testId="cancel"
```

The screen that opened the picker gets the choice and keeps its other state. A plain `back(nav)` returns nothing. If the picker was opened by its address or an ordinary link, `back` with a `result` only goes back. The picker route can also omit `modal`.

The compiler checks these rules:

- Both screens are components named in `routes`, and `push` names the picker with `path(...)`.
- The receiving action belongs to the screen that calls `push`. It takes one parameter with a type, and each of its statements assigns that screen's own state. It cannot read route parameters (path or query), injected values or route resources, even through a derive.
- A `push` or `back` with `result` is the only statement in its action.
- A screen can call `back` with a `result` only if some `push` to it has one. The value has the type of the receiving action's parameter, and every such `push` uses the same type (`route-result`).

Only the screen on top can open a picker or return a choice. In a split, the list's screen can open one while nothing is open beside it. Otherwise the press does nothing.

Leaving the picker in any other way cancels: swiping its sheet down, the system's Back, or the browser's Back button. On the web the picker has its own address. After the browser's Back, Forward shows the picker again, but a choice there only goes back. The same holds after a reload, which ends the wait for a choice, and in a second tab that opens the address.

### Close, Cancel and Done with the system's words

On iOS and macOS, a button directly in a route's `header` can say what it is for, and the system names it. Give it `-exact-button-role` and leave out the title and the image.

```contract
routes nav:
  home "/":
    editor "/editor" modal

component App:
  state draft = ""
  action edit:
    draft = ""
    nav = push(nav, "/editor")
  action leave:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="leave" position="absolute" inset=0:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0:
          if e.name == "home":
            button "Edit" press=edit
          else:
            header:
              if draft == "":
                button id="leave" -exact-button-role="close" press=leave
              else:
                button id="leave" -exact-button-role="cancel" commandfor="discard" command="show-modal"
              h1 "Editor"
              button press=leave disabled=(draft == "") -exact-button-role="confirm" -exact-return-presses="default"
            input bind=draft aria-label="Name"
            dialog id="discard" role="alertdialog" aria-label="Discard changes?":
              button "Keep Editing" commandfor="discard" command="close"
              button "Discard Changes" destructive=true commandfor="discard" command="close" press=leave
```

| Role | iOS 26 and later | Earlier iOS | macOS |
| --- | --- | --- | --- |
| `close` | An × | An × in a circle | "Close" |
| `cancel` | An × | "Cancel" | "Cancel" |
| `confirm` | A prominent checkmark | A bold "Done" | "Done" |

- The words are in the app's language, on the button, in VoiceOver and in the overflow menu.
- A title replaces what the button shows, as in `button "Save Deck" press=save -exact-button-role="confirm"`. Without a title, an `aria-label` such as "Close Preview" keeps the symbol on iOS and gives the button that name in VoiceOver and in the overflow menu. The Mac shows it.
- The `header` must be the navigation bar of a route in `routes`. If the compiler cannot confirm that, it refuses the role as `lower-route-bar` and says why, for example a second heading or a condition before the `header`.
- The role changes no behaviour. Your `press` or command still closes the sheet, asks or saves.
- Write the role as one of the three words. When it depends on state, put one button in each arm of an `if`, as above.
- The web, Android, Linux and Windows have no words of their own for these buttons and refuse a role without a title. To keep one source, add `-exact-fallback-title="Done"`: those hosts show it as the button's title, and iOS and macOS ignore it. `button press=save -exact-button-role="confirm" -exact-fallback-title="Done"` is a checkmark on an iPhone and a button that says "Done" in a browser test. An `aria-label` does not become a visible title.

## Test it

Save this test in `app.test.contract` beside the mail app and run `exact test`. The `size` step sets the window width and height.

```contract-test
test "a wide window shows the list, then the message beside it":
  size 1200x800
  clock settle
  expect text "empty" == "No message selected"
  tap "mail-1"
  clock settle
  expect layout "inbox" width == 320
  expect layout "message" width == 880
```

`exact test` does not draw native bars. Run the app on a phone and a Mac to see those.

## Warnings and refusals

| ID | Cause |
| --- | --- |
| `lower-header-unplaced` | The bar has no place for something in the `header`. |
| `lower-header-no-bar` | The `header` has two headings, or content and no heading, so there is no bar. |
| `lower-route-bar` | The compiler cannot confirm that a `header` with `requires="navigation-bar"`, or with a button that has a role, becomes the bar, or `navigationBar` is on an element that is not a route, such as the navigation root. |
| `lower-back-twice` | A pushed screen draws its own Back button and gets the bar's too. |
| `lower-screen-by-state` | Screens are switched with `if`. Use routes, so Back and links work. A panel with `flex-shrink=0` beside the page can switch its content. |
| `lower-route-place` | A pane is not directly inside the navigation root, or a tab has no matching `aria-controls`. |
| `lower-route-scroll` | `navigationScroll` names no scroller in the route. |
| `route-split-leaf` | A `split` route has no screen under it to show. |
