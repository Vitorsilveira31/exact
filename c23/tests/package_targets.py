"""Compare local provider admission without compiling or running module code."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory


apps = Path(__file__).resolve().parents[2] / 'apps'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path)
args = parser.parse_args()
total = 0


def check(app, host, allowed, reference=False):
    global total
    expected = int(not allowed)
    if args.rust and reference:
        result = subprocess.run([args.rust, 'check', host, app], capture_output=True)
        assert result.returncode == expected, (app, host, result.stderr)
    result = subprocess.run([args.compiler, '--check', host, app], capture_output=True)
    assert not result.stdout and result.returncode == expected, (app, host, result.stderr)
    if not allowed:
        assert b'local/' in result.stderr, (host, result.stderr)
    # Provider availability constrains the optional host check only.
    normal = subprocess.run([args.compiler, '--target', host, app], capture_output=True)
    assert not normal.returncode and b'#define ' in normal.stdout, (host, normal.stderr)
    total += 1


def copy_app(directory, name):
    source = apps / name
    dest = directory / name
    shutil.copytree(source / 'modules', dest / 'modules')
    for filename in ['app.json', 'app.contract', 'app.ts']:
        if (source / filename).exists():
            shutil.copyfile(source / filename, dest / filename)
    return dest / 'app.contract'


with TemporaryDirectory() as tmp:
    home = Path(tmp)
    badge = copy_app(home, 'badge')
    check(badge, 'android', False, True)
    check(badge, 'web', False, True)
    check(badge, 'linux', True, True)
    cropper = badge.parent / 'modules/cropper'
    check(badge, 'ios', True, True)
    check(badge, 'macos', False, True)
    shared = cropper / 'apple'
    shared.mkdir()
    source = shared / next((cropper / 'ios').glob('*.swift')).name
    source.touch()
    check(badge, 'ios', False, True)
    check(badge, 'macos', True, True)
    source.rename(shared / 'Common.swift')
    check(badge, 'ios', True, True)
    (cropper / 'ios/Resources').symlink_to(shared, target_is_directory=True)
    check(badge, 'ios', False, True)
    check(badge, 'macos', True, True)
    (cropper / 'rust').mkdir()
    (cropper / 'rust/lib.rs').touch()
    check(badge, 'android', False, True)  # Shared workers cannot draw a view.
    check(badge, 'linux', True)
    # A declaration with no bound operation or view needs no provider.
    first = badge.read_text().splitlines()[0]
    badge.write_text(first + '\ncomponent Idle:\n  view:\n    text "badge-preview edit()"\n')
    check(badge, 'web', True, True)
    metadata = badge.with_suffix('.json')
    manifest = json.loads(metadata.read_text())
    del manifest['packages']
    metadata.write_text(json.dumps(manifest))
    check(badge, 'linux', False, True)

    worker = copy_app(home, 'process-identity')
    check(worker, 'linux', False, True)
    check(worker, 'android', True)
    check(worker, 'macos', True, True)
    shutil.rmtree(worker.parent / 'modules/diagnostics/apple')
    check(worker, 'macos', False, True)
    worker.with_suffix('.ts').write_text(
        '// import { processIdentity } from "local/diagnostics"\n'
        'const label = \'import { processIdentity } from "local/diagnostics"\';\n')
    check(worker, 'linux', True)

    for host in ('web', 'linux', 'android'):
        check(apps / 'stocktake/app.contract', host, True, True)
    app = copy_app(home, 'stocktake')
    stock = app.parent / 'modules/stock'
    web = stock / 'web'
    (web / 'index.ts').touch()
    check(app, 'web', False, True)
    check(app, 'linux', True)
    (web / 'index.ts').unlink()
    (web / 'index.mjs').rename(web / 'index.js')
    (web / 'ignored').symlink_to(web / 'index.js')
    check(app, 'web', False)
    (web / 'ignored').rename(web / 'node_modules')
    check(app, 'web', True)

    sdk = stock / 'android/SDK'
    sdk.mkdir()
    (sdk / 'link').symlink_to(stock / 'module.contract')
    check(app, 'android', False, True)
    (sdk / 'link').rename(sdk / 'build')
    check(app, 'android', True)
    (stock / 'android/not-a-file.jar').mkdir()
    check(app, 'android', False)

    (stock / 'rust').mkdir()
    (stock / 'rust/lib.rs').touch()
    (stock / 'linux/extra.rs').touch()
    check(app, 'linux', False, True)  # Invalid host folder prevents fallback.
    for host in ('web', 'linux', 'android'):
        shutil.rmtree(stock / host)
        check(app, host, host != 'web', True)
    (stock / 'rust/Cargo.toml').write_text('[package]\nname="demo"\nversion="0.1.0"\n')
    check(app, 'linux', False, True)
    (stock / 'rust/Cargo.lock').touch()
    check(app, 'linux', True)
    (stock / 'rust/lib.rs').unlink()
    (stock / 'rust/lib.rs').symlink_to(stock / 'module.contract')
    check(app, 'linux', False)
    (stock / 'rust/lib.rs').unlink()
    (stock / 'rust/lib.rs').touch()
    (stock / 'module.contract').rename(stock / 'other.contract')
    (stock / 'module.contract').symlink_to(stock / 'other.contract')
    check(app, 'linux', False)
    (stock / 'other.contract').replace(stock / 'module.contract')
    check(app, 'linux', True)
    meta = json.loads(app.with_suffix('.json').read_text())
    meta['packages'].append('local/../bad')
    app.with_suffix('.json').write_text(json.dumps(meta))
    check(app, 'linux', False, True)

print(f'Local provider admission passed {total} cases')
