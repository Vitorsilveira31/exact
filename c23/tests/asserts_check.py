"""Differential checks of top-level scalar assertions and their release isolation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from rejections import fixtures


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Assertions","id":"dev.exact.asserts"}}')
    bad = next(source for code, source in fixtures() if code == 'assert-failed')
    base = bad.split('\n', 1)[1]

    def check(source, diagnostic=''):
        app.write_text(source)
        for host in ('web', 'linux', 'android'):
            if rust:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(bool(diagnostic)), (source, ref)
                assert diagnostic.encode() in ref.stdout + ref.stderr, ref
            result = subprocess.run([compiler, '--check', host, app], capture_output=True)
            assert result.returncode == int(bool(diagnostic)), (source, result)
            assert not result.stdout and diagnostic.encode() in result.stderr, result

    check(bad, 'assert-failed')
    functions = 'fn double(n: number) -> number = n * 2\n'
    check(functions + 'assert double(21) === 99\n' + base, 'assert-failed')
    check('assert (0 / 0) === (0 / 0)\n' + base, 'assert-failed')
    check('assert "a" === "b"\n' + base, 'assert-failed')
    check('assert 2 + 3 * 5 < 17\n' + base, 'assert-failed')
    check('assert !(true && !false)\n' + base, 'assert-failed')
    check(functions + '''assert double(double(4)) === 16
assert 2 + 2 === 4
assert 1 + 2 * 3 === 7
assert (1 + 2) * 3 === 9
assert -1 / 0 < 0
assert 1 / 0 === 2 / 0
assert 0 / 0 != 0 / 0
assert true == true || true == false
assert (1 == 1 && 2 == 2) === true
assert "x===y" === "x===y"
assert (false ? 3 : 2) === 2
''' + base)
    for op in ('and', 'or'):
        check(base.replace('  view:', f'  derive flag = true {op} false\n  view:'),
              'syntax-legacy-boolean-op')
    for host in ('web', 'linux', 'android'):
        def header(source):
            app.write_text(source)
            return subprocess.check_output([compiler, '--target', host, app])
        assert header(bad) == header(base)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler, args.rust, Path(tmp))
