# Recipe: foldables

On native Duo hosts, `exactViewport()` reports `devicePosture="folded"` and
`horizontalViewportSegments=2` (book) or `verticalViewportSegments=2` (laptop).
Web pages need browser support for these signals; a feature flag alone does not
establish availability. `env(viewport-segment-<left|top|width|height> <x> <y>)`
places a box in segment `x, y`.

Start with automatic layout. The root’s `viewport-fit="auto"` is the default.
Let the host choose card spacing by omitting `cardInset` or writing
`cardInset="automatic"` on an inset-grouped list.

In a routed iOS app, declare `"hatches": {"arranged-panes": ["ios"]}` in
`app.json`. Put two direct children in a `column hatch="arranged-panes"`.
Each can be a fixed box (`column`, `row` or `view`) or a `scroll`. Use a fixed box
for a drawing surface so no scroll wrapper competes for its drags.
Give each pane `flex=1 min-height=0 min-width=0` for the fallback layout.
Build with Xcode 27.1 or later; an older iOS SDK lacks the system split.
When `exactViewport().arrangementAvailable` is true (iOS 27.1 or later),
UIKit chooses the split direction and the navigation bar’s safe-area adjustment.
You can also write both defaults explicitly. List `pane-layout` and
`safe-area-adjustment` in the manifest’s `data` array and set
`data-pane-layout="automatic"` and `data-safe-area-adjustment="automatic"`
on the column.

| `data-pane-layout` | What iOS shows |
| --- | --- |
| `automatic`, `split` | The two panes share the box. UIKit chooses the axis. |
| `automatic 25% 33% 45% / 20% 40% 50%` | UIKit chooses the axis. The second pane prefers 33% of the width beside the first or 40% of the height below it. Each group gives the minimum, preferred and maximum in order from 0% to 100%. |
| `horizontal`, `vertical` | The panes are always side by side or always stacked. |
| `split fit` | The same as `split`. Where the panes are stacked, the second has the height of its content. |
| `vertical-fit` | Only stacked, and the second has the height of its content. |
| `overlay` | The first pane over the second, which shows wherever the first paints nothing. In a partial fold each pane has its own side. |
| `overlay horizontal` | The same, but only a fold like a book puts the panes side by side. In a fold like a laptop the first pane stays over the second. |
| `overlay vertical` | The same, but only a fold like a laptop stacks the panes. |
| `overlay bottom trailing` | When the panes separate, the first prefers the bottom in portrait and the trailing side in landscape. Choose each edge from `top`, `bottom`, `leading` and `trailing`. UIKit mirrors the side edges in right-to-left layouts. |
| `css` | Your own layout. |

`exact check ios` and `exact build ios` warn if the layout name is unknown,
a child is neither a box nor a `scroll`, the second pane is fixed under
`split fit` or `vertical-fit`, or the box cannot have
exactly two panes. In those cases iOS uses your layout. On a flat display
the difference can be hard to see.

A first pane with an opaque `background-color` and full `opacity` hides the
second in an overlay. VoiceOver then skips the second, and it takes no touches.
The same holds for a pane that UIKit hides because the box is too small for two.
A hidden pane keeps its state, and its scroll position too, unless its content
fits the whole box.

A pane reads its place from `exactGeometry(id)`. On iOS 27.1 and later,
`arrangement.inFront` is true when the pane overlaps its sibling from above.
In a split showing both panes, `axis` is `"horizontal"` or `"vertical"`.
An overlay has no split axis. Without a mounted arrangement the reading
is absent.

For a UIKit entry without Canvas, add `horizontalSizeClass: string?` and
`verticalSizeClass: string?` to the shape returned by `exactGeometry(id)`.
Each reads `"compact"` or `"regular"` from the view that hosts the target.
An axis is absent before mount or when UIKit leaves it unspecified.
For example, show action labels when
`(pane.horizontalSizeClass ?? "compact") == "regular"`. The labels follow
the pane’s traits even if the split stays open and the window keeps its size.

Here the transcript shows one line over the player on a flat display.
When the phone folds it expands in the same scroll view. `pointer-events`
lets touches outside the strip reach the player. Other hosts use the
authored layout and show the full transcript.

**Targets** Web, iOS, Android, macOS

```contract
type Place = { inFront: bool, axis: string? }
type Pane = { arrangement: Place? }

routes nav:
  home "/"
  notfound render=build

component App:
  state plays = 0
  resource pane = exactGeometry("transcript") as shape Pane
  derive over = match pane.arrangement { case some(place) => place.inFront, case none => false }
  action play:
    plays = plays + 1
  view:
    main navigationKey=`${top(nav).id}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0:
          column hatch="arranged-panes" data-pane-layout="overlay" flex=1 min-height=0:
            scroll id="transcript" flex=1 min-height=0 min-width=0 pointer-events=(over ? "none" : "auto"):
              column padding=16 background-color="Canvas" pointer-events="auto":
                for n in range(over ? 1 : 40) key=n:
                  text `Sentence ${n + 1}`
            scroll flex=1 min-height=0 min-width=0:
              column padding-top=80 align-items="center":
                button `Played ${plays}` press=play
```

Declare the hatch and the data key in `app.json` for this example.

```json app.json
{
  "app": { "id": "org.example.transcript", "name": "Transcript" },
  "hatches": { "arranged-panes": ["ios"] },
  "data": ["pane-layout"]
}
```

On iOS 27.2 and later, `observations.barGuide` gives the insets from the
page’s four sides to the rectangle UIKit reserves for a bar. On an iPhone Duo it lies at a side of the
display while the phone is closed or its open display is wider than high, and
at the bottom otherwise. `chrome.verticalBarEdge` names the side, so the
controls can change direction with it. The strip’s parent fills the whole
page with `-exact-safe-area-ignore="container"` because UIKit measures
from the edges of the page. Read the guide from the root of a route, as
here. A plain box inside the page can have no native view to measure, and then
its reading has no guide. Only the strip takes touches. Without a guide,
this example places the buttons at the bottom of the safe area.

**Targets** Web, iOS, Android, macOS

```contract
type Edges = { top: number, right: number, bottom: number, left: number }
type Guides = { barGuide: Edges? }
type Chrome = { verticalBarEdge: string? }
type Page = { observations: Guides?, chrome: Chrome? }

routes nav:
  home "/" render=build
  notfound render=build

component App:
  resource page = exactGeometry("page") as shape Page
  derive guide = match page.observations { case some(o) => o.barGuide, case none => none }
  derive edge = match page.chrome { case some(c) => c.verticalBarEdge ?? "", case none => "" }
  derive beside = edge == "leading" || edge == "trailing"
  derive intervals = ["1 minute", "10 minutes", "1 day", "4 days"]
  state grade = 0
  action rate(value: number):
    grade = value
  view:
    main navigationKey=`${top(nav).id}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` id="page" position="absolute" inset=0:
          text "What does this word mean?"
          match guide:
            some(bar):
              column position="absolute" inset=0 -exact-safe-area-ignore="container" pointer-events="none":
                view pointer-events="auto" position="absolute" top=bar.top right=bar.right bottom=bar.bottom left=bar.left display="flex" flex-direction=(beside ? "column" : "row"):
                  for delay, i in intervals key=delay:
                    button `${i + 1}` aria-label=`Grade ${i + 1}, review in ${delay}`
                      press=rate(i + 1)
                      flex=1
            none:
              row position="absolute" right=0 bottom=0 left=0:
                for delay, i in intervals key=delay:
                  button `${i + 1}` aria-label=`Grade ${i + 1}, review in ${delay}`
                    press=rate(i + 1)
                    flex=1
```

For rows that keep the page's own side margins while the bar moves, see
[Safe areas and layout regions](../../../../docs/site/pages/styles.md#safe-areas-and-layout-regions).

For a custom pane, read the current segment from the window origin. The
window inset is `env(safe-area-inset-bottom)`. Inside a route or sheet,
`var(--exact-safe-area-inset-bottom)` is the clearance still needed there.
Avoid adding a window inset to content the container already protects.
Use `env(-exact-layout-margins-inset-left)` for a system margin where
the host reports it. Keep these expressions live as the window changes.

**Targets** Web, iOS, Android, macOS, Linux

```contract
type Display = { devicePosture: string, horizontalViewportSegments: number, verticalViewportSegments: number }
component Reply:
  resource v = exactViewport() as shape Display
  derive book = v.horizontalViewportSegments == 2
  derive laptop = v.verticalViewportSegments == 2
  view:
    column viewport-fit="auto":
      text `${v.devicePosture} ${v.horizontalViewportSegments}x${v.verticalViewportSegments}` testId="status"
      column testId="pane" position="absolute" left=(book ? "env(viewport-segment-left 1 0)" : "0px") top=(laptop ? "env(viewport-segment-top 0 1)" : "0px") right=0 bottom=0:
        text "Reply"
```

Save the example as `app.contract` and the test below as `app.test.contract`.
Run `exact test` in the directory. These sizes and insets are synthetic.
Use `resize` to change displays. Angles between 0 and 180 split the long
axis into adjacent halves by default. Both endpoints are continuous.
`prefer hinge "390 24"` places a 24-point gap 390 points from the top
in portrait or the left in landscape. Rotation turns the hinge and safe
edges with the display. Check live regions and keyboard clearance on the
simulator.

```contract-test
test "fold":
  size 440x680
  prefer safe-area "19 3 12 7"
  fold 0
  expect text "status" == "continuous 1x1"
  expect layout "pane" width == 440
  resize 640x960
  fold 130
  expect layout "pane" top == 480
  prefer hinge "390 24"
  expect text "status" == "folded 1x2"
  expect layout "pane" top == 414
  rotate landscapeLeft
  expect text "status" == "folded 2x1"
  expect layout "pane" left == 414
  rotate portraitUpsideDown
  expect layout "pane" top == 570
  rotate landscapeRight
  expect layout "pane" left == 570
  reload
  expect layout "pane" width == 390
  rotate portrait
  expect layout "pane" top == 414
  fold 180
  expect text "status" == "continuous 1x1"
  expect layout "pane" height == 960
```

On a fold ([HIG](https://developer.apple.com/design/human-interface-guidelines/designing-for-iphone-duo#Dynamic-layouts),
[Apple's talk](https://developer.apple.com/videos/play/tech-talks/111463/)):

- Scrolling content can span the hinge; keep controls off it.
- A pane that does not scroll keeps its width: centred (full width on narrow
  screens), or on the trailing segment of a book fold.
- **A list and its detail** is a split view (`pattern list-detail`). **Peer panes** use
  `hatch="arranged-panes"` on iOS 27.1 and responsive CSS elsewhere ([foldables](../../../../docs/site/pages/styles.md#foldables)).
- A route on the trailing segment keeps its title with
  `navigationBar=(book ? "none" : "auto")`: its first-child `header` paints in
  that pane, with its own Back if pushed; otherwise UIKit makes the bar.
- Put the first pane on the leading segment: segment 1 in RTL; indices count from the left.
- Segment coordinates are relative to the viewport. Keep the pane container
  at that origin and chrome inside a pane. End a bottom pane at `bottom: 0` to fit above the page's bars.
  Book panes in a column flex container use absolute positioning, automatic
  left/right insets and `align-self: flex-start` / `flex-end` for reading order.
  Duo Lab uses the smaller segment width to clear unequal hinges. Inset controls
  from safe edges too.
- In a laptop fold, put authored controls on the bottom segment. Cap a bottom
  sheet's `max-height` at the room below its header and
  `calc(100% - env(viewport-segment-top 0 1))`, from the viewport origin.
  An iOS keyboard can leave that segment below the viewport and zero tall;
  Duo Lab's note sheet then lifts the cap.
- End panes under the keyboard at `100%` or `bottom: 0`; hosts report different segment heights.
- Keep the same pane instances to retain field text; UIKit may end editing on a panel switch.
- UIKit's alerts and sheets on a fold: [foldables](../../../../docs/site/pages/styles.md#foldables).
