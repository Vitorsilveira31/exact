"""Check action recursion after resolving names in each component."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from rejections import fixtures


direct, = (source for name, source in fixtures() if name == 'syntax-call-cycle')
chain = """component App
  state n = 0
  action start
    left(1)
    right(2)
  action left(x: number)
    finish(x)
  action right(y: number)
    finish(y)
  action finish(z: number)
    n = z
  view
    button press=start
      text n.toString()
"""
callback = """component App
  state n = 0
  action go
    n = 1
  view
    column
      Child(done=go)
      Child(done=go)

component Child
  props
    done: action
  action go
    done()
  view
    button press=go
      text "Go"
"""


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Calls","id":"dev.exact.calls"}}')
    cases = [
        (direct, 5),
        (chain.replace('n = z', 'start()'), 11),
        (chain.replace('finish(y)', 'right(y)').replace('    right(2)\n', ''), 8),
        (callback.replace('    done()', '    go()'), 14),
        (chain, None),
        (callback, None),
    ]
    for host in ('web', 'linux', 'android'):
        for source, line in cases:
            cycle = line is not None
            app.write_text(source)
            if rust:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(cycle), (host, source, ref)
                if cycle:
                    assert b'syntax-call-cycle' in ref.stdout + ref.stderr, ref
            for mode in ('--check', '--target'):
                result = subprocess.run([compiler, mode, host, app],
                                        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
                assert result.returncode == int(cycle), (source, result)
                if cycle:
                    assert f':{line}: [syntax-call-cycle]'.encode() in result.stderr, result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler, args.rust, Path(tmp))
