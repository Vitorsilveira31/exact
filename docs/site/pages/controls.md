# Controls on each host

Write a control in Contract with its HTML name, such as `button`, `select` or `input type="range"`. Add an ARIA role where needed, such as `role="tablist"`. A host can accept a control before it can draw it. The table shows both results for the six hosts that `exact check <host>` supports. [Web elements and styles](../../@main/web/ELEMENTS-AND-STYLES.md) covers the HTML and CSS that the web host writes for each element.

## Which control each host draws

| Control | Web | iOS | macOS | Android | Linux | Windows |
| --- | --- | --- | --- | --- | --- | --- |
| Button (`button`) | Yes | Yes | Yes | Yes | Yes | Yes |
| Text field (`input`) | Yes | Yes | Yes | Yes | Yes | Yes |
| Text area (`textarea`) | Yes | Yes | Yes | Yes | Yes | Refused |
| Switch (`input type="checkbox" switch`) | Yes | Yes | Yes | Yes | Yes | Yes |
| Checkbox (`input type="checkbox"`) | Yes | Refused | Yes | Yes | Yes | Yes |
| Radio button (`input type="radio"`) | Refused | Refused | Refused | Refused | Refused | Refused |
| Picker (`select`) | Yes | Yes | Yes | Yes | Yes | Yes |
| Slider (`input type="range"`) | Yes | Yes | Yes | Yes | Yes | Yes |
| Stepper (`input type="range" appearance="-exact-stepper"`) | Refused | Yes | Yes | Refused | Refused | Refused |
| Date (`input type="date"`) | Yes | Yes | Yes | Yes | Yes | Refused |
| Time (`input type="time"`) | Yes | Yes | Yes | Refused | Yes | Refused |
| Date and time (`input type="datetime-local"`) | Yes | Yes | Yes | Refused | Refused | Refused |
| Colour (`input type="color"`) | Yes | Not yet | Refused | Refused | Not yet | Refused |
| File (`input type="file"`) | Refused | Yes | Yes | Refused | Yes | Refused |
| Progress bar (`progress value=…`) | Yes | Yes | Yes | Yes | Yes | Yes |
| Spinner (`progress`) | Yes | Yes | Yes | Yes | Yes | Yes |

"Refused" means `exact check` refuses the control, and "Not yet" means `exact check` accepts it without drawing a native widget yet. Each host draws these controls where the table says "Yes":

- **Web:** `<button>`, `<input>`, `<textarea>`, `<input role="switch">`, `<select>`, and `<progress>`.
- **iOS:** `UIButton`, `UITextField`, `UITextView`, `UISwitch`, `UIButton` with `UIMenu` (picker), `UISlider`, `UIStepper`, `UIDatePicker`, `UIDocumentPickerViewController`, `UIProgressView`, and `UIActivityIndicatorView`.
- **macOS:** `NSButtonCell`, `NSTextField`, `NSTextView`, `NSSwitch`, `NSButton` checkbox, `NSPopUpButton`, `NSSlider`, `NSStepper`, `NSDatePicker` (date, time or both), `NSOpenPanel` behind an `NSButton` (file), a drawn bar (progress), and `NSProgressIndicator` (spinner).
- **Android:** `EditText` for text fields and text areas, a `PopupMenu` for a picker, a `DatePickerDialog` for a date, and a canvas for buttons, switches, checkboxes, sliders, progress bars and spinners. [What Android shows](platforms/android.md#what-android-shows) covers the controls marked "Not yet".
- **Linux:** `GtkButton`, `GtkEntry`, `GtkTextView`, `GtkSwitch`, `GtkCheckButton`, `GtkDropDown`, `GtkScale`, `GtkProgressBar`, and `GtkSpinner`. A date or time button opens an editable field with a calendar or hour and minute lists. A file button opens a `GtkFileDialog`.
- **Windows:** drawn by Exact, with a system menu for a `select` and a native text editor over the focused field. A spinner is a still ring.

## Buttons

A `button` uses the host's default appearance. Styles such as `width`, `margin`, `opacity` or `flex-grow` keep that appearance. A `background-color`, a border or a corner radius turns it into a plain box that draws your styles. `appearance="none"` asks for the plain box even without those styles. `appearance="auto"` asks for the default appearance, and `exact check` refuses it with a background (`lower-button-style-attr`).

A plain box lays out its children as a CSS block does, on every host. Its text is centered on a line of its own, so an `svg` or `image` before it stands above it, at the left edge on the native hosts. To put an icon beside a label, make the button a flex container:

```contract
component App:
  state sent = false
  action send:
    sent = true
  view:
    button appearance="none" display="flex" align-items="center" justify-content="center" gap=8 press=send:
      svg width=20 height=20 viewBox="0 0 20 20" aria-hidden=true:
        circle cx=10 cy=10 r=8
      text (sent ? "Sent" : "Send times")
```

Add `flex-direction="column"` to center the icon over the label. Without `display="flex"`, `flex-direction`, `gap` and `align-items` do nothing, and `exact check` says so (`lower-flex-on-block`). It also warns about an icon and a label with no layout at all (`lower-button-stacks`).

A plain box fades to 45% while it is `disabled`. To draw your own disabled look, write an `opacity`, or read the same state in the button's `background-color`, `color`, border or `filter`, directly or through a `derive`. `opacity=1` keeps full strength. In a Windows contrast theme, the box keeps full strength and its text takes the theme's disabled color.

```contract
component App:
  state count = 0
  action add:
    count = count + 1
  action addFive:
    count = count + 5
  action reset:
    count = 0
  view:
    column gap=8 padding=16:
      text `Count: ${count}`
      button "Add one" press=add
      button "Add five" press=addFive background-color="-exact-secondary-background" border-radius=8 padding=12
      button "Reset" destructive=true press=reset
```

This app passes `exact check` on the web, iOS, Android, macOS and Linux. "Add one" and "Reset" use the host's buttons, and "Add five" is a plain box.

`destructive=true` marks a button that deletes or discards. The web draws its text in the system red, and Linux gives the button GTK's `destructive-action` style. An alert's action on iOS, macOS and Android, and a menu item on iOS, take the platform's destructive style.

Set `buttonStyle` to `plain`, `gray`, `tinted`, `filled`, `borderless`, `bordered`, `bordered-tinted`, `bordered-prominent`, `glass`, `prominent-glass`, `clear-glass` or `prominent-clear-glass`. iOS draws all twelve. Before iOS 26, the four glass styles draw as `bordered` or `bordered-prominent`.

The web accepts `buttonStyle` and ignores it: every style is the browser's plain button. To draw a prominent button there, give the button its own `background-color` in place of `buttonStyle`.

On macOS, `button "Review now" buttonStyle="bordered-prominent" press=review` uses the system accent color. `filled` uses the same color. Neither `accent-color` nor a Forma `AccentColor` override changes these button faces. AppKit keeps the button’s natural size and draws its pressed and disabled states. If you lower `opacity` on a disabled prominent button, that value controls the dimming. The style leaves the window’s default action and Return key behavior unchanged.

On macOS, `plain` and `borderless` hide the bezel. AppKit also draws the four glass styles.

On Android, `filled` and `bordered-prominent` use the accent with a contrasting label. `tinted` and `bordered-tinted` use a lighter wash of the accent, `gray` uses a secondary fill and `bordered` draws an outline. The glass styles use a translucent fill. The other styles show just the caption. To use a parent’s font on a native button, write `appearance="auto" font-family="inherit"` on the button.

A button whose title changes can keep one width: see [Keep a button as wide as its longest title](styles.md#keep-a-button-as-wide-as-its-longest-title).

Linux refuses `buttonStyle`. A `buttonStyle` with a `background-color` is refused on every host (`lower-button-style`).

## Text fields

An `input` or `textarea` uses the host's default appearance until you give it a background, a border or a corner radius. The web, macOS, Android, Linux and Windows draw a box or a fill. iOS draws nothing around the text, like a new [`UITextField`](https://developer.apple.com/documentation/uikit/uitextfield/borderstyle-swift.property), so an empty field needs a `placeholder` or something that shows where it is.

```contract
component App:
  state name = ""
  state code = ""
  action typeName(v: string):
    name = v
  action typeCode(v: string):
    code = v
  view:
    column gap=12 padding=16:
      input value=name input=typeName placeholder="Name" aria-label="Name"
      input value=code input=typeCode aria-label="Code" border="1px solid -exact-separator" border-radius=8 padding=12
```

`exact check ios` warns [`lower-field-invisible`](../../@main/diag/REFERENCE.md#lower-field-invisible) about a field that starts empty with neither. A field in a grouped list, a card or a bar gets no warning.

Put a form in a `scroll`. When the keyboard opens on iOS, the page ends at its top edge and the `scroll` moves the focused field up to the middle of the space that is left, or until the form ends. The next field and the button after it then show above the keys, as they do in a phone's browser. On Android the `scroll` moves only until the field itself shows, so give the field a `scroll-margin-bottom` as tall as what must stay in view below it. Outside a `scroll`, content that does not fit above the keyboard stays covered.

### Choose the keyboard type

Set `inputmode` on an `input` to choose the on-screen keyboard: `"numeric"` for a number pad, `"decimal"` for a number pad with a decimal separator, `"tel"`, `"email"`, `"url"` or `"search"`. The value stays text, as typed. `type="email"`, `type="tel"` and `type="url"` choose their keyboard themselves. See the [number field recipe](../../@main/contract/reference/docs/recipes/number-field.md) for a number pad with a **Done** button.

## Edit a record field

Use `bind=draft.front` on an input to edit one field of a record in the current component's state. For a reusable control, declare which prop supplies its value and which action accepts an edit. Both inputs below update the same draft.

```contract
type Draft = { front: string, back: string }

component App:
  state draft = Draft(front="cat", back="猫")
  view:
    column:
      WordField(bind=draft.front)
      input bind=draft.back aria-label="Back"

component WordField(value: string, edit: action(string)):
  bind value = edit
  view:
    input value=value input=edit aria-label="Front"
```

`bind value = edit` pairs a prop of type `T` with an `action(T)`. The caller owns the state. Editing the front runs the equivalent of `draft = draft with { front: s }` in the caller, so an earlier edit to the back survives.

A component can declare one pair. To validate an edit or handle an optional record, pass the value and setter explicitly, as in `WordField(value=draft.front, edit=editFront)`.

## Switches, pickers and radio buttons

Use a switch for a setting that is on or off. iOS refuses a plain checkbox. For one choice among several, use a `select`. Every host refuses `input type="radio"`.

On Android a switch is 52 by 32 and a checkbox 18 by 18, the sizes of Material 3, unless you give it a size of its own. When it is on, it is drawn in the nearest `accent-color`. A tap on the `label` around it, or in the 48 by 48 area around its middle, changes it as well. On Android 11 and later, TalkBack says its state in the same words as for a system control.

```contract
component App:
  state wifi = false
  state plan = "free"
  action setWifi(v: bool):
    wifi = v
  action choosePlan(v: string):
    plan = v
  view:
    column gap=8 padding=16:
      input type="checkbox" switch checked=wifi change=setWifi aria-label="Wi-Fi"
      select value=plan change=choosePlan aria-label="Plan":
        option "Free" value="free"
        option "Team" value="team"
      text `Plan: ${plan}`
```

This app passes `exact check` on the web, iOS, Android, macOS, Linux and Windows. A `select` holds only `option` elements, and each `option` belongs in a `select` (`lower-option-parent`).

On the web, iOS and macOS, use `for`, `if` or `match` to change the list of options. Give each option a stable value so a choice survives a change in order. On these three hosts, the picker stays blank until an option matches the bound value.

```contract
component App:
  state plan = "team"
  state plans = ["free", "team"]
  action add:
    plans = ["business", "team", "free"]
  view:
    column gap=8 padding=16:
      select bind=plan aria-label="Plan":
        for id in plans key=id:
          option id value=id
      button "Show business plan" press=add
```

On Android, Linux and Windows, use fixed options and bind a value that matches one of them. For a changing list on these hosts, put a button for each choice in a column (`select.options`).

### Choose one entity by its ID

Give a `select` an `Id<T>` value to have the compiler hold every option and the change action to that entity. The host still receives strings.

```contract
type Deck = { id: Id<Deck>, name: string }

component App:
  state deck = parseId<Deck>("inbox")
  state inbox = Deck(id=parseId<Deck>("inbox"), name="Inbox")
  state travel = Deck(id=parseId<Deck>("travel"), name="Travel")
  action choose(value: Id<Deck>):
    deck = value
  view:
    column gap=8 padding=16:
      select value=deck change=choose aria-label="Deck":
        option inbox.name value=inbox.id
        option travel.name value=travel.id
      text `Deck: ${formatId(deck)}`
```

To omit the action, write `select bind=deck aria-label="Deck":`. An option with a card's ID is refused at that option (`type-id-mismatch`), as is one with a plain string or no `value` (`type-id-raw`). An action that takes another type is refused at `change` (`type-handler-payload`). The `value` of the action's optional `InputEvent` stays a string.

### Limit a time to an overnight range

On `input type="time"`, a `min` later than `max` sets a range that runs past midnight. This app keeps a time from 23:00 through 02:00:

```contract
component App:
  state start = "23:30"
  action setStart(v: string):
    if v >= "23:00" || (v != "" && v <= "02:00"):
      start = v
  view:
    input type="time" min="23:00" max="02:00" value=start change=setStart aria-label="Start"
```

The macOS and Linux pickers accept only times in the range. In a browser, a person can still type a time outside it, so check the value in the action as shown. The `v != ""` test ignores a cleared field.

iOS refuses a `min` later than `max` (`host.ios.time-precision`). For iOS, leave out `min` and `max` and keep the check in the action. Android and Windows refuse time inputs.

### Ask for a date with a time

`input type="datetime-local"` picks a date and a time in one control. Its value is text such as `"2027-01-09T00:30"` with no time zone, so it names the same wall time wherever the app runs. This app offers the 90 minutes around midnight:

```contract
component App:
  state reminder = ""
  view:
    column gap=8 padding=16:
      input type="datetime-local" min="2027-01-08T23:30" max="2027-01-09T01:00" bind=reminder aria-label="Reminder"
      text (reminder == "" ? "No reminder" : reminder)
```

The iOS and macOS pickers offer 00:30 on the ninth and not on the eighth. They open at the current minute, moved into the limits, and write the state when you press Done. An empty value shows a calendar symbol with no date.

`exact check ios` and `exact check macos` refuse a literal that is not written `YYYY-MM-DDTHH:mm` and a `min` later than `max` (`host.ios.time-precision`, `host.macos.time-precision`). Android, Linux and Windows refuse the control. There, use `input type="date"` with a `select` for the time, or a text field on Windows.

### Offer a time in steps

`step` is a number of seconds on a time input, so `step="900"` offers a time every 15 minutes:

```contract
component App:
  state reminder = "08:00"
  view:
    column gap=8 padding=16:
      input type="time" min="08:00" max="18:00" step="900" bind=reminder aria-label="Reminder"
      text `Reminder at ${reminder}`
```

The iOS wheel shows 00, 15, 30 and 45. On macOS an arrow key goes to the next or the previous quarter, and a typed minute becomes the quarter before it. `datetime-local` takes the same `step`. A value the app sets between two steps opens at the step before it.

Both system pickers count minutes from the hour, so a `step` has to divide the hour into whole minutes and a `min` has to be a literal on a step. Without `step`, the pickers offer every minute. They offer every day of a date input. `exact check` refuses any other step (`host.ios.time-step`, `host.ios.date-step` and the same keys for `macos`). For Mondays only, use a `select` with those days, or check the day in the action.

A browser accepts a typed time between two steps, so check the value in the action there. Linux offers every minute.

### State-bound attributes on the web

Bind the attribute to the state it follows. For example, `button "Minus" press=dec disabled=(count == 0)` starts disabled when the count is zero. A press on a second button that raises the count to one enables Minus.

The page updates the existing control. A text field can change its `placeholder` or `disabled` state while the browser keeps the text you typed. A button can change its `aria-label`, `title` or `aria-expanded`. For [routed tabs](navigation.md#tabs), use `aria-selected=(nav.tab == "mail")`.

## Tabs and segmented choices

A tab bar is a `row role="tablist"` of `button role="tab"` buttons, each with `aria-selected`, and a `role="tabpanel"` for the content. A segmented choice is a `role="radiogroup"` of `button role="radio"` buttons, each with `aria-checked`. Bind each button’s state to the current choice.

```contract
component App:
  state tab = "day"
  action pick(v: string):
    tab = v
  view:
    column gap=8 padding=16:
      row role="tablist" aria-label="Range":
        button "Day" role="tab" aria-selected=(tab == "day") aria-controls="panel" press=pick("day")
        button "Week" role="tab" aria-selected=(tab == "week") aria-controls="panel" press=pick("week")
      column id="panel" role="tabpanel":
        text (tab == "day" ? "Today" : "This week")
```

This app passes `exact check` on the web, iOS, Android, macOS and Linux.

- On the web, the arrow keys move focus between the tabs of a `tablist`: left and right, or up and down with `aria-orientation="vertical"`.
- On Linux, the arrow keys move to the next or previous `tab` or `radio` button in its group and press it.
- On macOS, a `tablist` or `radiogroup` is an `NSSegmentedControl` when it holds two or more native buttons with the matching role and only text inside. A `radio` button can instead hold a single `symbol:` image, and its `aria-label` then names the segment. Neither the group nor its buttons have a background or border of their own or a key or hover action, and a symbol has no tint. If any `radio` button in the app draws as a plain box, every radio group stays a row of single buttons. The same goes for `tab` buttons and tab lists.

Exact supplies no arrow keys for other group roles, such as `listbox` and `toolbar`. `exact check` warns `lower-role-keys` unless the group or its members have a `keydown` action.

## Press a widget on the web

Give a `row`, `column`, `box` or `text` the role it plays in its group. For example, a listbox can move focus with the arrows and select the focused fruit with Enter or Space.

```contract
component App:
  state active = "apple"
  state selected = "apple"
  action pick(fruit: string):
    selected = fruit
  action move(key: string, event: KeyboardEvent):
    if key == "ArrowDown" || key == "ArrowUp":
      preventDefault()
      let next = active == "apple" ? "banana" : "apple"
      active = next
      focus(next)
  view:
    column role="listbox" aria-label="Fruits" keydown=move:
      row id="apple" role="option" tabindex=(active == "apple" ? 0 : -1) aria-selected=(selected == "apple") press=pick("apple"):
        text "Apple"
      text "Banana" id="banana" role="option" tabindex=(active == "banana" ? 0 : -1) aria-selected=(selected == "banana") press=pick("banana")
```

Exact leaves [focus within the group](accessibility.md#focus) to you for `option`, `treeitem`, `gridcell`, `row`, `menuitem`, `menuitemcheckbox`, `menuitemradio`, `tab` and `radio` on these elements. A role can also vary by item, as in `role=(branch ? "treeitem" : "option")`.

In a list of fallback roles such as `role="custom link"`, the first recognized role determines the Tab stop and activation keys.

Enter clicks the focused widget after your `keydown` actions. Space does too unless its role is `link`. Call `preventDefault()` if your action already handles the key. The click has `detail` 0. Holding the key, composing text, or holding Control, Alt or Meta adds no click.

## Sliders and progress

`input type="range"` follows HTML's rules. `min` is 0 and `max` is 100 by default, and a `max` below `min` becomes `min`. `step` is 1 by default, and `step="any"` removes it. A value is held between `min` and `max` and moved to the nearest step from `min`. A range with no `value` shows the midpoint.

`progress` with a `value` is a bar, and without one a spinner. `max` is 1 unless it is a number above 0, and `value` is 0 unless you give one, held between 0 and `max`. Android uses the nearest `accent-color` for both indicators. With animations off, the spinner shows a still ring.

On iOS and macOS 26, a slider can fill from a value inside its range. `-exact-neutral-value=1` on a playback speed from 0.5 to 2 fills from 1 to the speed on either side, and shows no fill at 1. The bounds, the steps and what VoiceOver reads stay the same. Earlier versions of iOS and macOS fill from `min`. The web, Android, Linux and Windows refuse the attribute, so put such a slider in the app's iOS or macOS entry.

```contract
component App:
  state speed = 1
  view:
    row gap=12 padding=16 align-items="center":
      input type="range" min=0.5 max=2 step=0.25 bind=speed -exact-neutral-value=1 aria-label="Playback speed" flex-grow=1
      text `${speed}×`
```

`appearance="-exact-stepper"` draws a range as the platform's stepper on iOS and macOS: two buttons that move the value by `step` and repeat while held. The bounds, the value and the events are the slider's. The stepper shows no number, so write it in the text beside. `contract vocab native-stepper` has an example. `contract vocab stepper` shows plus and minus buttons for every host.

On Android a slider is 48 px high in the nearest `accent-color`. A press on its track moves the thumb there. A drag along the slider moves the thumb, and a drag that starts across it scrolls the page. The action hears `input` for each new value and `change` when the finger lifts. If the system takes the touch back, the slider returns to the value it had, with one more `input` and no `change`.

```contract
component App:
  state volume = 50
  action setVolume(v: number):
    volume = v
  view:
    column gap=8 padding=16:
      input type="range" min=0 max=100 step=5 value=volume input=setVolume aria-label="Volume"
      progress value=0.4 aria-label="Upload"
      progress aria-label="Loading"
```

This app passes `exact check` on the web, iOS, macOS, Android and Linux. A range and a progress bar fill the width they are given. `width="auto"`, or a parent that shrinks to fit its content, gives them their own width instead. A `select` is no wider than the element that holds it.

## Accessible names and roles

`exact check` refuses a control with no name on every host. A control is a button, a link, a text field, a checkbox or switch, a radio button, a slider, a date or time picker, a file picker, a `select` and each of its `option`s, and any element with a widget role, such as `role="tab"`. Its name is the first of:

1. A non-empty `aria-labelledby`.
2. A non-empty `aria-label`.
3. For an `input`, `textarea` or `select`, the nonempty `text` title in a `label` that wraps the title and that one control.
4. For a button, link, option or role named from its content, the text inside it or an image with nonempty `alt`.

On Android, a `label` can wrap a text field, a `textarea`, a checkbox, a switch or a slider. Put `aria-label` directly on any other control.

A `placeholder` is not a name, and neither is a symbol's own name, so a button that holds only `image "symbol:add"` needs an `aria-label`. A control with `aria-hidden` needs none. [`lower-control-unnamed`](../../@main/diag/REFERENCE.md#lower-control-unnamed) reports a control that nothing names, and [`lower-control-image-unnamed`](../../@main/diag/REFERENCE.md#lower-control-image-unnamed) a control that shows only an image.

Linux and Windows refuse `aria-labelledby`, so name a control with `aria-label` in an app that ships on either host. Both also refuse `aria-description`, `aria-describedby`, `aria-current`, `aria-required`, `aria-disabled`, `aria-valuetext` and `aria-activedescendant`. [Accessibility and screen readers](accessibility.md#states) shows which states each host reads out.

A `role` must be an ARIA role: `exact check` refuses a misspelt one, such as `role="buton"` (`lower-unknown-role`). iOS and macOS refuse some roles:

| Roles | Refused on |
| --- | --- |
| `banner`, `combobox`, `contentinfo`, `figure`, `form`, `log`, `region`, `timer`, and `slider` or `spinbutton` on a button | iOS and macOS |
| `article`, `complementary`, `dialog`, `grid`, `listbox`, `main`, `meter`, `navigation`, `note`, `search`, `table`, `toolbar`, `tooltip`, `tree`, and `option` or `treeitem` on a button | iOS |
| `menu` and `menuitem`, except in a [menu](interactions.md#dialogs-menus-and-sheets) | iOS |
| `img` | macOS |

These roles pass on every host: `alert`, `group`, `heading`, `list`, `listitem`, `progressbar`, `radiogroup`, `separator`, `status`, `tablist` and `tabpanel`, and on a button, `button`, `checkbox`, `link`, `radio`, `switch` and `tab`.

## Accent colour on controls

An `accent-color` on a control or on an element around it, or an `AccentColor` token in the app's [Forma design](forma.md), sets a control's accent colour. Some hosts keep the platform's accent on some controls, such as macOS on a switch or a slider. `exact check` warns `forma-unreachable` for each, but only for the hosts that the app ships: the keys under `host` in `app.json`.

```contract
component App:
  state on = false
  action setOn(v: bool):
    on = v
  view:
    column gap=8 padding=16 accent-color="-exact-system-green":
      input type="checkbox" switch checked=on change=setOn aria-label="Wi-Fi"
      input type="range" min=0 max=10 value=5 aria-label="Level"
```

With `"host": {"ios": {"minimumOS": "17.0"}, "macos": {"minimumOS": "14.0"}}` in `app.json`, this app passes `exact check` on the web, iOS, macOS, Android and Linux, with a warning that macOS draws the switch and the slider in the system accent. Without the `host` keys, `exact check` does not warn.

## Content helpers

`exact:content` is a library of Contract components for an app's content that comes with Exact. Import a part by name with `use`, and call it with parentheses. Pass every prop, with `none` for an option you don't need. Only `Badge`'s `ink` has a default, `none`, so you can leave it out.

```contract
use EmptyState from "exact:content"

component App:
  state count = 0
  action add:
    count = count + 1
  view:
    column flex=1:
      if count == 0:
        EmptyState(symbol="symbol:sparkles", title="No habits yet", message="Add one to start a streak."):
          button "Add a habit" press=add
      else:
        text (count == 1 ? "1 habit" : `${count} habits`)
```

This app passes `exact check` on the web, iOS, Android, macOS and Linux. `EmptyState` draws a centred symbol, a title and a message, with the `button` you indent under it.

### Props of the other parts

Wrap an optional value in `some`, as in `tint=some("AccentColor")`. The last column says on which of the web, iOS, Android, macOS and Linux a call inside a `column` with every option set to `none` passes `exact check`. Keep `AnswerTile` and `RoundButton` inside a parent element. Both choose what to draw with a conditional, which cannot be the root of a view.

| Part | Props | Passes `exact check` on |
| --- | --- | --- |
| `Badge` | `label: string`, `tint: string?`, `ink: string? = none` | All five |
| `RowText` | `title: string`, `detail: string`, `value: string?` | Web, Android, macOS, Linux |
| `StatBar` | `label: string`, `value: string`, `fraction: number`, `tint: string?` | Web, Android, macOS |
| `AnswerTile` | `label: string`, `status: string`, `press: action`, `testId: string` | Web, iOS, Android, macOS |
| `RoundButton` | `label: string`, `tint: string?`, `press: action`, `disabled: bool`, `testId: string` | iOS, Android, macOS |
| `SummaryCard` | `label: string`, `value: string`, `detail: string`, `progress: number?`, `symbol: string?` | Web, iOS, Android, macOS |
| `RingProgress` | `label: string`, `value: string`, `fraction: number`, `tint: string?` | Web |
| `DoneMark` | `caption: string`, `done: bool` | Web, iOS, Android, Linux |

- **`fraction` and `progress`** run from 0 to 1.
- **`status`** is `"idle"`, `"selected"`, `"correct"`, `"wrong"`, `"dimmed"` or `"chosen"`.
- **`ink`** sets the label colour of a `Badge`. iOS accepts `none` and refuses a `some(...)` value.
