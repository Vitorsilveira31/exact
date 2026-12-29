# Recipe: tools for agents and system callers

Declare an app's actions as tools, with the names and descriptions an agent would read.

**Targets** Web

A web page offers them to the browser's assistant through
[WebMCP](https://webmachinelearning.github.io/webmcp/). The example uses routes and multiple inputs, which the standalone iOS tool host does not support.

Declare a root action as a `tool`. Its entry under `intents.tools` in `app.json` is its
*face*, which describes the tool to callers.

```contract
routes nav:
  home "/" render=build

component App:
  state items: string[] = []
  state lastFailed = false
  tool listItems reads "The shopping list, one item per line." = listItems
    returns items.join("\n")
  tool addItem writes additive closed "Add an item. Fails for an empty name." = addItem
    returns `${items.length} on the list`
    fails when lastFailed
    available when items.length < 20
  tool clearList destroys "Remove every item." = clearList
    available when items.length > 0
  action listItems
  action addItem(name: string, aisle: enum<"produce", "dairy", "other">, quantity: number):
    let refused = name.trim() == ""
    lastFailed = refused
    if !refused:
      items = items.concat([`${quantity} × ${name.trim()} (${aisle})`])
  action clearList:
    items = []
  view:
    main:
      text "Shopping" role="heading" aria-level=1
      for i in items key=i:
        text i
```

Add this `intents` entry to `app.json`.

```json
{
  "intents": {
    "tools": {
      "listItems": { "title": "List Items" },
      "addItem": {
        "title": "Add Item",
        "parameters": {
          "name": { "title": "Name", "description": "The item to buy." },
          "aisle": { "title": "Aisle" },
          "quantity": { "title": "Quantity", "type": "integer" }
        },
        "apple": {
          "phrases": ["Add an item with ${applicationName}"],
          "authentication": "required"
        }
      },
      "clearList": {
        "title": "Clear List",
        "doors": ["apple", "web"],
        "confirm": { "message": "Remove every item from the list?" }
      }
    }
  }
}
```

- **After the name:** `reads`, `writes` or `destroys`; then `additive` (after `writes`: adds,
  never overwrites), `idempotent` (a repeat changes nothing), `closed` (touches only
  the app's data).
- **Clauses**, in this order: `returns` (a faced tool's is a string, number or bool, else
  `intents-face-type`), `fails when` (true after the action when it failed), `available when`
  (false when the tool cannot be called).
- **The face** requires a `title`. A string parameter's `entity` names a kind in
  `intents.entities`. Only a number can specify `"type": "integer"`. The default
  `doors` are `apple`, `android` and `web`. A `destroys` tool defaults to `apple`. It can add
  `web` with a `confirm`, and cannot use `android`.
- **`confirm`** is what a web page asks before a `destroys` tool runs: a `message`, and
  optionally `cancel`, the label of the button that refuses (`Cancel` by default).
- **Check the declarations and manifest** with `exact check`. Use `exact test` for
  in-app actions (`call` is not an authored test step).

## Use the tools in a browser

`exact --static-web build` registers each tool that has a face with the `web` door. There is
nothing to add to the app. The browser needs `document.modelContext`, which Chrome has behind
`chrome://flags/#enable-webmcp-testing`, on `https` or `localhost`. In any other browser, or
on a LAN address over plain `http`, the page works without tools. The WebMCP draft has since
renamed this interface and its hints; a build uses the names that browsers have today.

A call runs the action as a press does, and calls run one after another. The assistant gets
the arguments' types and each parameter's `description`. Every call answers one object:

- **`outcome`:** `ok`; `failed` (`fails when` is true, or the page could not work out `returns`
  or `fails when`); `refused`; `superseded` (something else
  on the page replaced the request it waited for); `timeout` (its requests took over 10
  seconds); or `interrupted` (the page closed).
- **`certainty`:** `none` (nothing changed), `applied`, or `uncertain` (read before calling again).
- **`reason`**, when refused: `arguments`, `unavailable` (`available when` is false),
  `cancelled` (before it ran), `declined` (the person did not approve it), `person-required`
  (the page could not ask the person) or `refused-commit` (the page undid the action, or could not work
  out `available when`). `message` says more.
- **`value`:** what `returns` gives after the action's requests have settled.
- **`skipped`:** commands in the action that would move the person's view, such as `focus`. A
  call does not run them.

A tool with `confirm` first shows an alert with the tool's `title`, the `message` and the call's
arguments. The call runs once the person presses the button that has the `title`. Any other
answer leaves the data as it was. Later calls wait for the answer, and the assistant can cancel
the call meanwhile. Write the `message` for the person, since the tool's description is for the
assistant.

A page inside another site's frame offers its tools only if that site allows it with
`allow="tools"`, and the other site's own page never sees them. An app with a tool for the web
keeps the code of all its routes in each page. Without one, a page carries none of this code.

## Use the action on iOS

For a single-window app targeting iOS 17 or later, use a local action with at least one argument. For example, to set a page in a book, give the action a string ID and a number. Set `parameters.id.entity` to the book entity offered by your widget and `parameters.page.type` to `"integer"`. The intent checks that the book still exists before it runs the action. Omit `returns` unless you want to return a number. Set `"doors": ["apple"]` and include an `apple` object. Omit `apple.tool`.

For a missing name, set `parameters.name.prompt` to `"What should we add?"`. To offer to open the app when `fails when lastFailed` reports a failure, set `apple.openOnFailure` to `true`. The action runs once. To add a shortcut, give `apple.phrases` a phrase such as `"Add an item with ${applicationName}"` and set `apple.systemImage` to an SF Symbol such as `"cart"`.

For the example above, `exact build ios --plan --json` exits 0 with `stampable: false`.
Its `native_reasons` list names both `/intents` in the manifest and `table.tools` from
the Contract declarations.

For the prebuilt host, omit `intents` and the `tool` declarations with their clauses.
Move the 20-item check into the `addItem` action and call it from a button. Ask for
the name in an `input` and show an error beside it when `lastFailed` is true.
