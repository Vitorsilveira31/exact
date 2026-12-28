# Recipe: work that runs while the app is unseen

A **standalone iOS app** can ask the system to run a handler of `app.ts` from
time to time. [`@exact/background`](../../../../modules/PACKAGES.md#exactbackground)
turns this on and off. The other targets refuse its calls by name.

**Targets** iOS

Call `registerSync` and `unregisterSync` from a switch. The handler must be an
app source, so a `resource` names it. The resource also runs the handler when
the page opens.

```contract
use registerSync, unregisterSync from "@exact/background"

component App:
  mutation scheduled as shape bool
  mutation stopped as shape bool
  resource fresh = refreshFeeds() as shape bool
  state refreshes = false persist
  action follow(on: bool):
    refreshes = on
    if on:
      send scheduled = registerSync(taskId="feeds", minIntervalMs=21600000)
    else:
      send stopped = unregisterSync(taskId="feeds")
  view:
    column gap=12:
      input type="checkbox" switch
        checked=refreshes
        change=follow
        aria-label="Refresh followed feeds"
      match failure(scheduled):
        some(f):
          if f.code == "PermissionDenied":
            text "Turn on Background App Refresh for this app in Settings."
        none:
          if fresh:
            text "Feeds are up to date"
```

Declare the task in [`app.json`](../../APP-JSON.md#background-tasks-on-ios).

```json app.json
{
  "app": { "id": "org.example.feeds", "name": "Feeds" },
  "host": { "ios": {} },
  "packages": ["@exact/background"],
  "grants": ["background.sync"],
  "background_tasks": [{ "id": "feeds", "kind": "refresh", "handler": "refreshFeeds" }]
}
```

Export the handler from `app.ts`. It can await a
[Swift module of the app](../../../../modules/AUTHORING.md), such as one that
writes a snapshot to an App Group and reloads a widget. Return `false` to ask
for another try.

```ts app.ts
export async function refreshFeeds(): Promise<boolean> {
  return true;
}
```

The interval is a minimum. iOS decides when the handler runs, and it can take
much longer. A wake opens no window. A second `registerSync` with the same
interval keeps the date of the first, so an app can call it at each launch.

When the wake comes from an iOS framework, such as HealthKit, the app's own
Swift module can [run a handler of
`app.ts`](../../../../modules/AUTHORING.md#read-new-health-samples-while-the-app-is-closed)
for it.

The Simulator schedules no background work, so `registerSync` fails there with
`PermissionDenied`. On an iPhone, pause the app in Xcode after the call and
[launch the task from the debugger](https://developer.apple.com/documentation/backgroundtasks/starting-and-terminating-tasks-during-development).
The identifier is the bundle id followed by `.refresh`. The package runs a task
only once its date has passed, so try it with a short interval.
