"""Draw an app's own surface in a GTK window on Wayland at four scales (LLP 1009 D16).

    surface_wayland_test.py exact

`exact` is the CLI beside a presenter that has the `surfaces` feature. GNOME Shell runs without a
screen, on a bus and in folders of its own, so the test neither sees nor changes the session and the
settings of the person who starts it. The surface writes its draws and presses to standard error, among
the messages that `WAYLAND_DEBUG` writes there.
"""
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from itertools import groupby
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
LEFT, WIDTH, HEIGHT = 33, 302, 151
CONTRACT = f"""
component App:
  state seen = true
  state above = 140

  action heard(text: string):
    seen = !seen

  action down:
    above = above + 1

  view:
    column width=400 height="100%" padding={LEFT} padding-top=(above):
      button "Down" press=down height=30 margin-bottom=10
      canvas surface=lines() message=heard opacity=(seen ? 1 : 0) width={WIDTH} height={HEIGHT}
      text (seen ? "Seen" : "Not seen")
"""
APP = {"app": {"id": "org.exact3.lines", "name": "Lines"}, "host": {"linux": {}},
       "surfaces": {"lines": "lines_view::Lines"}}
MANIFEST = f"""[workspace]
[package]
name = "lines-view"
version = "0.1.0"
edition = "2024"
[dependencies]
exact-gpu-surface = {{ path = "{ROOT}/gpu/surface" }}
"""
SHADER = """
struct Size { @builtin(position) position: vec4f, @location(0) @interpolate(flat) last: vec2f }

@vertex
fn corner(@builtin(vertex_index) index: u32, @location(0) size: vec2f) -> Size {
    let at = vec2f(f32(index & 1u), f32(index >> 1u)) * 2.0 - 1.0;
    return Size(vec4f(at, 0.0, 1.0), size - 1.0);
}

// A red edge of one pixel, and in it a white line in every fourth column and row on black.
@fragment
fn fill(in: Size) -> @location(0) vec4f {
    let at = floor(in.position.xy);
    if at.x == 0.0 || at.y == 0.0 || at.x == in.last.x || at.y == in.last.y {
        return vec4f(1.0, 0.0, 0.0, 1.0);
    }
    let line = f32(at.x % 4.0 == 1.0 || at.y % 4.0 == 1.0);
    return vec4f(line, line, line, 1.0);
}
"""
SURFACE = """
use exact_gpu_surface::*;
use std::io::Write;

/// Writes a line in one piece, since GTK writes to standard error at the same time.
fn tell(line: String) {
    std::io::stderr().write_all(line.as_bytes()).unwrap();
}

pub struct Lines {
    runs: bool,
    size: Option<VertexBuffer>,
}
impl Surface for Lines {
    const ARGS: &'static [Arg] = &[];
    const PIPELINES: &'static [Pipeline] = &[Pipeline {
        wgsl: wgsl!("lines.wgsl"),
        vertex: "corner",
        fragment: "fill",
        instance: &[VertexFormat::Float32x2],
        bindings: &[],
        topology: Topology::TriangleStrip,
        blend: Blend::Over,
    }];
    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self { runs: false, size: None })
    }
    fn device(&mut self, gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        self.size = Some(gpu.vertex_buffer(8)?);
        Ok(())
    }
    fn args(&mut self, _args: &Args, _cx: &mut Cx) -> Result<(), Refusal> {
        Ok(())
    }
    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        match input {
            Input::Pointer(p) if p.phase == Phase::Down => {
                tell(format!("pressed {} {}\\n", p.at[0], p.at[1]));
            }
            Input::Key(key) if key.down && key.code == "KeyR" => self.runs = !self.runs,
            Input::Key(key) if key.down && key.code == "KeyO" => cx.send("other").unwrap(),
            Input::Key(key) if !key.down => tell("released\\n".into()),
            _ => {}
        }
    }
    fn draw(&mut self, view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        let [w, h] = view.size;
        tell(format!("drew {w} {h} {}\\n", view.scale));
        let size = self.size.ok_or("device runs before draw")?;
        let sides: Vec<u8> = [w as f32, h as f32].iter().flat_map(|s| s.to_le_bytes()).collect();
        gpu.write(size, 0, &sides)?;
        gpu.pass([0.0, 0.0, 0.0, 1.0], |pass| {
            pass.pipeline(0);
            pass.vertices(size);
            pass.draw(4, 1);
        })?;
        Ok(if self.runs { Next::Frame } else { Next::Rest })
    }
}
"""
# No service starts by itself on this bus.
BUS = """<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><policy context="default">
<allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/>
</policy></busconfig>"""
SETTINGS = """[org/gnome/shell]
welcome-dialog-last-shown-version='999'
[org/gnome/desktop/interface]
enable-hot-corners=false
"""
MUTTER = "org.gnome.Mutter."
ESCAPE, TAB, KEY_R, KEY_O, KEY_H, ALT, UP, SUPER = 1, 15, 19, 24, 35, 56, 103, 125
RED, WHITE, BLACK = b"\xff\0\0", b"\xff\xff\xff", b"\0\0\0"


def built(cli, folder):
    """Builds the app in `folder` and answers its program."""
    (folder / "src").mkdir()
    (folder / "app.contract").write_text(CONTRACT)
    (folder / "app.json").write_text(json.dumps(APP))
    (folder / "Cargo.toml").write_text(MANIFEST)
    (folder / "src/lib.rs").write_text(SURFACE)
    (folder / "src/lines.wgsl").write_text(SHADER)
    report = subprocess.run([cli, "build", "linux", "--json"], cwd=folder, text=True,
                            stdout=subprocess.PIPE)
    answer = json.loads(report.stdout)
    assert report.returncode == 0, answer
    return answer["result"]["product_path"]


def until(what, read, timeout=30):
    end = time.monotonic() + timeout
    while not (value := read()):
        assert time.monotonic() < end, f"no {what}"
        time.sleep(0.1)
    return value


class Shell:
    """GNOME Shell's scale, pointer, keys and pictures."""

    def __init__(self, folder):
        import gi
        gi.require_version("GdkPixbuf", "2.0")
        from gi.repository import GdkPixbuf, Gio, GLib
        self.pixbuf, self.gio, self.glib, self.folder = GdkPixbuf.Pixbuf, Gio, GLib, folder
        self.bus = Gio.bus_get_sync(Gio.BusType.SESSION)
        dbus = ("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus.NameHasOwner")
        for name in (MUTTER + "RemoteDesktop", MUTTER + "DisplayConfig", "org.gnome.Shell.Screenshot"):
            until(name, lambda: self.call(*dbus, "(s)", name)[0], 60)
        # The shell takes pictures only for the desktop's own programs, which have names such as this.
        Gio.bus_own_name_on_connection(self.bus, "org.freedesktop.impl.portal.desktop.gnome",
                                       Gio.BusNameOwnerFlags.NONE, None, None)
        self.session = self.call(MUTTER + "RemoteDesktop", "/org/gnome/Mutter/RemoteDesktop",
                                 MUTTER + "RemoteDesktop.CreateSession")[0]
        self.input("Start")

    def call(self, name, path, member, kind=None, *values):
        interface, _, method = member.rpartition(".")
        values = self.glib.Variant(kind, values) if kind else None
        return self.bus.call_sync(name, path, interface, method, values, None,
                                  self.gio.DBusCallFlags.NONE, 20_000, None).unpack()

    def input(self, method, kind=None, *values):
        self.call(MUTTER + "RemoteDesktop", self.session,
                  MUTTER + "RemoteDesktop.Session." + method, kind, *values)

    def display(self, method, *values):
        return self.call(MUTTER + "DisplayConfig", "/org/gnome/Mutter/DisplayConfig",
                         MUTTER + "DisplayConfig." + method, *values)

    def scale(self, scale):
        serial, monitors, *_ = self.display("GetCurrentState")
        (name, *_), modes, _ = monitors[0]
        mode = next(mode[0] for mode in modes if mode[6].get("is-current"))
        logical = [(0, 0, scale, 0, True, [(name, mode, {})])]
        self.display("ApplyMonitorsConfig", "(uua(iiduba(ssa{sv}))a{sv})", serial, 1, logical, {})

    def move(self, x, y):
        self.input("NotifyPointerMotionRelative", "(dd)", -9999.0, -9999.0)
        self.input("NotifyPointerMotionRelative", "(dd)", x, y)

    def press(self):
        for down in (True, False):
            self.input("NotifyPointerButton", "(ib)", 0x110, down)

    def key(self, *codes):
        for down in (True, False):
            for code in codes if down else reversed(codes):
                self.input("NotifyKeyboardKeycode", "(ub)", code, down)

    def picture(self):
        done, file = self.call("org.gnome.Shell.Screenshot", "/org/gnome/Shell/Screenshot",
                               "org.gnome.Shell.Screenshot.Screenshot", "(bbs)", False, False,
                               str(self.folder / "picture.png"))
        assert done
        return Picture(self.pixbuf.new_from_file(file))


class Picture:
    def __init__(self, image):
        self.row, self.step, self.data = (
            image.get_rowstride(), image.get_n_channels(), image.get_pixels())

    def lines(self, size):
        """The place of the surface's lines in this picture, or else what is wrong with them."""
        (width, height), opaque = size, b"\xff" * (self.step - 3)
        start = self.data.find((RED + opaque) * width)
        if start < 0:
            return "no red edge"
        left, top = start % self.row // self.step, start // self.row
        for y in range(height):
            wanted = b"".join(
                (RED if x in (0, width - 1) or y in (0, height - 1)
                 else WHITE if x % 4 == 1 or y % 4 == 1 else BLACK) + opaque for x in range(width))
            at = start + y * self.row
            if self.data[at:at + len(wanted)] != wanted:
                return f"row {y} of {height} is wrong"
        return left, top


class Shown:
    """The app in its window, and what it writes to standard error."""

    def __init__(self, shell, program):
        self.shell, self.log = shell, open(shell.folder / "app.txt", "w+b", buffering=0)
        self.app = subprocess.Popen([program], stderr=self.log,
                                    env=dict(os.environ, WAYLAND_DEBUG="client"))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.app.kill()
        self.app.wait()
        self.log.close()

    def now(self):
        assert self.app.poll() is None, Path(self.log.name).read_text()[-2000:]
        return os.path.getsize(self.log.name)

    def told(self, since, word=""):
        """The lines written after `since` that have this word."""
        self.now()
        with open(self.log.name) as log:
            log.seek(since)
            return [line for line in log.read().splitlines() if word in line]

    def point(self, x, y):
        """Moves the pointer until the app hears it. The first move only makes a pointer for it."""
        since = self.now()
        until("pointer", lambda: self.shell.move(x, y) or re.search(
            r"wl_pointer#\d+\.(enter|motion)", "".join(self.told(since))))

    def lines(self, size, seen=""):
        """Waits for a picture in which the surface is right in every pixel, and gives its place."""
        end = time.monotonic() + 30
        while not isinstance(place := self.shell.picture().lines(size), tuple):
            assert time.monotonic() < end, f"{seen}: {place}"
        return place

    def wakes(self):
        """How often each thread of the app has gone to sleep so far."""
        sleeps = re.compile(r"\nvoluntary_ctxt_switches:\s*(\d+)")
        return {task.parent.name: int(sleeps.search(task.read_text())[1])
                for task in Path(f"/proc/{self.app.pid}/task").glob("*/status")}

    def rests(self, seconds, what):
        """Nothing draws, no message goes to the compositor or comes from it, and no thread wakes."""
        def quiet():
            since = self.now()
            time.sleep(2)
            return not self.told(since)

        until(f"quiet window before {what}", quiet)
        since, before = self.now(), self.wakes()
        # The rest is what this measures, so nothing can end the wait sooner.
        time.sleep(seconds)
        assert not (told := self.told(since)), f"{what}: {told[:5]}"
        # A clock of GTK can wake the first thread now and then. Drawing would do it 60 times a second.
        woke = [count - before[thread] for thread, count in self.wakes().items() if thread in before]
        assert sum(woke) < 10, f"{what}: {woke} wakes"


def scales(shown):
    """One new size for each scale, whose pixels are the monitor's, and presses at the right point."""
    shell = shown.shell
    # Nothing but the scale changes in a window that keeps its size.
    for scale in (2, 1):
        shell.scale(float(scale))
        shown.lines((WIDTH * scale, HEIGHT * scale), f"a small window at scale {scale}")
    # A maximised window starts at the left side of the monitor and has a whole number of pixels at
    # each scale. In another one, Wayland's points can be up to half a pixel away from the pixels.
    until("maximised window", lambda: shell.key(SUPER, UP) or (
        shown.lines((WIDTH, HEIGHT), "maximised")[0] == LEFT))
    old = None
    for scale in (1.0, 2.0, 1.5, 1.25):
        since = shown.now()
        shell.scale(scale)
        size = tuple(int(side * scale + 0.5) for side in (WIDTH, HEIGHT))
        left, top = shown.lines(size, f"scale {scale}")
        for at in (41.5, 25.5), (size[0] - 0.3, 25.5):
            x, y = (left + at[0]) / scale, (top + at[1]) / scale
            if x > LEFT + WIDTH - 0.02:
                # The picture can reach past the canvas.
                continue
            before = shown.now()
            shown.point(x, y)
            shell.press()
            pressed = until(f"press at {at}", lambda: shown.told(before, "pressed"))[0]
            off = [float(point) * scale - wanted for point, wanted in zip(pressed.split()[1:], at)]
            assert max(map(abs, off)) < 0.05, (scale, at, pressed)
        # The button moves the canvas a point down, where it starts at another part of a pixel. The
        # first press also takes the focus from the canvas, so at the second one nothing but its new
        # place makes the canvas draw.
        shown.point((left + 20) / scale, top / scale - 25)
        for _ in range(2):
            above = top
            shell.press()
            until("moved canvas", lambda: shown.lines(size, f"moved at scale {scale}")[1] != above)
            top = shown.lines(size)[1]
        new = f"drew {size[0]} {size[1]} {scale:g}"
        # A draw at the old scale can still come first, for the input before it.
        drew = [line for line, _ in groupby(shown.told(since, "drew"))]
        assert drew in ([new], [old, new]), (scale, drew)
        old = new
        print(f"scale {scale}: {size[0]} by {size[1]} pixels", flush=True)
    return size, (left + 41.5) / scale, (top + 25.5) / scale


def rests(shown, size, x, y):
    """No work when nothing changes and in a window that nobody sees. The canvas has x and y in it."""
    shell = shown.shell
    # The canvas takes the keys again.
    shown.point(x, y)
    shell.press()
    shown.rests(10, "rest")
    shell.key(KEY_O)
    until("canvas without opacity", lambda: shell.picture().lines(size) == "no red edge")
    shown.rests(3, "a canvas without opacity")
    since = shown.now()
    # The key also changes a text. GTK then repeats the last move of the pointer, which is no new one.
    shell.key(KEY_O)
    shown.lines(size, "after opacity 0")
    shown.rests(3, "a new text")
    drew = "\n".join(shown.told(since)).split("released")[-1].count("drew")
    assert drew <= 1, f"{drew} draws after the key"
    since = shown.now()
    shell.key(KEY_R)
    until("pictures one after the other", lambda: len(shown.told(since, "drew")) > 20)
    shell.key(SUPER, KEY_H)
    until("minimised window", lambda: shell.picture().lines(size) == "no red edge")

    def draws(seconds):
        since = shown.now()
        time.sleep(seconds)
        return len(shown.told(since, "drew"))

    until("still picture in a minimised window", lambda: draws(1) == 0)
    # The shell can ask a hidden window for a single frame.
    assert draws(3) <= 1
    since = shown.now()
    shell.key(ALT, TAB)
    until("pictures in the window that came back", lambda: len(shown.told(since, "drew")) > 20)
    shell.key(KEY_R)
    shown.lines(size, "after the window came back")
    print("rest passed", flush=True)


def inside(program, folder):
    """Runs on a bus of its own."""
    # The shell asks for a system bus too, and this must not be the computer's.
    os.environ["DBUS_SYSTEM_BUS_ADDRESS"] = os.environ["DBUS_SESSION_BUS_ADDRESS"]
    with open(folder / "shell.txt", "w") as log:
        compositor = subprocess.Popen(
            ["gnome-shell", "--headless", "--wayland", "--no-x11", "--virtual-monitor", "1800x1200",
             "--wayland-display", os.environ["WAYLAND_DISPLAY"]], stdout=log, stderr=log)
    try:
        shell = Shell(folder)
        with Shown(shell, program) as shown:
            # The shell starts in its overview, which Escape leaves.
            until("window", lambda: shell.key(ESCAPE) or shown.told(0, "drew"))
            rests(shown, *scales(shown))
    except BaseException:
        for file in folder.glob("*.txt"):
            print(file.name, file.read_text()[-3000:], sep="\n", file=sys.stderr)
        raise
    finally:
        compositor.terminate()
        compositor.wait()


def main(cli):
    # The shell writes its settings and pictures through to the disk. In memory that takes no time.
    with tempfile.TemporaryDirectory() as app, tempfile.TemporaryDirectory(dir="/dev/shm") as folder:
        program, folder = built(cli, Path(app)), Path(folder)
        (folder / "run").mkdir(mode=0o700)
        (folder / "bus.conf").write_text(BUS)
        settings = folder / ".config/glib-2.0/settings"
        settings.mkdir(parents=True)
        (settings / "keyfile").write_text(SETTINGS)
        kept = {name: value for name, value in os.environ.items() if name in ("PATH", "VK_DRIVER_FILES")}
        done = subprocess.run(
            ["dbus-run-session", f"--config-file={folder}/bus.conf", "--", sys.executable, __file__,
             "--inside", program, folder],
            env=dict(kept, LANG="C.UTF-8", HOME=str(folder), XDG_RUNTIME_DIR=str(folder / "run"),
                     GSETTINGS_BACKEND="keyfile", GDK_BACKEND="wayland", WAYLAND_DISPLAY="exact-test"))
    if done.returncode:
        sys.exit(done.returncode)
    print("Lines passed")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--inside":
        inside(sys.argv[2], Path(sys.argv[3]))
    elif len(sys.argv) == 2:
        main(str(Path(sys.argv[1]).resolve()))
    else:
        sys.exit("usage: surface_wayland_test.py exact")
