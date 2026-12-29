# LLP 1163: App icons on every host

**Type:** RFC
**Status:** Decided. Android and standalone iOS are built
**Related:** LLP 1172.008.000 (the package roster)
**Governs:** `modules/packages/app-icon/`, `modules/registry/declarations/app-icon.json`, `contract/cli/src/app_icons.rs`, `contract/cli/src/manifest/icons.rs`, `android/tool/src/native_views/app_icon.rs`, `android/hybrid/icons.sh`

## D1. One source for the icons

An app's icons come from `icons` in `app.json`, the web manifest's member.
Each host picks the files that its slots need by `purpose`, then by shape and
size. Exact makes sizes and formats, never appearances. A dark icon belongs in
the W3C manifest draft's `color_scheme_dark`.

## D2. Icons that a person can choose

`alternate_icons` in `app.json` lists the other icons. Each entry has a `name`
and an `icons` list of the same form as the app's. A name has ASCII letters and
digits, starts with a letter, is unique without regard to case, and is not
`AppIcon`.

`@exact/app-icon` reads and changes the choice:

- `appIcon()` answers `AppIcon`, which is `{ available: bool, icon: string?,
  icons: [string] }`. `icon` is `none` for the app's own icon.
- `setAppIcon(icon="paper")` needs a press and answers the new `AppIcon`.
  Without `icon` it returns to the app's own.

The compiler refuses a literal name that `app.json` does not list. A host
refuses the package by name until it can change the icon.

## D3. Android starts the app through an alias

Android has no call that changes an icon. A launcher entry is an activity or an
[`<activity-alias>`](https://developer.android.com/guide/topics/manifest/activity-alias-element),
and an app can enable and disable its own. An app with alternate icons has one
alias for its own icon, `exact.android.AppIcon`, and one for each other icon,
`exact.android.AppIcon.<name>`. `ExactActivity` gives its launcher entry to
them.

The aliases start `LauncherActivity`. It shows no window, has no task affinity
and stays out of Recents. It starts `ExactActivity` in the app's task with the
launcher's intent and ends. The task therefore never depends on an alias.

A switch enables the new alias, then disables the old one, both with
`DONT_KILL_APP`, so the launcher has an entry at every moment.

Two throwaway apps with target API 36 compared this with aliases that name the
app's activity. They ran on a POCO X6 Pro (2311DRK48G) with Android 14, HyperOS
OS1.0.13.0 and POCO Launcher. The launcher's intent (`MAIN`, `LAUNCHER`, flags
`0x10200000`) stood in for a tap.

| Case | The alias names the app's activity | The alias names an activity without a window |
|---|---|---|
| Switch while the app is in front | The activity stops and is destroyed 1.2 s later. Its task is gone. | The activity does not stop. The person stays on the screen. |
| Tap of the new icon | Not measured | The same task returns, with one entry in Recents. |
| Root of the task | The alias | The app's activity |
| Home screen | The new icon takes the old one's cell about 2.5 s after the switch. | The same |
| Cold start, five runs of `am start -W` | 253 to 367 ms | 260 to 447 ms. The measure may leave out part of the second start. |
| Dynamic shortcut without `setActivity` | Not measured | Android deletes it when its alias is disabled. |
| Explicit intent to a disabled alias | Not measured | It fails: the activity class does not exist. |
| Update without the chosen alias | Not measured | The app has no launcher entry. |
| Repair by a `MY_PACKAGE_REPLACED` receiver | Not measured | The receiver never runs, because the system does not let the app start itself. |
| Alias that a later update has again | Not measured | It is still enabled from before. |

On an API 36 emulator with the Pixel Launcher, the activity neither stops nor
loses its task when the icon changes, and the launcher shows one icon. A tap of
that icon and of a reminder from before the switch return to the same task. An
update that retires the chosen icon leaves one icon, with the app's own picture,
and the next start from it enables the app's own alias. Other launchers, and API
29 and 33, are not measured.

## D4. A released alias stays

Android keeps the state of each alias over an update, so the app's own alias
stays disabled when an update drops the chosen one. The app then has no
launcher entry, and no receiver can repair it.

A build that can reach other people adds the names in `alternate_icons` to
`android-app-icons.txt` beside `app.json`. The file belongs in version control.
Every build for Android, and `exact check android`, refuses to drop a name in
the file. The line `<name> retired` permits it. The alias then stays in the
manifest with the app's own icon, and the next start from it enables the app's
own alias. The uniqueness rule in D2 includes retired names. An alias keeps
its exact spelling because Android stores its state under that spelling.

A direct build adds the names after the APK passes its checks. This includes
direct runs of `android/hybrid/build.sh` unless they select the development
host with `--all-features`. A build for Play adds them first and stops,
because its receipt covers the app's folder.

## D5. Nothing else names an alias

Reminders, push messages that the app shows and widgets open `ExactActivity`
by its name. `getLaunchIntentForPackage` answers the alias that is enabled
now, and a pending intent made from it fails after a switch. Firebase asks for
it when it shows a message itself, so a message shown before a switch does not
open the app after it.

## D6. Limits on Android

- Recents and the start of the app show the app's own icon, because they show
  the icon of the task's root activity.
- The first update with `alternate_icons` changes the name of the launcher
  entry, so a launcher can remove the app's icon from the home screen and add
  it again once.
- A launcher can take some seconds to show the new icon.

## D7. An app without alternate icons pays nothing

An app that has never shipped alternate icons has no aliases, launcher
activity or alternate pictures. If it calls `appIcon()`, it gets
`available = false`. A build with aliases keeps their activity out of the
shared host DEX cache.

## D8. A standalone iOS app reads the system choice

The build writes `ExactAlternateIcons` in manifest order even when Xcode writes
the system icon dictionaries. `appIcon()` reads `UIApplication.alternateIconName`
for each call. When the system supports alternate icons, a
person can return to the original even after an update drops the chosen name.
Choosing the current icon again leaves it alone. For a change, wait for
`setAlternateIconName` to finish and read the choice again. The system shows
the confirmation. While the system call is pending, a second change
fails with `busy` for `app-icon`.
