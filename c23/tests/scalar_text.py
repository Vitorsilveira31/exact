"""Check numeric text and button labels against LLP 1259 on each host."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path)
args = parser.parse_args()
cc = shlex.split(os.environ.get('HOSTCC', 'cc')) + shlex.split(os.environ.get('CFLAGS', '-std=c23'))

# Adapt llp1259_scalar_text_coercion to exercise the same state after a tap.
source = '''component App:
  state count = 42
  action inc:
    count = count + 1
  view:
    column:
      h1 count
      text count
      text (count / 8)
      button count press=inc testId="inc"
      button press=inc:
        text count
      button -1.25 press=inc
'''

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    app = work / 'app.contract'
    (work / 'app.json').write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
    exe = work / 'check'

    def generate(body, valid):
        app.write_text(body)
        if args.rust:
            result = subprocess.run([args.rust.resolve(), 'check', host, app], cwd=work, capture_output=True)
            assert result.returncode == (0 if valid else 1), (host, body, result.stderr)
        result = subprocess.run([args.compiler.resolve(), '--target', host, app], capture_output=True)
        assert result.returncode == (0 if valid else 1), (host, body, result.stderr)
        return result.stdout

    for host in ('linux', 'android', 'web'):
        (work / 'app.h').write_bytes(generate(source, True))
        subprocess.run([*cc, '-I', tmp, root / 'exact.c', root / 'headless.c', '-o', exe, '-lm'], check=True)
        for count, command in [(42, []), (43, ['tap', 'inc'])]:
            lines = subprocess.check_output([exe, *command], text=True).splitlines()
            labels = [line.split('] ', 1)[1] for line in lines if '] ' in line and not line.endswith('] ')]
            assert labels == [str(count), str(count), str(count / 8), str(count), str(count), '-1.25'], lines
        for value in ['true', '[1, 2]', 'parseId<Item>("007")', 'parseId<Item, number>(7)']:
            carrier = ', number' if 'number' in value else ''
            decl = f'type Item = {{ id: Id<Item{carrier}> }}\n' if value.startswith('parseId') else ''
            base = decl + f'component App:\n  state value = {value}\n  view:\n    '
            for label in ('text value', 'button value'):
                generate(base + label + '\n', False)
            if decl:
                generate(base + 'text formatId(value)\n', True)
    print('Numeric text and button labels passed on Linux, Android and Web models')
