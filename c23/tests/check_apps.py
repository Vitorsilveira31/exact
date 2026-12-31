"""Known host restrictions on the original examples. Check mode never emits app.h."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from nested_targets import accepts

apps = Path(__file__).resolve().parents[2] / 'apps'

# Include successful builds using the same sorts of controls and packages.
cases = {
    'linux': {
        'shop': '', 'hello': '', 'fieldbook': '', 'frame': '', 'notes/release': '',
        'player': 'video player', 'koma': 'declared URL', 'local-chat': 'ndjson_posts',
        'sheet': 'app worker', 'chat': 'app worker', 'caltrain': 'requires push',
    },
    'web': {
        'hello': '', 'apple-tabs': '', 'apple-appearance': '', 'stocktake': '', 'notes/document': '',
        'local-chat': 'ndjson_posts', 'apple-fields': 'changing input type',
        'apple-images': 'template image mask', 'apple-navigation': 'viewport-fit',
        'files': 'markdown', 'chat': 'markdown', 'koma': 'captureScreens', 'player': 'playlist',
        'apple-text': 'route enumeration', 'product-tabs': 'Unreachable link',
    },
    'android': {'local-chat': 'ndjson_posts', 'hello': '', 'frame': '', 'fieldbook': 'checkpointDraft',
                'sheet': 'command.saveFile', 'chat': 'command.saveFile'},
    'macos': {
        'fieldbook': '', 'live-video': '', 'frame': 'local/camera', 'koma': 'captureScreens',
        'sheet': 'handlers.event.beforeunload', 'chat': 'conversationText', 'player': 'handlers.event.ratechange',
        'web-fixture/nodes': '', 'web-fixture/wprops': '', 'web-fixture/package-call': 'geolocationPermission',
    },
    'ios': {
        'fieldbook': 'checkpointDraft', 'live-video': 'local/live-video', 'frame': '', 'koma': '',
        'files': 'host.ios.unpresented-popover', 'chat': 'command.saveFile',
        'web-fixture/nodes': '', 'web-fixture/wprops': '', 'web-fixture/package-call': '',
    },
}


def check(compiler, rust, work):
    # Without the TS tools, Rust skips app.ts and reports success for Fieldbook.
    warning = 'import sys; print("warning: contract-ts-tools-missing", file=sys.stderr)'
    try:
        accepts([sys.executable, '-c', warning], apps / 'fieldbook/app.contract', rust=True)
    except RuntimeError as error:
        assert 'contract-ts-tools-missing' in str(error)
    else:
        raise AssertionError('The survey counted a skipped TypeScript check as an acceptance')
    total = 0
    for host, examples in cases.items():
        for app, diagnosis in examples.items():
            path = apps / app / 'app.contract'
            if not path.with_suffix('.json').exists():
                # Supply the same identity as the full nested comparison.
                copied = work / app / path.name
                shutil.copytree(path.parent, copied.parent, dirs_exist_ok=True,
                                ignore=shutil.ignore_patterns('.exact', 'build'))
                copied.with_suffix('.json').write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
                path = copied
            if rust:
                result = subprocess.run([rust, 'check', host, path], capture_output=True)
                if b'contract-ts-tools-missing' in result.stderr + result.stdout:
                    raise RuntimeError(f'Cannot check {app} on {host}. Set EXACT_TS_TOOLS_DIR.')
                assert result.returncode == int(bool(diagnosis)), (host, app, result.stderr[-560:])
                if diagnosis:
                    assert diagnosis.encode() in result.stderr + result.stdout, (host, app, diagnosis)
            result = subprocess.run([compiler, '--check', host, path], capture_output=True)
            assert result.returncode == int(bool(diagnosis)), (host, app, result.stderr)
            assert not result.stdout and diagnosis.encode() in result.stderr, (host, app, result.stderr)
            # Normal C23 builds keep the additional platform implementations.
            subprocess.run([compiler, '--target', host, path], stdout=subprocess.DEVNULL, check=True)
            total += 1
    print(f'{total} example host checks passed with normal C23 builds enabled')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as temp:
        check(args.compiler.resolve(), args.rust.resolve() if args.rust else None, Path(temp))
