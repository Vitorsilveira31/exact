# C23 desktop hosts

Run these commands from the repository root. Use GNU Make and a C23 compiler
such as GCC 14. Both builds compile the same Contract file into the executable.
Change `APP` to another path relative to `c23/`, then rebuild.

## Linux

Install GTK 3 development files and pkg-config (`libgtk-3-dev` and
`pkg-config` on Debian). Run in a Wayland or X11 session.

```sh
make -C c23 linux
c23/build/exact-linux
make -C c23 linux APP=../semantics/corpus/counter.contract
c23/build/exact-linux
```

The first command builds the original `apps/hello/app.contract`. In the
counter, click Inc and then Add. The label should read `hi!: 7 (14)`.

The Linux painter uses the neutral column of `kernel/tables/schema.json`
as described in `host/painted/src/paint/look.rs`. The GTK host mirrors a
subset of those colors and dimensions, including the 36 px control height
and 8 px control radius. GTK and Pango take over control drawing, focus,
font selection and wrapping. GTK boxes split extra space equally among
children with positive flex. The color scheme is chosen at launch.
These differences can affect appearance and layout.

GTK, Pango and their dependencies are shared system libraries. They count
toward installation space if the target does not already provide them.

### Run the original fixtures under Xvfb

Install `xvfb` and `xauth`. This loop compiles unmodified Contract sources
and drives the GTK window. It checks text, UTF-8 input, button actions,
dynamic IDs, visibility, accessibility and geometry. It compares widget
values with the original fixtures' expectations. There is no screenshot
comparison with the Rust Linux renderer. Hello declares only Apple hosts,
and the semantics corpus has no Linux app shells.

```sh
(
  cd c23 || exit 1
  make build/contract || exit 1
  out=build/gtk
  mkdir -p "$out" || exit 1
  cc -std=c23 -DEX_GTK_TEST -I. $(pkg-config --cflags gtk+-3.0) \
    -c desktop/linux.c -o "$out/linux.o" || exit 1
  cc -std=c23 $(pkg-config --cflags gtk+-3.0) \
    -c desktop/linux-test.c -o "$out/test.o" || exit 1
  errors=0
  for name in hello material-specimens counter input-change testid-dynamic when-else \
              text-field-disabled checkbox-checked filled-button-disabled \
              text-button tonal-button outlined-button
  do
    case "$name" in
      hello|material-specimens) file=../apps/$name/app ;;
      counter) file=../semantics/corpus/counter ;;
      input-change) file=../semantics/corpus/actions/$name ;;
      testid-dynamic|when-else) file=../semantics/corpus/views/$name ;;
      *) file=../apps/material-specimens/specimens/$name ;;
    esac
    build/contract "$file.contract" > "$out/app.h" &&
    cc -std=c23 -I"$out" exact.c "$out/linux.o" "$out/test.o" \
      $(pkg-config --libs gtk+-3.0) -o "$out/test" &&
    G_DEBUG=fatal-warnings xvfb-run -a "$out/test" "$name" || errors=1
  done
  exit "$errors"
)
```

## Windows x64

Cross-compile with MinGW-w64 GCC on Linux. The host compiler builds the
Contract compiler. `WINCC` builds the Win32 executable.

```sh
make -C c23 windows WINCC=x86_64-w64-mingw32-gcc
```

On Windows, use a MinGW-w64 shell with Make and run
`make -C c23 windows WINCC=gcc CC=gcc`. Launch
`c23/build/exact-windows.exe`. To minimize output size with GCC, add
`-B CFLAGS="-std=c23 -Os -s"` to the Make command.

The Win32 host measures text with GDI, lays out rows and columns on
resize, and scrolls vertically. Controls use the system DPI at launch.
A narrow row can clip its controls. Input cue banners depend on the
Windows common controls version. The host has no dedicated UI Automation
bridge.
