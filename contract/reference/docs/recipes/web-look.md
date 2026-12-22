# Recipe: the web look

The web ignores `buttonStyle`. A `button` keeps the browser's default appearance
even with `buttonStyle="bordered-prominent"`. An enabled `destructive=true`
button uses system red for its text unless you supply a color or the button
belongs to a grouped list.

For a custom button, omit `buttonStyle` and set the background, border or
corner radius directly. Use `appearance="none"` to remove the browser's
default styling even without those properties.

If the component declares `parts`, the `control` group reserves the button for
native styling. Keep the part's name and change its groups to match the styles
you supply. Here `paint` allows the background, `text` the label color,
`shape` the corners and `space` the padding.

```contract
component App:
  state count = 0
  action add:
    count = count + 1
  parts:
    control: paint text shape space
  view:
    button `Count: ${count}` press=add part="control" appearance="none"
      background-color="-exact-secondary-background" color="-exact-label"
      border-radius=8 padding=12
```

## Other controls and navigation

| You write | The web draws |
|---|---|
| a pressable card, a `link` | a wash on hover, a dim while pressed |
| `row role="radiogroup"` of `button role="radio"`; a root `tablist` | a segmented control; a tab bar |
| a route's `header`: one heading, buttons | an app bar; a pushed route's Back is an arrow and "Back" |
| `header appearance="none"`; a site's: a `nav`, or two links not in a menu | either as written |
| a sheet's `header` of a heading and buttons | a dialog: the title on top, the buttons as words at its foot (Cancel, then Save); a `close` after the title its × |
| `dialog role="alertdialog"` | an alert, its `aria-label` the title |
| a checkbox, radio, range; `switch` | in the accent; a switch (in a sheet, a checkbox) |
| `input`, `select`, a date or time | 36 px fields (44 on touch); the browser's picker |
| `listStyle="inset-grouped"` | edged cards on the page, 720 px wide at most |
| a row's `forward-chevron` | nothing |

For page, card and text colors, use a role such as `-exact-secondary-background`
or a `light-dark(light, dark)` pair. A single hex value stays the same in both schemes.

- `destructive=true` on anything that deletes, asked first with a `dialog
  role="alertdialog"`. An icon is `image "symbol:<role>"` ([symbols](symbols.md)), never a
  character (▦ ☏ ★) or an emoji.
- **Compose for a wide window by what the content is.** One number and its actions: a
  centred column, `max-width` a phone's width or a little more. A list and its detail, or a
  dashboard of cards: two columns. A root tab bar is a sidebar and a list whose rows push
  (`forward-chevron`) sits beside its detail, with nothing to write ([tabs](tabs.md),
  [a navigation stack](navigation-stack.md)); a layout chosen by width (`exactViewport()`):
  [columns that wrap on a phone](responsive-columns.md).
- **A route is a page.** Its title is the `head` title, else the selected route's
  `header` heading, else the app's name, before startup too. Focus follows a push and
  returns on Back; a sheet is a dialog to a screen reader. A menu takes focus when it
  opens and returns it on dismissal. Tabs and menus take arrow keys. A row that only
  navigates is a `link href=path(…)`, so new tabs and "Copy Link" work
  ([navigation](navigation-stack.md)).
