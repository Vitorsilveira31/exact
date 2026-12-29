# Recipe: driving iOS

**Live reload on Simulator:** run `exact dev ios` (or `exact dev ios --pick` to choose a
simulator, or `exact dev ios --sim <udid|name>`). Single-key controls in the terminal
launch or relaunch iOS (`i`), pick a simulator (`Shift+I`), toggle iOS logs (`l`), and
trigger rebuilds (`r`). For a non-interactive check, pass `--once`.

**Deterministic iOS sessions:** `exact` drives an app session directly on `ios` (as well
as hostlessly or on `web`) through the resident session verbs (`exact help`):

```sh
exact open ios /
exact requests ios
exact show ios
exact press ios add-item
exact type ios search --text "Milk"
exact back ios
exact close ios
```

**Run tests on Simulator.** On a Mac with Xcode, run `exact test ios` beside
`app.contract` to run `app.test.contract`. To keep iPhone cases in their own file,
run `exact test ios phone.test.contract`. The command checks each case before launch.

```contract-test
test "Read the title after scrolling" on ios:
  tap "list" drag 0 -80 over 300
  expect text "title" == "Title"
```

Each case starts with a fresh install. Use a leading `at` for the opening URL,
`tap` for a button, `type` to replace a field’s text and `back` to pop a screen.
`expect text` reads visible UIKit text. The example moves a finger up 80 points
over 300 ms on a vertical scroll view. Omit `over` for the same duration.
A drag uses live time for the case, so its checkpoint is null.

A hidden or missing title fails the assertion, even when the expected text is empty.
A disabled control, Back at the root or a drag across the scroll axis fails the step.
A test that excludes iOS or uses an unsupported step is `unknown`. Plain
`exact test`, `exact test --target ios` and `exact verify` run without a host
and leave `on ios` tests unknown.

**Simulator setup:** override the simulator status bar with:

```sh
xcrun simctl status_bar <udid> override --time 9:41
```

| Verb | What it does |
| --- | --- |
| `exact open ios <url>` | Starts or navigates the iOS session at `<url>`. |
| `exact press ios <test-id>` | Presses the node with that `testId` as one turn. With several mounted, it takes the one on the open screen. |
| `exact type ios <test-id> --text <value>` | Sets a field's text as one turn. |
| `exact back ios` | Runs the platform's Back from the selected visit. |
| `exact scroll ios <test-id> ...` | Scrolls a container to an edge or by pixels. |
| `exact clock ios ...` | Advances the session clock deterministically. |
| `exact requests ios` / `exact answer ios` | Lists released requests and answers them without hitting the network. |
| `exact show ios [<test-id>]` | Reads screen or subtree texts and field values. |
| `exact inspect ios <test-id>` / `exact style ios <test-id> ...` | Reads source provenance, tokens, and computed style values. |
| `exact reopen ios <checkpoint>` | Reopens a fresh session replayed to a recorded checkpoint. |

- Drive controls by `testId` (their `accessibilityIdentifier`).
- Edits to `.contract` and `app.ts` reload under `exact dev ios`; manifest, asset, font,
  grant, and native package changes rebuild with `exact build ios --sdk simulator`
  ([mobile builds](mobile-build.md)).
