# Caltrain

Caltrain shows train departures, a station picker with search, nearby stations
and a line map. It has no JavaScript: Contract draws the app, and a Rust crate
supplies its data. Its `app.json` also declares a widget and two Live Activities.

The schedule is invented and built in, so the app needs no server.

## What the app shows

| Route | What it shows |
| --- | --- |
| `/` | The next trains in each direction, with countdowns, and the line map |
| `/stations` | Every station, with search and the distance to each |
| `/web-deck` | An HTML page from `deck/` in an `iframe`, or the same card drawn in Contract on iOS, macOS and Android |

## Run the example

Caltrain's Rust crates use others in the checkout, so run it there. You need
Rust's `cargo`. From `apps/caltrain`, open the app in a session:

```sh
exact open /
exact show
```

The first `exact open` compiles the data crate, which can take a minute. `exact
show` then prints the screen, from the station's name to each train's time.

Change the station as a person would, then read the screen again:

```sh
exact press change-station
exact type station-search --text Palo
exact press station-paloalto
exact show station-name
exact close
```

The last screen is for Palo Alto.

## Run the tests

`app.test.contract` holds the app's own tests, which use the same steps:

```contract-test
test "changing the station goes through the stations screen":
  tap "change-station"
  clock settle
  expect tree has "stations-screen"
  type "station-search" "Palo"
  expect tree has "station-paloalto"
  tap "station-paloalto"
  clock settle
  expect text "station-name" == "Palo Alto"
```

Run them from `apps/caltrain`:

```sh
exact test
```

And run the Rust tests from the root of the checkout:

```sh
cargo test -p caltrain -p caltrain-data
```

See [testing](testing.md) for more steps and expectations.

## How it fits together

| File | What it holds |
| --- | --- |
| `app.contract` | The views, the routes and the actions |
| `data/` | The Rust crate that answers each `resource`, and draws the map |
| `logic/` | A small crate that exports the data crate as the app's module |
| `widget.contract` | The Next Trains widget, for the Home Screen and the Lock Screen |
| `activities.contract` | The departure and service alert Live Activities |
| `watch.contract` | An Apple Watch station picker and departure board that query the bundled schedule offline |
| `deck/` | The HTML page that `/web-deck` opens in an `iframe` |
| `deck.contract` | That `iframe`. `deck.ios.contract`, `deck.macos.contract` and `deck.android.contract` draw the same card in Contract |
| `projector/` | The Linux GTK adapter that draws the map and train cards |
| `app.json` | The manifest that names all of them |

In Contract, a `resource` calls a function of the data crate by name and states
the type of the answer:

```text
resource station = station(selectedId, location) as shape Station
resource northBoard = board(selectedId, "north", nowMs) as shape Departure[]
```

When `selectedId` or `nowMs` changes, the resource asks again. In `data/`, one
`query` function receives the name and the arguments.

The crate also answers `nextTrains`, the `refresh` that `app.json` names for the
widget. A widget of an iPhone or an Android device does not call a crate. It shows
[a value of the app's root component](../../@main/contract/reference/APP-JSON.md#iphone-widgets),
and Caltrain has none with that name.

The [app.json reference](../../@main/contract/reference/APP-JSON.md#system-integration)
describes the `widgets` and `live_activities` entries.

## Build for Linux

The GTK app draws the map, positions the train cards, paints the background and
opens the bundled web deck. Because the service alert uses a public HTTPS
publisher and a signed update channel, building for Linux takes a few setup
steps in a copy of the app:

1. Copy `apps/caltrain` to a build workspace. Point `exact-data-seam` in
   `data/Cargo.toml` and `exact-logic-abi` in `logic/Cargo.toml` at
   `data/seam` and `logic/abi` in the Linux SDK.
2. Put the release publisher's Linux bootstrap for `com.exact.caltrain` in
   `delivery.json` beside `app.json`.
3. Keep `host.linux.drawing` in `app.json` and add `updates` and
   `activityUpdates` beside it, replacing the example URL with your service
   bulletin address:

```json
{
  "updates": { "mode": "live", "slots": {} },
  "activityUpdates": { "service-alert": "https://example.org/service" }
}
```

From the copy, with the Linux SDK's `exact` command on `PATH`, run:

```sh
exact check linux
exact build linux --release --version 0.12.0 --plan
exact build linux --release --version 0.12.0
```

Keep WebKitGTK 6 sandboxing enabled, and use a GTK renderer with perspective
support for the cards. Changing the publisher URL requires a new native
installation. See [developing for Linux](platforms/linux.md) for the Linux tools.

## Check a platform

On a Mac, `exact dev ios` opens the app in the Simulator and
`exact build android` writes an APK. In both, the crate
[answers the resources](rust-data.md#live-queries) while the app runs. On iOS it
also draws the track and the trains of the line map. Android shows
[only the stations](rust-data.md#draw-a-canvas-with-the-same-crate) there.
The sky and the panel with the next stop are drawn by shaders, so on these
platforms you see their text without the effects.

The Apple Watch app reads the schedule directly from the data crate. To run it on
a paired simulator, [build it from a checkout](https://github.com/expo/exact/blob/main/apps/caltrain/README.md#run-the-watch-app).
Tap **Change station** to choose a stop. The watch remembers it when you
reopen the app. The times come from the example schedule.

To check the Rust resources on the web, you also need `exact-web-bake`.
If you installed only the CLI, run `cargo build --locked -p exact-web-bake` at
the root of the checkout, then `export EXACT_WEB_BAKE="$PWD/target/debug/exact-web-bake"`
before returning to `apps/caltrain`.

| Command | What it refuses |
| --- | --- |
| `exact check macos` | `caltrain-logic`, because a Mac window [cannot show the canvas](rust-data.md#draw-a-canvas-with-the-same-crate) that it draws |
| `exact check linux` | The service alert, until `app.json` names its public HTTPS address in `host.linux.activityUpdates` inside a signed drawing release (`delivery.json` and `host.linux.updates`) |
| `exact check web` | The station data, because a static site needs [Rust resources](../../@main/web/REFERENCE.md#refusals) with arguments that are known when it is built |
