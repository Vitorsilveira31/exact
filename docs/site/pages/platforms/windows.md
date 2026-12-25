# Develop and build for Windows

The Windows host is an alpha. It shows an app in a native window on 64-bit x86 Windows 11. Check an app for Windows on any computer, then run and build it on Windows.

## Check an app for Windows

`exact check windows` works on any computer. It reports everything the host cannot show yet, with the line in your app:

```sh
exact check windows
```

For example, a column that should scroll produces this message.

```text
Windows scrolls only a `scroll` or a list. Use one in place of `overflow` on this element.
```

The build and the window apply the same check, so an app that passes opens.

## Install the tools

On Windows x64, install [Git](https://git-scm.com), [rustup](https://rustup.rs/), [Bun](https://bun.com/) and the [Visual Studio C++ build tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/). Follow [Install Exact](../start.md#install-exact). The `exact` command looks beside itself for four programs, one of which it copies into each app. Install them from the clone.

```sh
cargo install --locked --path host/windows/app --bin exact-windows-plain
cargo install --locked --path host/windows/app --bin exact-windows-standard --features standard
cargo install --locked --path host/windows/app --bin exact-windows-script --features script
cargo install --locked --path host/windows/app --bin exact-windows-web --features web
```

The last one shows an [`iframe`](#show-an-html-document). It and `exact-windows-script` run `app.ts`. Building them needs LLVM's `clang-cl`, with `CC_x86_64_pc_windows_msvc=clang-cl` set, and your app needs the [TypeScript tools](../start.md#typescript-tools). Skip both if your apps have no `app.ts` and no `iframe`: `exact setup` then names them as missing, and other apps still build.

Building an app copies one of these programs and compiles nothing in C++ or Rust, unless the app [calls Win32](#call-win32) itself.

## Run the app

```sh
exact dev windows
```

The app opens in its own window and restarts after each valid change. After an error, the previous window stays open and the terminal shows the message. An app that saves data closes before its next copy opens, so that two copies never write the same files.

## Build the app

```sh
exact build windows
```

The build writes a folder, `target/exact-windows/build/<app.name>/`, with the app's program and an `app.exact` file that it needs beside it. Move the folder anywhere and open the program. It needs no installer. The first time it opens on a computer, Windows can scan it for up to a minute because it is unsigned. To replace a build that is running, close the app first.

Add `--release` to also write a zip of the folder. The program is not signed, so Windows can warn people who download it. There is no installer or automatic update yet.

## Build Hello from source

`apps/hello` in the checkout that built your CLI is an exception. There, on Windows x64 with MSVC and the Windows SDK, `exact build windows` compiles one executable that holds the app. Start in the root of the checkout.

```powershell
cargo fetch --locked
cd apps/hello
exact build windows --plan --json
exact build windows
.\.exact\build\windows\Hello.exe
```

The plan checks the source and host. The build also checks that the executable can load its embedded plan. If that check fails, fix the reported error in `app.contract` and build again. The previous executable stays in place.

Copy just `Hello.exe` to try it elsewhere. This build is unsigned. Release builds of Hello and toolchains selected through `EXACT_TOOLCHAIN_ROOT` remain blocked.

## Set the window

In `app.json`, set the opening content size and the smallest size under `host.windows.window`. The defaults are 960 by 720, and 320 by 240.

```json
{
  "host": {
    "windows": {
      "window": { "width": 1100, "height": 760, "minWidth": 360, "minHeight": 420 }
    }
  }
}
```

The app opens where the person last left it, and maximized if they left it so. Its title is `app.name` until a `head` in the app sets another.

## Keep running without a window

An app ends when the person closes its window. Set `keepRunning` to hide the window instead:

```json
{
  "app": { "id": "com.example.capture", "name": "Capture" },
  "host": { "windows": { "window": { "keepRunning": true } } }
}
```

`hideWindow()` hides the window from an action. State, timers and requests go on while it is hidden, and `exactPage()` reads `visibilityState` as `"hidden"`.

A hidden window has no taskbar button. Opening the app again shows it, and so does `focus()` without an argument. `exactPage().restores` counts each return. Give the app a button that calls `close()`, which ends it.

The check refuses `hideWindow()` in an app that has neither `keepRunning` nor an icon in the notification area.

## Cover every display

For a tool that marks or measures the screen, open the window over all displays. It has no frame, stays above other windows and has no taskbar button:

```json
{
  "app": { "id": "com.example.capture", "name": "Capture" },
  "host": { "windows": { "window": { "kind": "overlay", "keepRunning": true } } }
}
```

The person sees the desktop wherever the page paints nothing. The window still takes every click, also there. Give the root a `background-color` to cover the desktop.

Nothing on the window closes it, so write a way out:

```text
button "Done" aria-keyshortcuts="Escape" press=leave
```

Here `leave` is an action that calls `hideWindow()`, or `close()` to end the app. Opening the app again, or `focus()` without an argument, shows the window over the displays that are connected then.

One page covers all displays, at one scale. The check refuses `width`, `height`, `minWidth` and `minHeight` beside `overlay`. An overlay shows no menu bar. The check also refuses an [`iframe`](#show-an-html-document) in an app with an overlay. To show a document, remove `kind` so that the window has a frame.

## Add a menu bar

Write `-exact-menu` on a button to repeat it in the window's menu bar:

```contract
component App:
  state draft = ""
  state saved = ""
  action edit(value: string):
    draft = value
  action save:
    saved = draft
  action discard:
    draft = saved
  view:
    column gap=8:
      input value=draft input=edit aria-label="Note"
      button "Save" -exact-menu="file" aria-keyshortcuts="Mod+S" press=save
      button "Discard" -exact-menu="file separator" disabled=(draft == saved) press=discard
      text `Saved: ${saved}`
```

The values are `file`, `app`, `edit`, `view`, `go`, `window`, `help`, `about` and `menu(Title)` for a menu of your own. `app` puts the button in File and `about` puts it in Help. `separator` draws a line above it. The row shows the button's label, its `disabled` and `aria-checked` state and its shortcut.

In an app with a text field, Edit also has Undo, Redo, Cut, Copy, Paste and Select All for the focused field. Alt and F10 move to the bar, and Windows underlines a letter of each row to choose it by.

`aria-keyshortcuts` also works on a button without `-exact-menu`. Write `Mod` for Ctrl. Windows keeps the Windows key and F10, and Alt with a letter opens a menu.

The check refuses a shortcut if every chord in it uses `Meta`, `F10`, or `Alt` without an arrow key. Include a chord that Windows sends to the app, such as `Mod+S`. Alt with an arrow key, as in `aria-keyshortcuts="Alt+ArrowLeft"`, works while no text field has the focus.

The titles of the standard menus and the field's commands are in English. The bar is light in a dark window too.

## Put an icon in the notification area

Write `-exact-menu="status"` on a button to show it beside the taskbar's clock instead of in the page:

```contract
component App:
  state muted = false
  action show:
    focus()
  action done:
    hideWindow()
  action mute:
    muted = !muted
  view:
    column:
      button -exact-menu="status" aria-label="Utility" title="Utility is running" popovertarget="tools" press=show:
        image "symbol:star"
      column id="tools" popover="auto" role="menu":
        button press=mute popovertarget="tools" popovertargetaction="hide" aria-checked=muted:
          text "Mute"
        hr
        button press=show popovertarget="tools" popovertargetaction="hide":
          text "Open"
      button press=done:
        text "Done"
```

A click on the icon runs `press`. A right click opens the menu that `popovertarget` names, and so does a click when the button has no `press`. The menu holds buttons and `hr` lines, and shows `disabled` and `aria-checked`. Its last row ends the app. It reads **Exit**, or in another language the word that Windows uses for closing a window. To write your own, leave it out with `-exact-menu-remove="status-quit"` on the root view and add a button that calls `close()`.

The icon is the button's first `image` or `svg`. A `symbol:` image takes the color of the taskbar's text. Pointing at the icon shows the button's `title`, or its label when it has none.

While the app has an icon, closing the window hides it, without `keepRunning`. Opening the app again brings its window forward. Windows may keep a new icon behind the arrow of the notification area, and only the person can move it out.

## Hear a shortcut in any program

A shortcut in `aria-keyshortcuts` works while the app's window has the focus. The `global-shortcuts` module hears one while the person works in another program. Install it from the app's folder:

```sh
exact module install global-shortcuts
```

Add `"device.global-shortcuts"` to `grants` in `app.json`, and open the shortcut as a resource:

```contract
use GlobalShortcut, globalShortcut from "local/global-shortcuts"

component App:
  resource show = globalShortcut(keys="Control+Shift+F9") as shape GlobalShortcut
  task follow key=show.presses:
    change(pressed)
  action pressed:
    if show.presses > 0:
      focus()
  view:
    text (show.reason == "" ? "Press Ctrl+Shift+F9 in any program" : "Those keys are not free")
```

`presses` counts the presses, and the task runs an action when the count grows. A key that is held down counts once, and releases are not reported. The app has the keys while the resource is open, and a `when` gate opens and closes it. Combine it with [an icon](#put-an-icon-in-the-notification-area) or `keepRunning`, so that the app also hears the keys without a window.

Write the keys as in `aria-keyshortcuts`, with `Mod` or `Control` for Ctrl and `Meta` for the Windows key. No other program hears them while the app has them, so a key that people type or move with needs Ctrl, Alt or the Windows key. If the app cannot have the keys, `registered` is `false` and `reason` says why:

| `reason` | Meaning |
| --- | --- |
| `taken` | Another program, or another resource of the app, has them. |
| `reserved` | Print Screen alone opens the screen capture of Windows. The person can turn that off in Settings under Accessibility, Keyboard. |
| `unsupported` | They are not a shortcut that Windows accepts. |

The module is a Rust file in your app, so the build needs the tools that [an app's own module](#call-win32) needs.

## Take a picture of every display

The `screen-capture` module takes a still of all displays at one moment, when your app asks. Together with an [overlay](#cover-every-display) and a [shortcut](#hear-a-shortcut-in-any-program), it can freeze the screen for a color picker, a ruler or a screenshot tool. Install both modules from the app's folder:

```sh
exact module install global-shortcuts
exact module install screen-capture
```

Add both grants to `app.json`, and make the window an overlay that outlives its closing:

```json
{
  "app": { "id": "com.example.capture", "name": "Capture" },
  "grants": ["device.global-shortcuts", "device.screen-capture"],
  "host": { "windows": { "window": { "kind": "overlay", "keepRunning": true } } },
  "packages": ["local/global-shortcuts", "local/screen-capture"]
}
```

This page takes the stills when the person presses Ctrl+Shift+F9, lays each one over its display and names the pixel under a press:

```contract
use GlobalShortcut, globalShortcut from "local/global-shortcuts"
use Snapshot, captureScreens from "local/screen-capture"

type Size = { width: number }
type Page = { visibilityState: string }

component App:
  state picked = "Press a pixel"
  resource keys = globalShortcut(keys="Control+Shift+F9") as shape GlobalShortcut
  resource window = exactViewport() as shape Size
  resource page = exactPage() as shape Page
  mutation taken as shape Snapshot then show
    on failed(e):
      focus()
  task follow key=keys.presses:
    change(pressed)
  action pressed:
    // While the window is open, it would be in the picture.
    if keys.presses > 0 && page.visibilityState == "hidden":
      send taken = captureScreens()
  action show:
    picked = "Press a pixel"
    focus()
  action pick(left: number, top: number, size: number, e: MouseEvent):
    picked = `Pixel ${left + floor(e.offsetX * size)}, ${top + floor(e.offsetY * size)}`
  action leave:
    hideWindow()
  view:
    column position="absolute" inset=0:
      if failed(taken):
        text "Windows gave no picture"
      else:
        match taken:
          some(all):
            // The display's pixels in one pixel of the page.
            let size = all.width / window.width
            for d in all.displays key=d.image:
              button position="absolute" left=((d.left - all.left) / size) top=((d.top - all.top) / size) press=pick(d.left, d.top, size):
                image `${d.image}` width=(d.width / size) height=(d.height / size) alt="A display"
            text `Pointer ${all.pointerX}, ${all.pointerY}`
            text picked
          none:
            text (keys.registered ? "Press Done. Then press Ctrl+Shift+F9 at any time." : "Ctrl+Shift+F9 is not free")
      button "Done" aria-keyshortcuts="Escape" press=leave
```

`captureScreens()` answers after it has saved a PNG for each display, and the overlay opens then. `left`, `top`, `width` and `height` are pixels of the display, also in the snapshot around all of them. A display to the left of or above the primary one has negative values. `scale` is the display's scale in Windows, such as 1.5, and the primary display comes first.

The overlay has one scale for all displays, so the page divides by the snapshot's width over its own to go from pixels to its own units, and `pick` multiplies by it to go back. If the overlay's display has a scale of 100% in Windows, the named pixel is exact. A press reaches the page in whole units, so with a scale up to 250% the pixel can be up to two off. `pointerX` and `pointerY` are exact at any scale.

### What is in the picture

The picture shows what the displays show, without the pointer. Hide your own window first, as the page does. A window that [protects its content](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowdisplayaffinity), as some video players and password managers do, is black or missing. On an HDR display the colors are those Windows gives to programs without HDR. An `image` shows a still of 3840 by 2160. It can show a larger one of up to 16 megapixels if the PNG is at most 32 MiB, and none of 7680 by 4320.

The module takes a picture only when your page calls it. The files are in the app's folder under `%LOCALAPPDATA%`. Windows deletes them at the next call and when the app ends, also after a crash. If the computer loses power, the next call deletes what is left.

### How long it takes

On a small Windows 11 desktop computer, the page called the module 33 ms after the shortcut. Windows then copies the screen, and the picture is fixed. Microsoft publishes no time for this copy, and it depends on the graphics card and the number of pixels. Saving comes after it: a still of 3840 by 2160 took 105 ms with windows and text, and 470 ms with a photo over the whole display. The person sees the overlay after that.

To time the copy on your own displays, run this in Windows PowerShell. It copies the screen five times, keeps no picture and prints only the milliseconds:

```powershell
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type -Namespace Win -Name Dpi -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();'
[void][Win.Dpi]::SetProcessDPIAware()
$all = [Windows.Forms.SystemInformation]::VirtualScreen
$copy = New-Object Drawing.Bitmap $all.Width, $all.Height
$to = [Drawing.Graphics]::FromImage($copy)
1..5 | ForEach-Object { (Measure-Command { $to.CopyFromScreen($all.Location, [Drawing.Point]::Empty, $all.Size) }).TotalMilliseconds }
$to.Dispose(); $copy.Dispose()
```

## What Windows shows

| Area | Runs | Refused by the check |
| --- | --- | --- |
| Text | Headings, paragraphs with mixed styles, links, lists, `sans-serif`, `serif` and `monospace`, spacing, underline and line limits | `text-transform`, named fonts |
| Layout | Columns, rows, grids, `scroll`, long lists, sticky headers and scroll snapping | Scrolling by `overflow` on any other element |
| Fields | Text, search, email, telephone, URL, number and password fields, any number of them | `textarea`, and date, time, file and color inputs |
| Controls | Buttons, checkboxes, switches, sliders, `select` and progress bars | Radio buttons |
| Pictures | Packaged PNG, JPEG and static WebP, pictures over HTTP, [HEIC and AVIF photos](#show-heic-and-avif-photos), `symbol:` icons and static SVG | Animated vectors |
| Documents | [`iframe`](#show-an-html-document) with an HTML file of the app, a `data:text/html` source or a [web page](#show-a-web-page), `reload`, and [messages](#exchange-messages-with-a-document) between a document's scripts and the app | `navigate`, `traverseHistory`, `stopLoading` and the events of a browser tab |
| Motion | | Animations, transitions, `box-shadow`, `text-shadow` and `filter` |
| Dialogs | `dialog`, alerts, `showModal(id)` and `close(id)` | Popovers, except the menu of an [icon](#put-an-icon-in-the-notification-area) |
| Commands | `copyText`, `openURL`, `saveFile` with text, `setScheme`, `focus`, `blur`, `scrollIntoView`, `close()` and `hideWindow()` | `scrollIntoView` with a row number, `openWindow` and other host commands |
| Facts | `exactTime()`, `exactViewport()` and `exactPage()`, whose `platform` is `"windows"` | `exactDelivery()` |
| Logic | Actions, routes, [TypeScript functions](../typescript.md) and the app's [own Rust](#call-win32) | Native views, `@exact/` packages and canvas drawing |

A field's Enter key, input method and undo work as in other Windows programs. Links to web addresses open in the person's browser. The window follows the system's light or dark setting until the app calls `setScheme`. The system's text size enlarges the whole page, and a contrast theme replaces the app's colors with the person's. A `progress` without a value is a still ring. Screen readers can read the page and use its controls through UI Automation.

## Show HEIC and AVIF photos

An `image` can show a HEIC or AVIF still from the web, or one that the app's [own Rust](#call-win32) saved. Windows decodes it with extensions from the Microsoft Store: the HEIF Image Extensions, and the HEVC Video Extensions for HEIC or the AV1 Video Extension for AVIF.

Not every computer has them. Without them the image's place stays empty and its `error` action runs, so the page can show another picture or a text there. Screen readers still read the `alt`. The rest of the app goes on, and `exact dev windows` prints one line with the reason and the extensions. To show the photo there, decode it [with a Rust crate](#use-a-rust-crate).

A photo from the web can have 8 MiB and 16 megapixels, and Windows reduces its longer side to 1024 pixels. The check refuses a HEIC or AVIF in the app's package, because it cannot know what the person has installed. Package a JPEG, PNG or WebP.

## Show an HTML document

An `iframe` shows an HTML file from the app's folder, such as its terms or a help page.

```contract
component App:
  state ready = false
  action loaded:
    ready = true
  view:
    column gap=12:
      text (ready ? "Terms of use" : "Opening the terms")
      iframe src="pages/terms.html" sandbox="" load=loaded width=480 aria-label="Terms of use"
```

With `sandbox=""` the document runs no script. It loads nothing from the web, and its links lead only to places in it. The file can have 1 MB, with its styles and with pictures as `data:` addresses. Without a `height`, the `iframe` is as tall as its document. `load` runs once for each document.

The check refuses `opacity`, `padding` and `border-radius` on an `iframe`. Put it in a box that has them. While the pointer is over a document, the mouse wheel scrolls the document and not the page, and an open dialog hides the document behind it.

Tab goes into a document and, past its last link, on to the next control of the page. While a document has the keyboard, the app's [shortcuts](#add-a-menu-bar) with Ctrl or a function key work. Escape, keys that type, and Ctrl with A, C, V, X, Y or Z, also with Shift, belong to the document.

The document appears through the Microsoft Edge WebView2 Runtime. Windows 11 has it. If a computer does not, the place of the `iframe` says so and names [the download](https://developer.microsoft.com/microsoft-edge/webview2), and the rest of the app works.

### Exchange messages with a document

With `sandbox="allow-scripts"` and a `message` handler, a document runs its own scripts. It sends the app a text, and the app answers with `postMessage`.

```contract
component App:
  state count = 0
  action moved(data: string):
    let next = data == "move" ? count + 1 : count
    count = next
    postMessage(`Moves: ${next}`, "board")
  view:
    column gap=12:
      iframe src="pages/board.html" id="board" sandbox="allow-scripts" message=moved width=480 aria-label="Board"
      text `Moves: ${count}`
```

`pages/board.html` can be as follows.

```html
<button onclick="parent.postMessage('move', '*')">Move</button>
<p id="score"></p>
<script>
  addEventListener("message", event => {
    if (event.source === window) return;
    score.textContent = event.data;
  });
  parent.postMessage("ready", "*");
</script>
```

The document has no page above it, so `parent` is its own window, and it hears what it sends itself. `event.source === window` tells its own messages from those of the app.

- A message to the app is a string of at most 4096 bytes in UTF-8. The app gets up to 64 of them in a second for each document. Others are lost.
- `postMessage` in Contract names the `id` of one `iframe`. Up to 64 posts wait for documents that are still loading. A post to an `iframe` that is not on the page, or that has `sandbox=""`, is lost.
- `close` runs once, when the document calls `window.close()` or its process ends. No message follows it.
- A new `src` ends the messages of the old document. The posts of the same action go to the new one.

`reload("board")` opens the document again, as it was at first. `load` runs again too.

The scripts can use nothing outside the document: no network, no other file, no saved data, no `alert`, no new window and no permission such as the camera. Put scripts and pictures into the HTML file itself.

### Show a web page

An `iframe` can show a page of the web.

```contract
component App:
  state loaded = false
  action ready:
    loaded = true
  action again:
    loaded = false
    reload("status")
  view:
    column gap=12:
      iframe "https://status.example.com/" id="status" sandbox="allow-scripts" load=ready width=600 height=400 aria-label="Service status"
      button "Reload" press=again
      if !loaded:
        text "Loading"
```

- The address starts with `https://`. The app names it, or each one that it can choose from. An address that the app gets from elsewhere, such as from a server, shows as unavailable.
- `sandbox="allow-scripts"` runs the scripts of the page and `sandbox=""` keeps them off. A web page exchanges no messages with the app.
- Give the `iframe` a `width` and a `height`. The page scrolls inside it.
- A person can follow links to other pages in the same place. `load` runs for each page that has loaded. A new window, a download, an `alert`, another program and a permission such as the camera are refused. So is a server's question for a password or a certificate that the browser itself would ask.
- If a page fails, the browser's own error page says why and `load` does not run. `reload(id)` loads the page again that is there now. With `ignoreCache=true` it also asks the server again for what the browser has kept.
- Cookies and other data of the pages stay in the app's folder on this computer, so the app needs an `app.id` in `app.json`.

If the process of a page or a document ends, the place of the `iframe` says that it stopped working. `reload(id)` or a new `src` starts it again.

## Data

- **Small values.** A root `state` with `persist` keeps its value between launches.
- **HTTP.** A `source` can `GET`, and `POST` or `PATCH` with a JSON body, over HTTPS or to `127.0.0.1` and `[::1]`. A page loads its data with `GET`, or with a `POST` whose `query` argument is a GraphQL query written in the resource. Custom headers and paths on your own server are refused. Windows never sends a write twice. If the app stops before the answer arrives, the next launch says that the last change may not have been saved.
- **Sample rows.** `local` under `host.windows` in `app.json` serves an address from a file in the app and keeps the person's edits, as [Notes](https://github.com/expo/exact/blob/main/apps/notes/app.json) does.
- **Collections.** An app with a `collection` is refused.

An app that saves anything needs an `app.id` in `app.json`. A built app keeps its data in `%LOCALAPPDATA%\Exact\apps\<app.id>`, and `exact dev windows` keeps separate data in `%LOCALAPPDATA%\Exact\dev\<app.id>`. Opening an app that saves data a second time brings its window forward.

## Call Win32

An app can call Windows itself from a [module of its own](../../../@main/modules/AUTHORING.md). Declare the module's functions in `modules/<name>/module.contract`, and list `local/<name>` under `packages` in `app.json`.

```contract
module:
  async computerName() -> string
```

Write them for Windows in one file, `modules/<name>/windows/lib.rs`. The build generates `super::api` from the declaration. It has the trait to implement, a type for the arguments of each function, and `windows_sys`, which is the [windows-sys](https://docs.rs/windows-sys) crate.

```rust
use super::api::windows_sys::Win32::System::SystemInformation::{
    ComputerNamePhysicalDnsHostname, GetComputerNameExW,
};
use super::api::{ComputerNameArgs, Context, Operations};

#[derive(Default)]
pub struct Provider;

impl Operations for Provider {
    fn computer_name(&mut self, _: &Context, _: ComputerNameArgs) -> Result<String, String> {
        let mut name = [0u16; 256];
        let mut length = name.len() as u32;
        let kind = ComputerNamePhysicalDnsHostname;
        let ok = unsafe { GetComputerNameExW(kind, name.as_mut_ptr(), &mut length) };
        if ok == 0 {
            return Err("Windows did not give a name.".into());
        }
        Ok(String::from_utf16_lossy(&name[..length as usize]))
    }
}
```

In the page, write `use computerName from "local/<name>"` and call it from an action. To fill a resource, declare the function with `read` instead of `async`. The page then asks again when an argument changes.

Functions run on a thread of their own, one at a time, so a slow one does not stop the window. Check `cancelled()` on the context in a long one. Save files under the context's `data_dir()`. An app with a module runs one copy at a time, so two copies never write there. A function can take text, numbers and booleans. It can return one of them or a record, and a record can hold lists, optional values and other records. The app's `app.json` lists what the module may use under `grants`, which on Windows can be `clipboard.write` and `device` lines.

A page can show a picture that the module saved. Let the function answer the file's address, `app:/data/modules/<name>/<file>`, and use it as the source of an `image`. The file can be a PNG, a JPEG, a still WebP or a [HEIC or AVIF photo](#show-heic-and-avif-photos) of up to 32 MiB, 16 megapixels and 8192 pixels on a side, which is enough for a display of 3840 by 2160. Finish writing the file before you answer, and give each new picture a new name, because the page does not notice a change under the same name. A file that is missing or too large runs the image's `error` action, and `exact dev windows` prints the reason.

A function declared as a `stream` reports values at any time, for example `stream presses: number latest-value`. It also receives a `Sender` and returns at once, and a thread of its own calls `send`. The page opens the stream as a resource, and a `task` with `change` acts on its values. `send` fails after the page has closed the stream, and `on_close` can wake a thread that waits for something else.

- `lossless(n)`: `send` waits while the page has `n` values to take.
- `loss-tolerant(n)`: `send` does not wait. When `n` values are waiting, the oldest gives way to the new one.
- `latest-value`: keeps only the newest value for the page.

The stream ends when the last sender is dropped, and the resource keeps the last value. The [shortcut module](#hear-a-shortcut-in-any-program) is a complete example.

`exact check windows` reads the declaration on any computer. `exact build windows` and `exact dev windows` compile the file, so they need the tools that [install Exact](#install-the-tools): Rust, the C++ build tools and, for an app that also has an `app.ts`, `clang-cl`. The build names what is missing. The first build compiles the Windows host and takes several minutes. An app without a module needs none of this.

## Use a Rust crate

A module can use crates when its provider is in `modules/<name>/rust/` instead of `windows/`. It answers `async` and `read` functions, and [the same provider runs on iOS, macOS, Android and Linux](../../../@main/modules/AUTHORING.md#write-a-provider-in-rust).

This one shows a HEIC photo on a computer without the [extensions from the Microsoft Store](#show-heic-and-avif-photos). It decodes the photo with a crate and saves a PNG for the page. In `app.json`, list `local/photo` under `packages` and give the app an `app.id`. Then declare the function in `modules/photo/module.contract`.

```contract
module:
  read picture(path: string) -> string
```

Write it in `modules/photo/rust/lib.rs`.

```rust
use super::api::{Context, Operations, PictureArgs};
use heic_rs::{DecodeOptions, PixelLayout, decode};
use std::{fs, io::BufWriter, path::Path};

#[derive(Default)]
pub struct Provider {
    saved: u32,
}

impl Operations for Provider {
    fn picture(&mut self, context: &Context, args: PictureArgs) -> Result<String, String> {
        self.saved += 1;
        let name = format!("{}.png", self.saved);
        let png = context.data_dir()?.join(&name);
        save(Path::new(&args.path), &png).map_err(|e| e.to_string())?;
        Ok(format!("app:/data/modules/photo/{name}"))
    }
}

fn save(photo: &Path, png: &Path) -> Result<(), Box<dyn std::error::Error>> {
    let options = DecodeOptions::default().with_layout(PixelLayout::Rgba8);
    let image = decode(&fs::read(photo)?, &options)?;
    fs::create_dir_all(png.parent().ok_or("no folder")?)?;
    let file = BufWriter::new(fs::File::create(png)?);
    let mut encoder = png::Encoder::new(file, image.width, image.height);
    encoder.set_color(png::ColorType::Rgba);
    let mut writer = encoder.write_header()?;
    writer.write_image_data(&image.data)?;
    Ok(writer.finish()?)
}
```

Name the crates in `modules/photo/rust/Cargo.toml`. Then run `cargo generate-lockfile` in that folder and check in the `Cargo.lock`, which the build needs.

```toml
[package]
name = "photo"
version = "0.1.0"
edition = "2024"

[lib]
path = "lib.rs"

[dependencies]
heic-rs = "0.2"
png = "0.18"

[workspace]
```

The page asks for the picture and shows the file that the module saved.

```contract
use picture from "local/photo"

component App:
  resource shown = picture(path="C:/Users/me/Pictures/IMG_0001.heic") as shape string
  view:
    main:
      if failed(shown):
        text "This photo cannot be shown"
      elif pending(shown):
        text "Opening the photo"
      else:
        image shown alt="The lake at dawn"
```

The module numbers its files, because the page does not notice a change under the same name. The address `app:/data/modules/photo/` is the folder of its `data_dir()` on Windows only. An `image` takes a file of up to 32 MiB, 16 megapixels and 8192 pixels on a side, so reduce a larger photo before you save it.

The [`heic-rs`](https://crates.io/crates/heic-rs) crate is written in Rust and has the MIT or the Apache-2.0 license. Exact does not include it. Read the license of every crate that you ship.

`exact build windows` puts the provider in a DLL beside the app's program. Share the whole folder, or the zip file that `--release` writes.

## Build an app with its own Windows host

These five apps build their own executables with the `exact-windows` crate. Each embeds its plan, enables the Cargo features it needs and supplies its own functions. To try Files, run these commands from the root of the clone on Windows.

```powershell
cargo build --release -p exact-windows --features files --bin exact-files
.\target\release\exact-files.exe
```

| Example | Feature | Binary | What it adds |
| --- | --- | --- | --- |
| Files | `files` | `exact-files` | A folder picker, a text filter, picture previews and `copyText` |
| Player | `player` | `exact-player` | WAV, MP3 and MP4 playback, sliders and Windows media controls |
| Sheet | `sheet` | `exact-sheet` | Text fields, TypeScript functions, saving a text file and a warning before closing unsaved work |
| Chat | `chat` | `exact-chat` | A text field, TypeScript functions and pictures inside the conversation |
| Local Chat | `local-chat` | `exact-local-chat` | HTTP requests to a model server on the same computer |

These examples draw text with DirectWrite. To build Sheet, Chat or Local Chat, follow the [Windows TypeScript build setup](https://github.com/expo/exact/blob/main/host/windows/README.md#calculate-a-table) for the pinned tools (`EXACT_TS_TOOLS_DIR`) and LLVM's `clang-cl` (`CC_x86_64_pc_windows_msvc=clang-cl`). In these examples HTTP reaches only `127.0.0.1`.

The [Windows notes](https://github.com/expo/exact/blob/main/host/windows/README.md) describe each feature, a separate forms runner with native text fields and how to write a host for your own app.

## Before you ship

Try the app on the oldest computer you support. Windows draws with the CPU, so a very large window full of text costs more there. The host has been tried on Windows 11 x64 only. Arm computers, Windows 10 and signed delivery are still being qualified. Direct3D 12 is [out of scope for the beta](index.md#not-in-the-beta).
