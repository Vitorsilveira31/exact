# Accessibility and screen readers

Exact passes names, roles and states to the platform's screen reader: VoiceOver on iOS and macOS, TalkBack on Android, Orca on Linux, and whichever one a reader uses with their browser. Each platform is told a different amount. This guide shows what to write so that the same app works with all of them, and where to add a visible cue because a host leaves something out.

[Accessible names and roles](controls.md#accessible-names-and-roles) has the rules for naming a control and the roles each host accepts.

## A list that reads well

```contract
type Message = { id: string, from: string, subject: string, unread: bool }

component App:
  state messages: Message[64] = [
    Message(id="m1", from="Garden club", subject="Picnic on Sunday", unread=true),
    Message(id="m2", from="Travel desk", subject="Train times", unread=false),
  ]
  state note = ""
  action archive(id: string, from: string):
    messages = messages.filter(m => m.id != id)
    note = `Archived the message from ${from}.`
  view:
    main:
      column padding=16 gap=12:
        h1 "Inbox"
        text note role="status" aria-live="polite" testId="note"
        if messages.length == 0:
          text "No messages"
        list listStyle="none" gap=8:
          for m in messages key=m.id:
            row role="listitem" gap=8 align-items="center":
              column role="group" flex=1 a11y-merge=true testId=`about-${m.id}`:
                text m.from
                text m.subject
                if m.unread:
                  image "symbol:mail" alt="Unread"
              button press=archive(m.id, m.from) aria-label=`Archive ${m.subject}` testId=`archive-${m.id}`:
                image "symbol:delete" aria-hidden=true
```

This app passes `exact check` on the web, iOS, macOS, Android and Linux.

- `a11y-merge=true` joins the text and `alt` into one label. With `role="group"` the first message appears in the browser's accessibility tree as a group named "Garden club, Picnic on Sunday, Unread". On iOS that name is one text item in VoiceOver. On macOS it is a group with that name. The button stays a separate stop.
- On iOS, a group that also holds a button or other visible content stays a container. VoiceOver reads its name on entering it, so put the button beside the group, as above, when the name must be a stop of its own.
- Use a literal `true` or `false` for `a11y-merge`. Keep it inside the `for` and omit `aria-label` on the same element.
- A child stays out of the label while its own `display` or `aria-hidden` attribute, or one on an element around it inside the group, hides it. With `text "Answer" display=(shown ? "flex" : "none")`, a screen reader reads the answer only while `shown` is true. `aria-hidden=(!shown)` does the same for the label but leaves the text on screen.
- Write that `display` as an attribute (or in a `style` with parameters). Text hidden by `visibility`, `opacity`, `@media` or a `style` without parameters stays in the label.
- A `label` around a field also leaves out a title that a `display` or `aria-hidden` attribute hides. If the whole title can be hidden, add an `aria-label` to the field. Without one, the field has no name while the title is hidden.
- Each Archive button names its message. Six buttons called "Archive" are hard to tell apart.
- The symbol inside the button is hidden, because the button already has a name.
- The status text is always on the page and starts empty. [Announce a result](#announce-a-result) explains why.

## Names, images and headings

- Give an image an `alt`. Use `alt=""` for a decorative one. An image with `aria-hidden=true` or inside a box with `aria-hidden=true` needs neither. Nor does an image inside a named control, such as `button aria-label="Add"`, unless it sets its own `role`, `tabindex`, `title` or `aria-hidden` (other than `aria-hidden=true`).
- On Android, a button, a link or a heading that holds other elements is one stop. Its name is the text in it, with each `alt` and `aria-label`. A button or a link inside it is a stop of its own and stays out of the name.
- Name a `dialog` with `aria-label`, or with `aria-labelledby` and the `id` of its heading.
- A `dialog role="alertdialog"` with at most three buttons, one of them a [Cancel that only closes it](interactions.md#dialogs-menus-and-sheets), can take its name from its first text. On the web, that text must be a literal, and every text must come before the buttons. There, the dialog cannot set layout styles such as `gap`, and its texts and buttons cannot set a margin, position or size. In any other case, add `aria-label`.
- `exact check` and the build refuse an image or a dialog that breaks these rules on every platform, and say what to add.
- Use `h1` to `h6`, or `role="heading"` with `aria-level`. VoiceOver on a Mac and on an iPhone can then jump from heading to heading. In a route's `header`, level 1 also makes the title large on iOS. [What a header becomes](navigation.md#what-a-header-becomes) says which scroller makes it shrink.
- Name a control with `aria-label` in an app that ships on Linux or Windows. Both refuse `aria-labelledby`.
- On iOS, macOS and Android, `aria-labelledby` names a control from a `text` with that `id`. Write a literal `id`, or give both attributes the same expression: `` text label id=`t-${id}` `` and `` input aria-labelledby=`t-${id}` ``. Use each `id` once, and write it without spaces: a space separates two ids. When two elements on the page have the same one, these hosts take no name from it, and `exact check` warns at each (`lower-repeated-id`). An `id` whose value only the running app knows is not compared with a literal one: the control keeps the title that it can match, without a warning. Each arm and each `for` row has ids of its own. The web refuses a reference to an `id` with a space that it can read when it builds.
- The `text` can be in another component, but keep it in the same branch or `for` row as the control. If a component call has a `key`, put both inside that component or both outside it.
- These hosts ignore an `id` that they cannot match, without a message. A field then has no name unless it also has an `aria-label` or a `label` around it with a title.
- `aria-description` adds a hint on the web, iOS, macOS and Android. Linux and Windows refuse it.
- `aria-describedby` describes a control with the text of another element on every host. For example, `button "Save" press=save aria-describedby="help"` takes its description from `text "Saves a copy" id="help"`. Write several `id`s with a space between them to join their texts.
- On iOS, macOS and Android, the `text` of a description follows the rules for `aria-labelledby` above, and a description that finds a text wins over `aria-description`. On iOS, a description works on buttons, links, switches, text fields and images. On macOS, it takes the place that a `title` has in VoiceOver. The `title` still shows as the tooltip. On Android, it is the [tooltip text](https://developer.android.com/reference/android/view/accessibility/AccessibilityNodeInfo) of the element for a screen reader, which leaves its name, its state and a field's placeholder as they are. Nothing shows on the screen.
- On Linux, `aria-describedby` works on buttons, links, checkboxes, switches, sliders and text fields, including `textarea`. A `select` and a date, time or file input keep a description of their own, such as the current value.
- Put help that everyone needs in visible text.

### Give a button other names for Voice Control

A person who uses Voice Control says "Tap" and the name of a button. A long name is hard to say, and a symbol has no visible name to read. On iOS and macOS, list the names that a person may say:

```contract
component App:
  state playing = false
  action toggle:
    playing = !playing
  view:
    main:
      button (playing ? "Stop" : "Play Japanese pronunciation") press=toggle -exact-input-labels=(playing ? ["Stop"] : ["Play Japanese pronunciation", "Listen", "Replay"])
```

- Put the best name first. Voice Control shows it when a person asks for the names on the screen, and accepts all of them.
- Include the words on the button, because a person says what they see. A list replaces the name of the button for Voice Control.
- VoiceOver still reads the button's own name.
- Translate each name like any other text of your app. A name can hold any character.
- An empty list gives Voice Control the button's own name again.
- macOS reads the list from version 14.
- The web, Android, Linux and Windows refuse the attribute. Give the button one short `aria-label` there.

### Keep a button's name while its value changes

On iOS, macOS and Android, use `aria-label` for the name of a button and `-exact-accessibility-value` for the current choice. Here the name stays “Edit reading for 生” as the reading changes between せい and なま.

```contract
component App:
  state reading = "せい"
  action edit:
    reading = reading == "せい" ? "なま" : "せい"
  view:
    main:
      button reading press=edit aria-label="Edit reading for 生" -exact-accessibility-value=reading
```

- Use the attribute on a `button` or an element with `role="button"`. Reserve `aria-valuetext` for controls such as sliders and spinbuttons.
- Keep the choice out of the label so VoiceOver and TalkBack get it only once. Set the value to `""` to clear it.
- While a native button shows a `progress` spinner, its description takes the place of the value.
- On iOS and macOS, a navigation bar button exposes only its name. Put the choice into `aria-label` there.
- The web, Linux and Windows refuse `-exact-accessibility-value`. Include the choice in the name on those hosts, as in `` aria-label=`Edit reading for 生, ${reading}` ``.

## Read a title before the label above it

A screen reader follows the order of the elements in the view, not where they are drawn. Write a row in the order it should be read, then use CSS `order` to move an element on screen:

```contract
type Article = { id: string, title: string, source: string }

component App:
  state articles: Article[8] = [
    Article(id="a", title="Tide tables", source="Harbour News"),
    Article(id="b", title="Seed swaps", source="Garden Weekly"),
  ]
  state saved = ""
  action bookmark(id: string):
    saved = id
  view:
    main:
      list listStyle="none" gap=16 padding=16:
        for a in articles key=a.id:
          row role="listitem" gap=8 align-items="center":
            column flex=1:
              text a.title font="-exact-headline"
              text a.source order=-1 font="-exact-caption1"
            button (saved == a.id ? "Saved" : "Bookmark") press=bookmark(a.id)
```

The source is drawn above the title. VoiceOver reads the title, the source and the button as three stops, then moves to the next row.

- `order` takes a whole number and works among the children of one `row`, `column`, flex or grid box. Lower numbers come first, and the default is 0. It cannot move an element out of its row.
- Where two of them overlap, the one with the higher `order` is drawn on top and takes the touch. A `z-index` still decides first.
- On the web and macOS, Tab also follows the order in the view, so moving a button with `order` does not change when Tab reaches it.
- On macOS, give a `popover` an `aria-label`. Without a name, AppKit reads its texts in the order they are drawn.
- Keep the two orders the same unless the reading order makes better sense on its own. A sighted person who uses a screen reader or Tab sees the focus jump where they differ.

## States

A state that a host does not pass on is silent there, even though `exact check` accepts it. Linux and Windows are stricter and refuse most of the ones they cannot use.

| Attribute | Web | iOS | macOS | Android | Linux | Windows |
| --- | --- | --- | --- | --- | --- | --- |
| `disabled` | Yes | Yes | Yes | Yes | Yes | Yes |
| `aria-selected`, `aria-checked`, `aria-pressed` | Yes | As "selected" | Yes | Yes | On the matching role | Selected and checked on matching roles |
| `aria-expanded` | Yes | iOS 18 and later | On a button or tree item | Android 16 and later | Yes | On pressable controls |
| `aria-invalid` | Yes | No | No | Yes | On fields | No (refused outside fields) |
| `aria-busy` | Yes | No | No | No | Yes | No |
| `aria-disabled` | Yes | Yes | No | No | Refused | Refused |
| `aria-current`, `aria-required` | Yes | No | No | No | Refused | Refused |
| `aria-multiselectable` | Yes | No | No | Yes | Yes | Refused |
| `aria-readonly` | Yes | No | No | No | Yes | Refused |
| `aria-posinset`, `aria-setsize` | Yes | No | Position on a tree item only | Yes | In an app that [draws its own window](platforms/linux.md#run-and-build-the-app) | Refused |
| `aria-rowcount`, `aria-colcount`, `aria-rowindex`, `aria-colindex` | Yes | No | Counts and row index | Yes | No | Refused |
| `aria-roledescription` | Yes | No | No | Yes | In an app that [draws its own window](platforms/linux.md#run-and-build-the-app) | Refused |
| `aria-description`, `aria-describedby` | Yes | On [some elements](#names-images-and-headings) | Yes | Yes | `aria-describedby` on [some elements](#names-images-and-headings) | `aria-describedby` |

- Use `disabled`, not `aria-disabled`, to turn a control off. [`aria-disabled` does not stop a press](#aria-disabled-does-not-stop-a-press).
- For a section that opens, change the button's text too, such as "Show options" and "Hide options". Before iOS 18, `aria-expanded` alone says nothing.
- On Linux, use `input type="checkbox" switch` for a switch. A `button role="switch"` says whether it is on only in an app that [draws its own window](platforms/linux.md#run-and-build-the-app), and is silent about it in a GTK window.

See [State-bound attributes on the web](controls.md#state-bound-attributes-on-the-web) for examples of buttons and fields that change with state.

### `aria-disabled` does not stop a press

`disabled` stops the press of a button on every host, and a screen reader says that the button is off. `aria-disabled` does not stop a press. On the web, a screen reader says that the button is unavailable, but a click, a tap, Enter or Space still runs the action. On iOS, VoiceOver gets the unavailable state too. On macOS and Android it does nothing to a button. Linux and Windows refuse it.

On the web, Tab still stops at such a button, so a person can hear why it is unavailable. In a group with arrow keys, such as a `tablist` or a `toolbar`, the keys skip it. Check the state in the action, as `book` does here:

```contract
component App:
  state seats = 0
  state booked = false
  action add:
    seats = seats + 1
  action book:
    if seats > 0:
      booked = true
  view:
    main:
      button "Add a seat" press=add
      button "Book" aria-disabled=(seats == 0) aria-describedby="why" press=book
      text (seats == 0 ? "Add a seat first" : booked ? "Booked" : "Ready to book") id="why"
```

### Describe your own list, tree or grid

A list box, a tree or a grid that you build from other elements needs roles. Write `role="listbox"`, `tree` or `grid` on the outer element, and `option`, `treeitem`, or `row` with `gridcell` on what is in it. A screen reader on the web, Android and Linux then says that a person is in a list and which item is selected.

On iOS, VoiceOver gets a list for `listbox` and `tree`, and a group for `grid` and `treegrid`. Name the container with `aria-label`. Use plain layout rows inside a grid because iOS [refuses an explicit `role="row"`](controls.md#accessible-names-and-roles). An `option`, `treeitem` or `gridcell` has its own stop. VoiceOver reads its name, selection and disabled state. It has no word for these roles. A `button` with `role="option"` keeps its button trait. Activating the item runs its `press`.

On macOS, AppKit takes the known dimensions of a grid or table from `aria-rowcount` and `aria-colcount`, and each row’s index from `aria-rowindex`. Nest a `treeitem` under its parent item to give it a deeper disclosure level. Use `aria-expanded` on the parent and `aria-posinset` on each item. Omit `aria-expanded` on leaves. AppKit has no position or set size for an `option`. An app with a `collection`, or with `worlds` or `surfaces` in `app.json`, cannot use tree roles or grid and table numbers on macOS.

On the web, a `list virtualized=true` with no role numbers its rows for you. So does one with a fixed `listbox`, `menu`, `tree`, `tablist`, `radiogroup`, `feed`, `grid` or `treegrid` role. For these roles, put the matching role, such as `option`, `article` or `row`, on the root of each row. See the [virtualized listbox example](../../@main/web/ELEMENTS-AND-STYLES.md#text-dates-images-and-lists).

Write the positions yourself when the app has loaded only part of the set, in a virtualized list of sections with a `listStyle`, or when you build a partial list from other elements. Give each item its position in the full set. This list box shows the third of 200 options.

```text
column role="listbox" aria-label="Fruits" aria-multiselectable=true aria-readonly=false:
  row role="option" aria-selected=true aria-posinset=3 aria-setsize=200:
    text "Apple"
```

Use `aria-rowcount` and `aria-colcount` for a grid's dimensions and `aria-rowindex` and `aria-colindex` for the row and column. Positions and indices start at 1. A size or count can be 0. Use `-1` for an unknown total. Use `none` to omit a value. A Boolean `false` stays in the HTML.

These attributes describe the widget. Your component still handles selection, editing and keys. Use `readonly` to prevent edits to text, number, date and time inputs and to `textarea`. On a checkbox, switch, range or `select`, `aria-readonly` describes the state. Your app still controls changes. To describe a custom role in the reader's language, write a nonempty string such as `role="region" aria-label="Photos" aria-roledescription="carousel"`.

On Android, TalkBack says the place of an item, such as "3 of 60". TalkBack 16 says "3 of over a hundred" for the option above, as for every size over 100.

- An item without `aria-posinset` has the number of its row in a virtualized list, or else its place among the mounted items. The same holds for the rows and cells of a grid or a table, so a `table` needs no numbers of its own.
- Each cell and each tree item is read by itself, with the text in it as its name. A button in it is a stop of its own.
- TalkBack counts all the items of a tree in one sequence. It does not use `aria-posinset` and `aria-setsize` there, because they count within one level.
- Android has no way to say that an element is read-only, so `aria-readonly` is silent.

On Linux, an `option` or a `treeitem` without a position also has the number of its row in a virtualized list. In a GTK window, the screen reader gets `aria-multiselectable` and `aria-readonly`. GTK 4.20 and earlier do not pass on the position, the size and the role description. [A window that the app draws itself](platforms/linux.md#run-and-build-the-app) on Wayland passes on all three, and the size only when all the items in one element have the same one.

Windows refuses the nine attributes. `exact check` warns about each one that a host never passes on: all nine on iOS, the unsupported states and numbers in the table above on macOS, `aria-readonly` on Android, and the row and column numbers on Linux. Put what people need to know there in the `aria-label` of the item, such as "Apple, 3 of 200".

## Announce a result

Contract has no announce command. A screen reader speaks when the text of a live region changes. Write both the role and `aria-live`, because the hosts look for different ones:

| On a `text` | Web | iOS | Android | Linux | macOS |
| --- | --- | --- | --- | --- | --- |
| `role="status"` alone | Browser decides | Speaks | Speaks | Silent | Speaks |
| `aria-live="polite"` alone | Browser decides | Silent | Speaks | Speaks | Speaks |
| Both | Browser decides | Speaks | Speaks | Speaks | Speaks |

When an unfinished polite text changes several times in quick succession, iOS and Android announce about three changes a second. The last text is announced if it is still visible and differs from the one announced before it. A finished sentence is announced at once: a text that ends with the sentence mark of any script, such as `.`, `。` or `؟`, or with a line break.

On iOS, `role="log"` with an `aria-label` names a group of messages, and VoiceOver reads each message on its own. It does not announce a new one.

Show the result on screen as well. For an error, use `role="alert" aria-live="assertive"`, which interrupts what the screen reader is saying:

```contract
component App:
  state email = ""
  state problem = ""
  action typeEmail(v: string):
    email = v
  action join:
    let valid = email.includes("@")
    problem = valid ? "" : "Enter an email address with an @ sign."
    if !valid:
      focus("email")
  view:
    main:
      column padding=16 gap=12:
        h1 "Join the garden club"
        text "Email"
        input id="email" type="email" value=email input=typeEmail aria-label="Email" aria-invalid=(problem != "") testId="email"
        text problem role="alert" aria-live="assertive" height=(problem == "" ? "0px" : "auto") testId="problem"
        button "Join" press=join testId="join"
```

- **Give an empty region no height.** In a native app an empty `text` is still one line high. The `height` above takes that line away, and the region still speaks when its text changes. Padding, a background and the `gap` of the column around the region stay, so leave them out or make them depend on the text too.
- **Keep the region on the page and change its text.** On Linux and macOS, a region that an `if` adds is silent until its text changes, except that macOS speaks a new alert at once. iOS is the opposite: it also speaks a region that already has text when the screen opens.
- **Put `role="status"` on the `text` that changes.** On iOS an ordinary status reads only its own text. An alert or a [banner](interactions.md#popovers) can group several texts.
- **End each message with a full stop,** or your language's own mark. iOS and Android hold back quick changes until a sentence ends or the text rests for about a third of a second.
- **`aria-live="off"`** silences a region on iOS, Android, Linux and macOS.
- **In a region with only `aria-live`,** such as a chat history, Linux and macOS speak just the texts that are new or changed. Android reads the whole region.
- **On Android, a region inside another region** is spoken by itself and left out of the outer one.

### Announce what other people change

A [`live`](contract.md#keep-a-resource-up-to-date) resource brings other people's changes, and a task with `change` runs when its key changes. Give each resource a task, a state for what was heard and a region of its own:

```contract
type Note = { id: string, text: string }
type Handover = { id: string, by: string }
api ward:
  url "https://ward.example"
  source getNotes() -> Note[50]:
    get "/notes"
    live
  source getHandovers() -> Handover[50]:
    get "/handovers"
    live

component App:
  state noteHeard = ""
  state handoverHeard = ""
  state noteNews = ""
  state handoverNews = ""
  resource notes = ward.getNotes()
  resource handovers = ward.getHandovers()
  derive note = notes.at(-1)?.id ?? ""
  derive handover = handovers.at(-1)?.id ?? ""
  task noteArrived when note != "" key=note:
    change(tellNote)
  task handoverArrived when handover != "" key=handover:
    change(tellHandover)
  action tellNote:
    if noteHeard != "":
      noteNews = `New note: ${notes.at(-1)?.text ?? ""}.`
    noteHeard = note
  action tellHandover:
    if handoverHeard != "":
      handoverNews = `${handovers.at(-1)?.by ?? ""} signed the handover.`
    handoverHeard = handover
  view:
    column gap=8:
      text noteNews role="status" aria-live="polite" height=(noteNews == "" ? "0px" : "auto") testId="note-news"
      text handoverNews role="status" aria-live="polite" height=(handoverNews == "" ? "0px" : "auto") testId="handover-news"
      if failed(notes) || failed(handovers):
        text "Not up to date." role="status"
      for n in notes key=n.id:
        text n.text
```

One change on the server can alter both lists, such as a nurse who signs a handover and leaves a note with it. The two answers still arrive separately, in either order, and `noteArrived` can run before the new handover is there. If both tasks wrote one `heard` state, the first answer would mark the other as heard, and nobody would be told of it. The app would fail only now and then, because the order varies.

The first answer after launch sets the state without a message, because it holds what was there before.

## Focus

`focus("id")` moves keyboard focus. On iOS and Android it reaches a text field, and these elements when they have `tabindex` and `keydown` or `keyup`:

- a `canvas` (on iOS, only one that the app's Rust data crate, `data/Cargo.toml`, draws)
- a box (on iOS, only one without `press` or `role="separator"`)

On both hosts, it cannot send VoiceOver or TalkBack to a heading or a button. To choose where VoiceOver starts in a new window, see [below](#suggest-where-voiceover-starts-in-a-new-window).

The hosts move the screen reader themselves when a screen changes:

- **iOS:** opening a sheet moves VoiceOver into it. Closing it returns to the element that opened it, and scrolls that row back into view if needed. A banner leaves VoiceOver where it is. You can reach its controls after those of the page or dialog it covers. Put `role="status"` or `role="alert"` on the banner to announce its text once each time it opens. When you go back to a screen, VoiceOver returns to the element it was on there.
- **Android:** TalkBack goes to the first item of a new sheet. Each screen remembers where TalkBack was and returns there when you come back.
- **Linux:** closing a dialog returns focus to the control that opened it.
- **Web:** the browser handles dialogs and popovers.

`tabindex` works on the web and macOS. On iOS and Android, together with a `keydown` or `keyup` handler, it lets the canvases and boxes listed above take the focus. On iOS it can also make a separator adjustable. A [spinbutton](#build-a-stepper) needs it on iOS, macOS and Android. On other elements, Android accepts it without effect. Linux refuses it.

On Windows, `tabindex` lets an element take focus from a click, `focus("id")` or a screen reader. Tab visits positive values first, from lowest to highest. It then visits elements with `tabindex=0` and controls without `tabindex` together in page order. Tab skips negative values. Give a `scroll` or a list `tabindex=0` to scroll it with the arrow keys while it has focus.

`exact check windows` refuses `tabindex` on a hint opened by `interestfor` or anything inside it. It also refuses it on a box, text or picture inside a button, link or element with `press`. An `option` cannot take it either: put it on the `select` or `input`. A `text` inside another `text` needs a `press` or a nonempty `href` to take focus.

`inert` turns off a part of the page:

- On the web, iOS, macOS and Android, it hides that part from input and from the screen reader.
- On Linux and Windows, it blocks input and reports the controls in that part as disabled. They stay in the accessibility tree.

A modal `dialog` without a `popover` attribute still works inside an inert part, so an action in the dialog can lock the page behind it. An `inert` on the dialog itself, or on a part of it, still applies.

On the web, iOS, macOS and Android, whether a `dialog` with a `popover` attribute works there depends on how you open it. For example, `dialog id="review" popover="manual"` works inside an inert part when `showModal("review")` or a button with `commandfor="review" command="show-modal"` opens it. Opened as a popover, it is inert with the page around it. On iOS, macOS and Android, it does not open as a popover while that part is inert.

`exact check ios` refuses a `dialog` with a `popover` attribute if nothing opens it as a popover. Add an opener, such as a button with `popovertarget="review"`, or leave out `popover` if the dialog is only ever modal.

On macOS, buttons, links and form controls without text, such as a checkbox or a select, follow the system Keyboard Navigation setting. Set `host.macos.keyboardNavigation` to `true` in `app.json` to include them even when that setting is off. Tab and Shift-Tab then leave a text area. Set `tabindex=0` on one button or link to make it a stop without either setting. An explicit `tabindex=-1` still skips a control.

A link inside a paragraph is a stop too, and the focus ring follows the link's words. Tab skips a link that is completely hidden behind an ellipsis, but still stops at one that is only partly cut off.

On Android, Tab reaches text fields, buttons, links and other controls, and each `canvas` or `view` that takes keys, in reading order. It passes by a link inside a paragraph.

On the web, a box or text with `press` and the role `button`, `link`, `checkbox` or `switch` gets `tabindex=0` unless you write your own. Exact moves the focus in [toolbars and grids](controls.md#toolbars-and-grids), `tablist`, `radiogroup` and `menu`. For another [composite widget](controls.md#press-a-widget-on-the-web), give the group one Tab stop. Move `tabindex=0` with the active member, or keep focus on the group and set `aria-activedescendant` to that member’s ID. In the second case, handle activation on the group because the member never gets keyboard focus.

A mark such as `text "▸" aria-hidden=true press=open` can give a pointer user a shortcut. You can also write `aria-hidden="true"`. A screen reader skips the mark. Make the same action available on a named control, for example through the tree item’s keys.

### Suggest where VoiceOver starts in a new window

VoiceOver starts at the first item of a new window, often a toolbar button. On iOS and macOS, you can suggest another place. Mark the element that matters most with `-exact-accessibility-default-focus=true`. This window suggests the question to VoiceOver while the answer field takes keyboard focus:

```contract
component App:
  state answer = ""
  action clear:
    answer = ""
  view:
    main:
      button "Clear" press=clear
      h1 "What is the capital of Peru?" -exact-accessibility-default-focus=true
      input bind=answer autofocus=true aria-label="Answer"
```

- Each window makes one suggestion, from the first scene it shows once it is active. Changing the question, replacing it or returning to the window suggests nothing new, so the reader keeps their place.
- Keep the marked element in that first scene. One that appears later, for example after its data loads, is not suggested. Mark a heading that is always there instead.
- A mark on a container suggests its first item. With several marked elements, the first visible one is used.
- The web, Android, Linux and Windows refuse the attribute. `exact check` names the line to change.

### Know when VoiceOver is in a group

On iOS, use `accessibilityfocuschange` to keep a row of page controls visible while VoiceOver is on one of its buttons. The event covers controls in the page. In a rasterized list, focus on an item reports its row. Put the listener on the row. Buttons in the system navigation bar and toolbar are outside its scope.

```contract
component App:
  state page = 1
  state reading = false
  state held = false
  action hold(within: bool):
    held = within
  action turn(by: number):
    page = page + by
    reading = true
  action show:
    reading = false
  view:
    main:
      if held || !reading:
        row role="group" aria-label="Pages" accessibilityfocuschange=hold:
          button "Previous" press=turn(-1)
          button "Next" press=turn(1)
      else:
        button "Show controls" press=show
      text `Page ${page}`
```

- The action gets `true` when the accessibility cursor enters the element or one of its descendants. It gets `false` when the cursor leaves the group or both VoiceOver and Switch Control are off. Moving from Previous to Next sends nothing.
- A single button can listen too. When groups nest, each gets a call only when the cursor crosses its boundary.
- Keyboard focus and text selection stay where they are. To follow keyboard focus, use `focusin` and `focusout`.
- A listener that leaves the page hears nothing more. If you remove it while VoiceOver may be in it, set your own state back in that action.
- The web, macOS, Android, Linux and Windows refuse the event. Keep the controls on screen there.

### Let VoiceOver move between some rows of a list

On iOS, `-exact-rotor` adds a named entry to VoiceOver's rotor that moves between the rows you choose. Here a person can go from one missed answer to the next:

```contract
component App:
  state rows: string[4] = ["A", "B", "C", "D"]
  state missedIds: string[4] = ["A", "C"]
  state picked = ""
  action choose(id: string):
    picked = id
  view:
    column:
      list id="answers" height=240 -exact-rotor=Rotor(name="Missed answers", keys=missedIds):
        for row in rows key=row:
          button row press=choose(row) height=44
      text picked
```

- `name` is a nonempty string literal. `keys` is a list of strings that match the `key` of each row, so the row keys must be strings too.
- The rotor follows the order of the rows in the list, not the order of `keys`. When no row matches, VoiceOver does not offer the entry.
- Moving to a row does not press it. In a row with several controls, VoiceOver goes to the first one.
- Put one keyed `for` in the list and one element, such as a `button` or `column`, in each row. The compiler refuses a header beside the loop, a section, and a component or an `if` as the row. It also refuses `virtualized=true`, so leave that out.
- The web, macOS, Android, Linux and Windows refuse the attribute. There, add a button that toggles a state such as `onlyMissed`, and show the chosen rows with `for row in rows.filter(r => !onlyMissed || missedIds.includes(r)) key=row:`.

## Actions beyond a press

On iOS, let VoiceOver's two-finger double tap play or stop audio while
focus stays on the text. Give the playback button `magic-tap`. To let the
two-finger scrub cancel a selection, show a button with `escape` only
while selecting. The same `escape` button handles Cancel on macOS.

```contract
component App:
  state playing = false
  state selecting = true
  action togglePlayback:
    playing = !playing
  action cancelSelection:
    selecting = false
  view:
    column:
      text "Pronunciation"
      button (playing ? "Stop" : "Play") press=togglePlayback -exact-accessibility-action="magic-tap"
      if selecting:
        button "Cancel" press=cancelSelection -exact-accessibility-action="escape"
```

Only a single visible, enabled button in the front screen or dialog can
handle each action. If no button qualifies or two compete, the system
keeps handling the gesture. A confirmation gets the first scrub. Once
it closes, the next scrub cancels selection and the one after can go Back.
For a macOS build, omit the `magic-tap` attribute.

- **Reorder.** A row that can be dragged by a handle also gets "Move up" and "Move down" on iOS, macOS and Android. iOS and Android add "Move to" for each other list that takes the row. The host announces the move.
- **Swipe to delete.** Give the row or [card](interactions.md#let-people-swipe-a-card-to-delete-it) a visible delete button too. The web, Linux and Windows refuse `delete` on either.
- **Sliders.** VoiceOver on iOS and macOS and TalkBack on Android adjust an `input type="range"`. TalkBack moves it by one step, or by a twentieth of its range with `step="any"`. All of them read `aria-valuetext` if you give one, and the number otherwise.

### Offer a button's press on another element

A screen reader's user can act on an item without first finding its button. Give the item `aria-actions` with the `id` of the button, or several ids separated by spaces:

```contract
component App:
  state playing = false
  action play:
    playing = !playing
  view:
    column:
      text "Example sentence" aria-actions="listen" testId="sentence"
      button "Listen" id="listen" press=play
      text (playing ? "Playing" : "Paused") testId="status"
```

With VoiceOver on "Example sentence", "Listen" is in the Actions rotor on iOS and in the actions menu (VO-Command-Space) on macOS. With TalkBack it is under Actions in the TalkBack menu. It presses the button and leaves the screen reader on the sentence.

- The action has the button's name. It goes away while the button is disabled or not shown.
- Each id is a literal `id` of a `button` with `press` in the same component. In a list, put both in the same row.
- Use the attribute on a `text`, a `button`, a `link`, a box with `role="group" a11y-merge=true` or an element with a widget role. Put the named button beside a merged box, not inside it: on iOS and Android, a box that holds a visible button is not a single stop. Keep the button visible for everyone else.
- A test runs the action by its name, as in the example below. `exact press "sentence" --action "Listen"` does it in an app that you opened with `exact open`, `exact press web` in the browser, and `exact press ios` in the iOS simulator.
- Browsers are still adding support, so a web reader may have only the button. Linux and Windows refuse the attribute, and `exact check` names the line to change.

```contract-test
test "Listen from the sentence":
  tap "sentence" action "Listen"
  expect text "status" == "Playing"
```

### Choose where VoiceOver's touch starts

On iOS, a person can double-tap and hold with VoiceOver, then drag. The app gets an ordinary touch that starts in the middle of the element. In a recording's waveform, that would move the playhead to the middle. Let the touch start at the playhead instead. `press` gets the point where the finger lifts:

```contract
component App:
  state progress = 80
  state width = 0
  action sized(w: number, h: number):
    width = w
  action seek(e: MouseEvent):
    if e.detail > 0 && width > 0:
      progress = max(0, min(100, e.offsetX * 100 / width))
  view:
    main:
      button aria-label="Recording" height=80 resize=sized press=seek -exact-accessibility-activation-point=`${progress}% 50%`:
        box width=`${progress}%` height="100%" background-color="AccentColor"
```

- The value is a point in the element, written as in `transform-origin`: a distance from the left edge, then one from the top edge. Use percentages, lengths in `px`, or words such as `right top`. The left edge is the left one in a right-to-left layout too.
- Give a box a `role` and a name, so that VoiceOver can reach it. A `text` or a control needs neither.
- The point follows the element as the page scrolls or the element changes its size.
- A double tap without holding still runs `press`, without a pointer. `e.detail` is 0 then, so the playhead stays where it is.
- iOS uses the point from version 17. Before that, and for a computed text that is no point, the touch starts in the middle.
- Every other host refuses the attribute.

### Keep details behind a short name

A row in a vocabulary list should say "猫, Cat" and move on. When you last saw the word is worth hearing only when you ask. Write such facts as a `dl` and name it with `aria-details`:

```contract
type Word = { id: string, word: string, meaning: string, seen: number }

component App:
  state words: Word[2] = [
    Word(id="cat", word="猫", meaning="Cat", seen=12),
    Word(id="dog", word="犬", meaning="Dog", seen=0),
  ]
  view:
    list listStyle="none" gap=8:
      for w in words key=w.id:
        column role="group" a11y-merge=true aria-details="history":
          text w.word
          text w.meaning
          if w.seen > 0:
            dl id="history" margin=0 font-size=13:
              dt:
                text "Seen"
              dd margin=0:
                text `${w.seen} times`
```

VoiceOver on iOS and macOS says "猫, Cat" and that there is more content. The person then hears "Seen, 12 times" from VoiceOver's More Content. "犬, Dog" has no more to hear.

- With `a11y-merge=true` the row is one stop. The list inside it stays out of the name, and VoiceOver on iOS and macOS does not stop at it. On the web and Linux a reader finds the list right after the name.
- You can also use `aria-details` on a `text`, a `button`, a `link` or an element with a widget role, and put the `dl` anywhere in the same component. In a `for`, put both in the same row. VoiceOver then reads the list in its own place too.
- Each `dt` with the `dd` that follow it is one detail. The list has to be visible. With `display="none"`, or without the list, there is nothing to hear.
- Put help that everyone needs in visible text. A short hint about what a control does is `aria-description`.
- Add `aria-actions` to the same element for what the person can do there. Actions and details have separate places in VoiceOver.
- On Linux the element has the accessibility relation "details" to each list. What a person hears of it depends on the screen reader.
- Few browsers announce `aria-details`. On the web, set `"web_mounted_references": true` in `app.json` if the list is not always there. Android and Windows refuse the attribute, and `exact check` names the line to change.

### Name the language of a word

A voice for one language reads the words of another badly. Write [`lang`](contract-grammar.md#the-language-of-a-text) on the words:

```contract
component App:
  view:
    column gap=12:
      text lang="en":
        text "Read "
        text "東京" lang="ja"
        text " aloud."
      button "東京" lang="ja"
```

- The sentence stays one stop. VoiceOver on iOS and macOS gets it whole, with `ja` on 東京 and `en` on the words around it, and changes its voice at each. The device needs a voice for the language.
- The same holds for the name of a button, a link, a box with `a11y-merge=true` or an element with `aria-label`. When only `lang` changes, the next reading has the new language.
- Words without a `lang` around them, or with `lang=""`, have the voice that the person chose. On macOS so does a heading.
- On the web, `lang` is the HTML attribute, which browsers give to screen readers. On Linux and Windows it chooses the shapes of drawn characters and leaves the voice as it is.
- On Android, TalkBack gets each word with its language in the same way, also in an `aria-label` and in the name of a text field. A description has the language of the control. An announcement of a live region can leave the language out.

### Spell a word or read its punctuation

`speak-as` is the CSS property of that name, written on a `text` or on a `text` inside one:

```contract
component App:
  view:
    column gap=12:
      text "cat"
      text "cat" speak-as="spell-out"
      text:
        text "Let’s eat, "
        text "Grandma!" speak-as="literal-punctuation"
```

- VoiceOver on iOS and macOS reads the second line as c, a, t and says the exclamation mark in the third. The words on the screen, in copied text and in the name of the element stay the same.
- `speak-as="normal"` reads a part as usual inside a `text` that is not. The value can change with state, such as `speak-as=(spelled ? "spell-out" : "normal")`.
- The name of a button, a link or a box with `a11y-merge=true` keeps the way its texts are read.
- The web writes the CSS property. Safari knows it and Chrome does not. Android, Linux and Windows refuse the attribute.

### Build a stepper

A count between two buttons is three stops for a screen reader. Give the count `role="spinbutton"` to make it a control of its own that has a name, a value and arrow keys:

```contract
component App:
  state boxes = 2
  action add:
    boxes = min(9, boxes + 1)
  action take:
    boxes = max(0, boxes - 1)
  action adjust(key: string):
    if key == "ArrowUp":
      boxes = min(9, boxes + 1)
    elif key == "ArrowDown":
      boxes = max(0, boxes - 1)
  action reset:
    boxes = 2
  view:
    row gap=12 padding=16 align-items="center":
      button "−" id="take" press=take disabled=(boxes == 0) aria-label="Remove a box"
      column role="spinbutton" tabindex=0 keydown=adjust aria-label="Boxes" aria-valuenow=boxes aria-valuemin=0 aria-valuemax=9 aria-valuetext=(boxes == 1 ? "1 box" : `${boxes} boxes`) aria-actions="take add reset" testId="boxes":
        text `${boxes}`
      button "+" id="add" press=add disabled=(boxes == 9) aria-label="Add a box"
      button "Reset" id="reset" press=reset
```

This app passes `exact check` on the web, iOS, macOS and Android.

- VoiceOver and TalkBack read "Boxes, 2 boxes". Swiping up or down on iOS and Android, and increasing or decreasing the value on macOS, sends `ArrowUp` or `ArrowDown` to the `keydown` action. A keyboard sends the same keys once the count has focus. On Android, a tap on the count gives it the focus.
- iOS, macOS and Android need `tabindex` and `keydown` on the element, and no `press`. iOS and macOS refuse any other spinbutton. Without `aria-valuetext`, all three read `aria-valuenow`.
- With both `aria-valuemin` and `aria-valuemax`, TalkBack sends no key past either end. Leave one of them out if your value starts again at the other end.
- VoiceOver and TalkBack do not enter a spinbutton. Put its buttons beside it, not inside.
- For a slider, use `input type="range"`. iOS and macOS refuse `role="slider"` on an element of your own.

## Adapt to the reader's settings

`exactViewport()` reports what the device says about the reader's preferences. A host that does not measure a setting returns a fixed value, and [Viewport fields](../../@main/modules/BUILTINS.md#viewport-fields) lists which host measures what.

```contract
type Reader = {
  screenReader: string,
  accessibilityTextSize: bool,
  prefersContrast: string,
}

component App:
  resource reader = exactViewport() as shape Reader
  view:
    main:
      column padding=16 gap=8 flex-direction=(reader.accessibilityTextSize ? "column" : "row"):
        text "Departures" font="-exact-headline"
        text "09:12 to San Jose" font="-exact-body"
        if reader.prefersContrast == "more":
          text "On time" color="CanvasText"
        else:
          text "On time" color="GrayText"
        if reader.screenReader == "on":
          text "The next stop is Central Station."
```

- `accessibilityTextSize` is `true` on iOS once the reader picks one of the large accessibility sizes. Use it to stack a row that no longer fits.
- `screenReader` is `"on"` or `"off"` on iOS and macOS and `"unknown"` everywhere else. Treat `"unknown"` as "maybe".
- [Respect reduced motion](motion.md#respect-reduced-motion) covers `prefersReducedMotion`.
- `prefersContrast` and `prefersReducedTransparency` follow Increase Contrast and Reduce Transparency on iOS and macOS, and the browser's media features on the web.
- `differentiateWithoutColor` and `showBorders` follow the settings of those names on iOS and macOS. They are `false` everywhere else, so an app for other hosts should not depend on colour alone there. Show Borders needs iOS 26.1 or macOS 26.1.

Each preference is a setting of its own. This line gets a dash pattern from Differentiate Without Color only, and the button gets an edge from Show Borders only:

```contract
type Media = {
  differentiateWithoutColor: bool,
  showBorders: bool,
}

component App:
  resource media = exactViewport() as shape Media
  state answers = 0
  action answer:
    answers = answers + 1
  view:
    column padding=16 gap=12:
      svg viewBox="0 0 100 40" width=200 height=80:
        if media.differentiateWithoutColor:
          path d="M 0 30 L 40 12 L 100 22" fill="none" stroke="#b42318" stroke-width=2 stroke-dasharray="6 4"
        else:
          path d="M 0 30 L 40 12 L 100 22" fill="none" stroke="#b42318" stroke-width=2
      button "Answer" press=answer padding=12 border-radius=8 border="1px solid CanvasText" border-width=(media.showBorders ? 1 : 0)
```

On macOS, the cards of a list with `listStyle="inset-grouped"` or `"grouped"` get an outline by themselves while Show Borders is on. No row moves, and a section with a transparent background gets none.

**Text size.** Text set in `rem` or in a named font, such as `font="-exact-body"`, follows the reader's text size on iOS, Android and the web. A plain number does not. macOS and Linux keep one size. [Font sizes](styles.md#font-sizes) says how large `1rem` is on each host.

**Touch targets.** Give a small button padding. `-exact-hit-slop=12` enlarges the target without moving anything on the web, iOS, Android and macOS, also on a native button with a `buttonStyle`. Where two targets overlap, the later element in the page takes the tap. iOS and Android take only a fixed length, such as `12` or `12px`, and Linux refuses the style. An `input` refuses it too. Put the `input` and its title in a [`label`](controls.md#accessible-names-and-roles), which hands it a tap anywhere inside. iOS passes no tap to a `range`, and Android passes one to a checkbox or a switch only. On iOS a switch also takes the taps just above and below it, in an area 44 points high. A button or another control beside the switch keeps its own taps, but a row that holds the switch gives way. On Android a switch or a checkbox takes the taps in the 48 dp square around its middle. Nothing warns about a small target or low contrast between text and its background.

### Limit the text size of a compact row

On iPhone and iPad, `-exact-max-text-size` lets a group grow with the reader’s text size up to a limit. In this player the time, speed button and caption stop at XXXL. The chapter title keeps growing.

```contract
component App:
  state rate = "1x"
  action faster:
    rate = rate == "1x" ? "1.5x" : "1x"
  view:
    column padding=16 gap=16:
      text "Chapter 4: The harbour" font="-exact-body" testId="title"
      row gap=12 align-items="center" -exact-max-text-size="xxx-large" testId="player":
        text "12:04" font="-exact-footnote"
        button rate appearance="auto" -exact-control-size="small" press=faster aria-label=`Speed ${rate}`
        text "The harbour" font="-exact-caption1"
```

- First try stacking the controls when `accessibilityTextSize` is true. Use a limit only when people can read the same words and use the same controls at full size elsewhere, as in the expanded player. Never limit body text or forms.
- The value is `none`, `x-small`, `small`, `medium`, `large`, `x-large`, `xx-large`, `xxx-large` or `accessibility-1` to `accessibility-5`. `large` is the size of a new iPhone, and `xxx-large` is the largest one outside the accessibility sizes. A state can supply the value. Setting it to `none` removes the local limit immediately.
- Named fonts, `rem` lengths and the line heights that depend on them use the group’s text size. So do symbols sized with a font and the titles of native buttons. A size in points stays fixed.
- An element inside can only lower the limit. `accessibility-3` or `none` inside a group at `xxx-large` changes nothing.
- `accessibilityTextSize` still reports the size that the reader chose.
- `exact check macos` warns that Exact ignores the limit because it uses a fixed body size on macOS. `exact check` refuses the property for the web, Android, Linux and Windows.

## Windows and the terminal

Packaged Windows apps expose text, headings, fields and controls through UI Automation. `exact check windows` refuses `aria-live`, and Narrator qualification is still open.

A terminal app is characters on a grid. A screen reader reads what the terminal shows, with no names or roles from your app.

## Test it

Save this test in `app.test.contract` beside the inbox example. Run `exact test` to check the button's name and the text of the live region.

```contract-test
test "archiving a message says so":
  expect name "archive-m1" == "Archive Picnic on Sunday"
  tap "archive-m1"
  expect text "note" == "Archived the message from Garden club."
```

- `exact verify` opens every screen it can reach and reports a control with no role or no name.
- `contract previews app.contract --verify --json` prints the role, label and position of each element in your [previews](testing.md#preview-a-component), with merged labels joined.
- No test step reads a state such as `aria-checked`. Check the state behind it with `expect state`.

These checks do not run a screen reader. Before you ship, move through the app with the real one: VoiceOver and Accessibility Inspector on Apple platforms, TalkBack and Accessibility Scanner on Android, Orca on Linux, and the accessibility panel in your browser's developer tools.

VoiceOver also runs in the iOS Simulator (seen with iOS 27.3). With your app open there, turn it on:

```sh
xcrun simctl spawn booted defaults write com.apple.Accessibility VoiceOverTouchEnabled -bool true
xcrun simctl spawn booted defaults write com.apple.Accessibility VoiceOverTouchUserHasReadNoHomeButtonGestureDescription -bool true
xcrun simctl spawn booted launchctl kickstart -p user/foreground/com.apple.VoiceOverTouch
```

The second line skips an introduction to its gestures, which would cover your app. A black frame shows where VoiceOver is. Move it with a UI test in Xcode: a fast drag to the right goes to the next element and one to the left to the previous one. `doubleTap()` on a link opens it. To turn VoiceOver off, run the first line with `false`.
