# Windows builds

Use GNU Make, a C23 compiler for the Contract generator, and MinGW-w64
with C23 support for the application. From the repository root, run

```sh
make -C c23 windows APP=../apps/process-identity/app.contract
make -C c23 windows APP=../apps/studio/app.contract
```

Each build replaces `c23/build/exact-windows.exe`. Run the first build on
Windows before building Studio. Press **Read again** to check that Process
Identity keeps the same UUID for the lifetime of the window. This example
uses the system UUID generator and opens no network connection.

Set `WINCC=x86_64-w64-mingw32-gcc-posix` if the cross-compiler uses that
name. Use `WINCC=gcc` in a native MinGW shell. The build links WinHTTP
only for apps with network sources. Studio reads its board from
`http://127.0.0.1:4740/board` and checks again every 250 ms while waiting
for a card. Start its local service on the same computer. The sample URLs
under `.example` require a test service or sample data.

The window tracks the current token per request and per timed task.
WinHTTP posts completion events to the window thread. Changing a resource
cancels the previous handle. The adapter accepts HTTPS reads and the
specific methods and paths in [`native-http.h`](native-http.h). It disables
redirects, cookies and automatic authentication. JSON replies are limited
to 65,535 bytes, or 4,096 for Completion Storm. Local Chat sends streamed
chunks to the C parser.

The current Win32 controls cover text, buttons, toggles and inputs in
scrollable rows and columns. A successful cross-build checks compilation
and linkage. Virtual lists, media and app-specific controls still need
native presenters.

## Local settings

Root fields marked `persist` live in the current user's registry under
`HKEY_CURRENT_USER\Software\Exact\C23\Settings`. Each value contains
UTF-8 JSON. Its name encodes the Contract app ID and field name in hex
so even fields differing only in case stay separate. The window restores
valid fields before the first refresh. Only changes in the committed
model trigger writes.

Build `make -C c23 windows APP=tests/persist/app.contract`. Press **more**
and then **refuse**. Restart the same executable. The accepted increment
should remain and the refused action should have no effect.
