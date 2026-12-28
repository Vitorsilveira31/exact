"""Task inputs that change without a commit or retrigger a change task."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from rejections import fixtures


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Tasks","id":"dev.exact.tasks"}}')
    corpus = {code: source for code, source in fixtures() if '  task ' in source}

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

    gate, delay, cycle = 'analyze-task-gate-clock', 'analyze-task-delay-clock', 'analyze-change-cycle'
    for diagnostic in (gate, delay, cycle):
        check(corpus[diagnostic], diagnostic)
    clock = 'fn clock(x: number) -> number = x + performanceNow()\n'
    # The helper may have been emitted before the second use in the task.
    derived = clock + corpus[delay].replace('  action retry:', '  derive now = clock(count)\n  action retry:')
    check(derived.replace('performanceNow(), retry', 'clock(2), retry'), delay)
    check(derived.replace('performanceNow(), retry', 'now, retry'), delay)
    check(derived.replace('key=count', 'key=now').replace('performanceNow(), retry', '100, retry'), gate)
    sample = corpus[delay].replace('count + 1', 'performanceNow()').replace('after(performanceNow()', 'after(count + 10')
    check(sample)
    check(corpus[cycle].replace('k = k + 1', 'mode = Mode.B'))
    pair = """component App:
  state a = 0
  state b = 0
  state c = 0
  derive doubled = a * 2
  action first:
    setB()
  action setB:
    b = a + 1
  task updateB key=doubled:
    change(first)
  task updateA key=b:
    change(second)
  action second:
    a = b + 1
  view:
    text c.toString()
"""
    check(pair, cycle)
    check(pair.replace('a = b + 1', 'c = b + 1'))
    check(pair.replace('key=doubled', 'when a > 0 key=1'), cycle)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler, args.rust, Path(tmp))
