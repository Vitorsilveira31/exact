"""Check the engine's list callbacks on the original empty slots and populated slots."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
original = root.parent / 'engine/core-eval/tests/native_lists/app.contract'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path)
args = parser.parse_args()
cc = shlex.split(os.environ.get('HOSTCC', 'cc')) + shlex.split(os.environ.get('CFLAGS', '-std=c23'))

# Both outcomes of step, an out-of-range flag, a false flag, a nested record
# equal to the first dot and a different record.
dots = ['Dot(id=1, x=3, y=60, vx=-2, vy=0)', 'Dot(id=2, x=97, y=12, vx=2, vy=3)',
        'Dot(id=3, x=24, y=24, vx=0, vy=4)']
values = {
    'dots: Dot[64]': ', '.join(dots),
    'tags: Tag[8]': f'Tag(dot={dots[0]}, name="one", on=true), Tag(dot={dots[1]}, name="two", on=false)',
    'lit: bool[8]': 'true, false, false',
    'hits: number[64]': '0, 1, -1',
}
observations = '''  derive positions = moved.map(b => `${b.x}:${b.vx}`).join(",")
  derive selected = struck.map(b => b.id).join(",")
  derive inverted = turned.map(b => b.vy).join(",")
  derive flags = flipped.map(t => `${t.name}:${t.on}`).join(",")
  derive visible = even.map(t => t.name).join(",")
  derive alone = lone.map(b => b.id).join(",")
'''
checks = '''test "record callbacks":
  expect state positions == "5:12,95:-2,24:0"
  expect state selected == "2,3"
  expect state cells == [0, -1, -1]
  expect state short == [0]
  expect state inverted == "0,-3,4"
  expect state flags == "one:false,two:true"
  expect state visible == "one,two"
  expect state alone == "2"
  expect state sizes == [58, 100, 34]
'''

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    exe = work / 'check'
    header = work / 'app.h'

    def generate(app, *flags):
        header.write_bytes(subprocess.check_output([args.compiler, *flags, app]))
        mode = [] if app == original else ['-DEX_TEST']
        subprocess.run([*cc, '-I', tmp, *mode, root / 'exact.c', root / 'headless.c',
                        '-o', exe, '-lm'], check=True)
        return subprocess.check_output([exe], text=True)

    assert generate(original, '--web').strip() == 'text [] 0 0 0 0 0 0 0 0'
    source = original.read_text()
    invalid = work / 'invalid.contract'
    true_arm = next(line for line in source.splitlines() if 'vx=cos(' in line)
    for old, new, message in [('cell(b, lit)', 'cell(b, hits)', 'type mismatch'),
                              ('  else:', '', "expected 'else'"),
                              (true_arm, '    42', 'type mismatch')]:
        assert source.count(old) == 1
        invalid.write_text(source.replace(old, new))
        result = subprocess.run([args.compiler, '--web', invalid], capture_output=True, text=True)
        assert result.returncode == 1 and message in result.stderr, result.stderr

    for field, value in values.items():
        old = f'state {field} = []'
        assert source.count(old) == 1
        source = source.replace(old, f'state {field} = [{value}]')
    source = source.replace('  view:', observations + '  view:')
    if args.rust:
        (work / 'app.contract').write_text(source)
        (work / 'app.test.contract').write_text(checks)
        result = subprocess.check_output([args.rust.resolve(), 'test', 'app.test.contract'], cwd=work, text=True)
        assert '1 tests, 0 failed' in result.splitlines(), result
    seeded = work / 'slots.contract'
    seeded.write_text(source + '\n' + checks)
    assert generate(seeded).strip() == '1 tests, 0 failures'
    print('Native list callbacks passed on empty and populated inputs')
