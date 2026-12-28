"""Survey nested Contract entry points, keeping refusals distinct from build errors."""
import argparse
from collections import Counter
from pathlib import Path
import shutil
import subprocess
import tempfile


def accepts(command, app, rust=False):
    result = subprocess.run([*command, app], text=True,
                            stdout=subprocess.PIPE if rust else subprocess.DEVNULL,
                            stderr=subprocess.PIPE)
    if not result.returncode:
        return True
    log = (result.stdout or '') + result.stderr
    if rust and 'contract-ts-tools-missing' in log:
        raise RuntimeError(f'Cannot compare {app} without the Rust CLI TypeScript tools. '
                           f'Set EXACT_TS_TOOLS_DIR to the installed tool cache.\n{log[:480]}')
    diagnostic = 'error[' in log if rust else '.contract:' in log
    if result.returncode == 1 and diagnostic:
        return False
    raise RuntimeError(f'{command} on {app} returned {result.returncode}\n{log[:480]}')


def compare(args, app):
    # Keep sibling assets and imports. Supply the same missing identity
    # as nested-frames.mjs, without editing an original app.
    with tempfile.TemporaryDirectory() as temp:
        if not app.with_suffix('.json').exists():
            shutil.copytree(app.parent, temp, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns('.exact', 'build'))
            app = Path(temp) / app.name
            app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
        for host in ('web', 'linux', 'android'):
            rust = accepts([args.rust, 'check', host], app, rust=True)
            c23 = accepts([args.compiler, '--target', host], app)
            outcome = ('both' if c23 else 'Rust only') if rust else ('C23 only' if c23 else 'neither')
            yield host, outcome


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2] / 'apps'
    counts = Counter()
    for app in sorted(root.rglob('app.contract')):
        if app.parent.parent == root or '.exact' in app.parts:
            continue
        for host, outcome in compare(args, app):
            counts[host, outcome] += 1
            if outcome != 'both':
                print(host, outcome, app.parent.relative_to(root))
    for host in ('web', 'linux', 'android'):
        print(host, *(f'{key} {counts[host, key]}' for key in ('both', 'Rust only', 'C23 only', 'neither')))


if __name__ == '__main__':
    main()
