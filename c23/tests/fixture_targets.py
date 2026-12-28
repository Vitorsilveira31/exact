"""Check the isolated programs in contract/tests/fixtures on all three hosts."""
import argparse
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from nested_targets import accepts


hosts = ('web', 'linux', 'android')
expected = {
    'account/app.contract': (),
    'account/dependent.contract': (),
    'editor-steps.contract': hosts,
    'section-reorder.contract': ('web',),
    'tap-positions.contract': ('web', 'android'),
    'write-component.contract': (),
    'write-element.contract': hosts,
    'write-method-attribute.contract': hosts,
    'write-method-positional.contract': hosts,
}


def test(compiler, rust, app):
    root = Path(__file__).resolve().parents[2] / 'contract/tests/fixtures'
    files = {source.relative_to(root).as_posix() for source in root.rglob('*.contract')}
    assert files == expected.keys(), files.symmetric_difference(expected)
    app.with_suffix('.json').write_text('{"app":{"name":"Fixture","id":"dev.exact.fixture"}}')
    accepted = 0
    for name, allowed in expected.items():
        app.write_bytes((root / name).read_bytes())
        for host in hosts:
            ok = host in allowed
            if rust:
                env = os.environ.copy()
                if host == 'web' and name == 'tap-positions.contract' and 'EXACT_WEB_TAP_MOTION_WASM' in env:
                    env['EXACT_WEB_MOTION_WASM'] = env['EXACT_WEB_TAP_MOTION_WASM']
                assert accepts([rust, 'check', host], app, rust=True, env=env) == ok, (host, name, 'Rust')
            assert accepts([compiler, '--check', host], app) == ok, (host, name, 'C23')
            # C23 can generate section reorder on the two native hosts as an extension.
            emit = ok or name == 'section-reorder.contract'
            assert accepts([compiler, '--target', host], app) == emit, (host, name, 'generation')
            accepted += ok
    print(f'Contract fixtures passed {len(files)*len(hosts)} checks ({accepted} accepted)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as temp:
        test(args.compiler, args.rust, Path(temp) / 'app.contract')
