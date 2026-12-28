"""Check bounds, drag and drop keys, and launch-time resource identity."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from rejections import fixtures


def cases():
    all_hosts = ('web', 'linux', 'android')
    android = ('android',)
    upstream = Path(__file__).resolve().parents[2] / 'contract/tests/fixtures'
    section = (upstream / 'section-reorder.contract').read_text()
    yield ('web',), None, section
    yield ('android', 'linux'), 'lower-reorder-collection', section
    for code, source in fixtures():
        if code == 'lower-reorder-collection':
            yield android, code, source
            yield android, None, source.replace('height=300', 'height=300 virtualized=true')
            for layout in ('display="flex" flex-wrap="wrap"', 'display="grid" grid-template-columns="40px 40px"'):
                yield android, None, source.replace('height=300', 'height=300 ' + layout).replace(
                    'row:', 'row width=40 height=40:')
        if code == 'lower-reorder-key':
            yield all_hosts, code, source
            yield all_hosts, None, source.replace('[1, 2, 3]', '["1", "2", "3"]')
        if code == 'lower-collection-unbounded':
            yield android, code, source
            for style in ('height="auto"', 'flex="0 0 auto"', 'flex="none"', 'flex="0 0 0%"',
                          'flex=0.0', 'flex-grow=0', 'flex-grow=1 flex=0'):
                yield android, code, source.replace('flex=0', style)
            for style in ('height=240', 'flex=1', 'max-height=240', 'height=0', 'flex="0 0 0px"',
                          'flex=0 flex-grow=1', 'height=bound', 'max-height="none"'):
                yield android, None, source.replace('flex=0', style)
        if code == 'lower-resource-keep-identity':
            yield all_hosts, code, source
            yield all_hosts, code, source.replace('  resource note', '  derive key = draft\n  resource note').replace(
                'oneNote(draft)', 'oneNote(key)')
            yield all_hosts, code, source.replace('oneNote(draft)', 'oneNote("1") when draft == "1"')
            yield all_hosts, None, source.replace('oneNote(draft)', 'oneNote("1")')
            yield all_hosts, None, source.replace(' keep', '')
            previous = '  resource origin = oneNote(draft) as shape Note\n  resource note'
            yield all_hosts, None, source.replace('oneNote(draft)', 'oneNote("1")').replace(
                '  resource note', previous)
            yield all_hosts, code, source.replace('oneNote(draft)', 'oneNote(origin.title)').replace(
                '  resource note', previous)


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Lists","id":"dev.exact.lists"}}')
    for hosts, code, source in cases():
        app.write_text(source)
        for host in hosts:
            if rust:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(bool(code)), (host, source, ref)
                if code:
                    assert code.encode() in ref.stdout + ref.stderr, (host, source, ref)
            result = subprocess.run([compiler, '--check', host, app], capture_output=True)
            assert result.returncode == int(bool(code)), (host, source, result)
            if code:
                assert f'[{code}]'.encode() in result.stderr, (host, source, result)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler.resolve(), args.rust, Path(tmp))
