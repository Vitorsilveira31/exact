"""Survey nested Contract entry points, keeping refusals distinct from build errors."""
import argparse
from collections import Counter
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def accepts(command, app, rust=False, env=None):
    result = subprocess.run([*command, app], text=True,
                            stdout=subprocess.PIPE if rust else subprocess.DEVNULL,
                            stderr=subprocess.PIPE, env=env)
    log = (result.stdout or '') + result.stderr
    # The CLI can return 0 while explicitly skipping the app.ts check.
    if rust and 'contract-ts-tools-missing' in log:
        raise RuntimeError(f'Cannot compare {app}. contract-ts-tools-missing: set EXACT_TS_TOOLS_DIR.')
    if not result.returncode:
        return True
    if rust:
        setup = ['web.rust-bake-tool', 'web.rust-bake-build',
                 'web.rust-bake-protocol', 'web.environment', 'Could not resolve']
        for issue in setup:
            if issue in log:
                start = log.index(issue)
                raise RuntimeError(f'Cannot compare {app}. Check Rust CLI prerequisites.\n{log[start:start+480]}')
    diagnostic = 'error[' in log if rust else '.contract:' in log
    if result.returncode == 1 and diagnostic:
        return False
    raise RuntimeError(f'{command} on {app} returned {result.returncode}\n{log[:480]}')


def compare(args, app):
    # Keep sibling assets and imports. Supply the same missing identity
    # as nested-frames.mjs, without editing an original app.
    with tempfile.TemporaryDirectory() as temp:
        sdk = app.parent / 'modules/reporter/web/sdk.generated.mjs'
        needs_sdk = 'web' in args.hosts and args.examples and sdk.parent.is_dir() and not sdk.is_file()
        if not app.with_suffix('.json').exists() or needs_sdk:
            shutil.copytree(app.parent, temp, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns('.exact', 'build', 'node_modules'))
            app = Path(temp) / app.name
            if not app.with_suffix('.json').exists():
                app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
            if needs_sdk:
                if not args.sentry_sdk:
                    raise RuntimeError('Supply --sentry-sdk with the prepared sdk.generated.mjs')
                shutil.copyfile(args.sentry_sdk, app.parent / 'modules/reporter/web/sdk.generated.mjs')
        for host in args.hosts:
            rust = accepts([args.rust, 'check', host], app, rust=True)
            checked = accepts([args.compiler, '--check', host], app)
            generated = accepts([args.compiler, '--target', host], app)
            if checked and not generated:
                raise RuntimeError(f'{host} check accepted {app}, but header generation failed')
            for mode, c23 in (('check', checked), ('generate', generated)):
                outcome = ('both' if c23 else 'Rust only') if rust else ('C23 only' if c23 else 'neither')
                yield mode, host, outcome


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, required=True)
    parser.add_argument('--examples', action='store_true', help='compare the non-game top-level apps in APPS')
    parser.add_argument('--hosts', nargs='+', choices=('web', 'linux', 'android', 'macos', 'ios'),
                        default=('web', 'linux', 'android'))
    parser.add_argument('--sentry-sdk', type=Path, help='generated reporter SDK for the Rust Web check')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2] / 'apps'
    if 'macos' in args.hosts or 'ios' in args.hosts:
        # The Apple checker builds Canvas workers. Keep its cache out of the examples.
        os.environ.setdefault('EXACT_HOURLY_PRIVATE_TARGET', str(root.parent / 'c23/build/apple-check'))
    counts = Counter()
    if args.examples:
        makefile = (Path(__file__).resolve().parents[1] / 'Makefile').read_text().replace('\\\n', ' ')
        names = next(line for line in makefile.splitlines() if line.startswith('APPS = ')).split()[2:]
        files = [root / name / 'app.contract' for name in names]
    else:
        files = [app for app in sorted(root.rglob('app.contract'))
                 if app.parent.parent != root and '.exact' not in app.parts]
    for app in files:
        for mode, host, outcome in compare(args, app):
            counts[mode, host, outcome] += 1
            if outcome != 'both':
                print(mode, host, outcome, app.parent.relative_to(root))
    for mode in ('check', 'generate'):
        for host in args.hosts:
            print(mode, host, *(f'{key} {counts[mode, host, key]}'
                                for key in ('both', 'Rust only', 'C23 only', 'neither')))
    if any(n for (mode, host, key), n in counts.items()
           if key == 'Rust only' or (mode == 'check' and key == 'C23 only')):
        raise SystemExit('An Exact check disagrees or a Rust-accepted app cannot generate a C23 header')


if __name__ == '__main__':
    main()
