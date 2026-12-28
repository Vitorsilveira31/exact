"""Exercise the Linux Fieldbook folder dialog in an isolated Xvfb session."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import monotonic, sleep


def xdo(*args):
    return subprocess.run(["xdotool", *args], text=True, stdout=subprocess.PIPE,
                          timeout=5, check=True).stdout.strip()


def window(process, name):
    deadline = monotonic() + 10
    while monotonic() < deadline:
        assert process.poll() is None, f"Fieldbook exited early ({process.returncode})"
        found = subprocess.run(["xdotool", "search", "--onlyvisible", "--pid", str(process.pid),
                                "--all", "--name", name], stdout=subprocess.PIPE, text=True, timeout=5)
        if found.returncode == 0 and found.stdout.strip():
            handle = found.stdout.splitlines()[-1]
            xdo("windowfocus", handle)
            return handle
        sleep(.05)
    raise RuntimeError(f"No visible window matching {name!r}")


def run(directory, binary, *args, cancel=False, reject=False):
    env = dict(os.environ, HOME=str(directory), XDG_DATA_HOME=str(directory / "data"),
               XDG_CONFIG_HOME=str(directory / "config"), XDG_CACHE_HOME=str(directory / "cache"),
               XDG_RUNTIME_DIR=str(directory), GSETTINGS_BACKEND="memory", GDK_BACKEND="x11")
    process = subprocess.Popen([binary, *args], env=env, cwd=directory)
    try:
        if reject:
            assert process.wait(timeout=5) == 1
            return
        if not args:
            window(process, "^Choose a folder for the document library$")
            if cancel:
                xdo("key", "Escape")
                assert process.wait(timeout=5) == 0
                return
            # The initial Recent view has no current folder. Switch to
            # Home before entering a path, as in the interactive chooser.
            sleep(.3)
            xdo("key", "alt+Home")
            sleep(.3)
            xdo("key", "ctrl+l")
            sleep(.2)
            xdo("type", "--delay", "4", str(directory / "My library"))
            sleep(.4)
            xdo("key", "Return")
        window(process, "Fieldbook")
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=5)


def main():
    binary = Path(sys.argv[1]).resolve(strict=True)
    with TemporaryDirectory() as home:
        directory = Path(home)
        run(directory, binary, cancel=True)
        legacy = directory / "data" / "exact-fieldbook"
        assert not legacy.exists()
        chosen = directory / "My library"
        chosen.mkdir()
        foreign = chosen / "library.json"
        foreign.write_bytes(b"unrelated")
        run(directory, binary)
        assert (chosen / ".exact-c23" / "library.lock").is_file()
        assert foreign.read_bytes() == b"unrelated"
        assert not legacy.exists()
        run(directory, binary, "--library", str(chosen))
        legacy.mkdir(mode=0o700, parents=True)
        run(directory, binary, "--library", str(legacy))
        assert (legacy / "library.lock").is_file()
        assert not (legacy / ".exact-c23").exists()
        run(directory, binary, "--library", "", reject=True)
        run(directory, binary, "--library", str(foreign), reject=True)
        unsafe = directory / "Unsafe"
        unsafe.mkdir()
        target = directory / "Unrelated"
        target.mkdir(mode=0o700)
        (unsafe / ".exact-c23").symlink_to(target, target_is_directory=True)
        run(directory, binary, "--library", str(unsafe), reject=True)
        assert not list(target.iterdir())
        assert foreign.read_bytes() == b"unrelated"
        print("PASS Fieldbook cancellation, selection, relaunch, original data and invalid paths")


if __name__ == "__main__":
    main()
