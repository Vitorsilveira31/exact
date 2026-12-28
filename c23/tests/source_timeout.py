"""Check the timeout and stream boundaries in contract/cli/tests/it/declared_source.rs."""
from argparse import ArgumentParser
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def main(compiler, rust):
    app = '''api posts:
  url "https://requests.example"
  timeout 20000
  source changes() -> string:
    get "/changes"
component App:
  state latest = ""
  resource event = posts.changes()
  action record():
    latest = event
  view:
    text latest
'''
    with TemporaryDirectory() as tmp:
        source = Path(tmp) / 'app.contract'

        def check(text, expected=0, error=None):
            source.write_text(text)
            if rust:
                reference = subprocess.run([rust, 'check', source], capture_output=True, text=True)
                assert reference.returncode == int(bool(error)), (text, reference)
            result = subprocess.run([compiler, '--web', source], capture_output=True, text=True)
            if error:
                assert result.returncode == 1 and error in result.stderr, result.stderr
                return
            assert result.returncode == 0, result.stderr
            limits = re.findall(r'request_timeout_ms\[EX_SOURCES\]\s*=\s*\{(\d+),?\}', result.stdout)
            assert limits == ([str(expected)] if expected else []), (text, limits)
            assert ('#define EX_TIMEOUTS' in result.stdout) == bool(expected)

        def override(value):
            return app.replace('get "/changes"', f'get "/changes"\n    timeout {value}')

        check(app, 20000)
        default = '  timeout 20000\n'
        bare = app.replace(default, '')
        check(bare)
        for position in ('  url', 'component App'):
            check(bare.replace(position, default + position), 20000)
        check(app.replace('    get', '    timeout 100\n    get'), 100)
        standalone = '''source changes() -> string:
  timeout 5000
  url "https://requests.example/changes"
''' + bare[bare.index('component App'):].replace('posts.changes()', 'changes()')
        check(standalone, 5000)
        check(override('100'), 100)
        check(override('99999999999'), 2147483647)
        check(override('none'))
        for bad in ('99', '0', '1.5', '"20s"', '20 s', '20_001', 'soon', ''):
            check(override(bad), error='whole number of milliseconds')
        check(app.replace('20000', 'none'), error='timeout none')
        check(app.replace('20000', '20000\n  timeout 100'), error='timeout')
        check(override('100\n    timeout 200'), error='duplicate')

        (source.parent / 'app.json').write_text(
            '{"name":"Stream","app":{"id":"dev.exact.stream","name":"Stream"},'
            '"event_streams":{"event":{"on_event":"record"}}}')
        check(app, error='timeout none')
        check(override('none'))
        print("Source timeout defaults, limits, overrides and stream exclusions passed")


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    main(args.compiler, args.rust)
