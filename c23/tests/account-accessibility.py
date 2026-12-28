"""Run the original Linux Notes account interactions in a disposable GTK test session."""
import importlib.util
import os
from pathlib import Path
import subprocess
import sys


def load(path):
    spec = importlib.util.spec_from_file_location(path.stem, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


fixture = load(Path(__file__).with_name('account-gtk.py'))


def trial_module():
    for name in ('NO_AT_BRIDGE', 'GTK_A11Y'):
        os.environ.pop(name, None)
    trials = fixture.root / 'host/linux/trials/gtk'
    sys.path.insert(0, str(trials))
    return load(trials / 'account_test.py')


def exercise(exe, _data, server):
    trial = trial_module()
    from gi.repository import GLib
    if server:
        with server.lock:
            server.pending = fixture.login('alice') + fixture.login('bob') + fixture.login('alice')
    # The C test entry point handles authorization on loopback without installing
    # a browser, URI handler or application. Keep the upstream interactions intact.
    mode = 'accessibility' if server else 'upstream-issuer'
    with subprocess.Popen([exe, mode], stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL) as app:
        try:
            _, click, send = trial.interaction(app)

            def get(name, role=None):
                # A dismissed GTK 3 login dialog can disappear between two
                # D-Bus calls. Retry only that lookup within the trial timeout.
                def read():
                    try:
                        return trial.find(trial.spi.Registry.getDesktop(0), name, role)
                    except GLib.Error as error:
                        if (error.domain != 'atspi_error' or error.code != 1 or
                                '/org/a11y/atspi/accessible/' not in error.message or
                                'does not exist' not in error.message):
                            raise
                        return None
                return trial.until(app, name, read)

            get('Sign in')
            handle = subprocess.check_output(
                ['xdotool', 'search', '--onlyvisible', '--all', '--pid', str(app.pid),
                 '--name', '^Notes$'], text=True, timeout=5,
            ).strip()
            send('windowfocus', '--sync', handle)
            trial.drive(app, get, click, send)
            fixture.require_session()
            trial.lock_account(os.environ, app)
            trial.close(app, trial.display.Display(), handle)
        finally:
            if app.poll() is None:
                app.terminate()


if __name__ == '__main__':
    exe = Path(sys.argv[1]).resolve()
    if len(sys.argv) == 3:
        data = fixture.require_session()
        os.environ.update(GDK_BACKEND='x11', GIO_USE_VFS='local')
        with trial_module().provider(Path(sys.argv[2]).resolve(), os.environ):
            exercise(exe, data, None)
        print('Verified the original Exact test issuer with the C23 client')
    else:
        fixture.harness(exe, exercise)
    print('GTK Notes passed the upstream account interaction and keyring lock tests via AT-SPI')
