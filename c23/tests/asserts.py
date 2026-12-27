"""Check the original pure function assertions, including imported helpers."""

import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

compiler = Path(sys.argv[1]).resolve()
cc = shlex.split(os.environ.get('HOSTCC', 'cc')) + shlex.split(os.environ.get('CFLAGS', '-std=c23'))
base = Path(__file__).resolve().parents[1]


def check(folder, source, count, failed_at=None):
    result = subprocess.run([compiler, '--test-asserts', source], check=True, stdout=subprocess.PIPE)
    (folder / 'app.h').write_bytes(result.stdout)
    exe = folder / 'runner'
    subprocess.run([*cc, '-DEX_TEST', '-I', folder, '-I', base, base / 'exact.c', base / 'headless.c',
                    '-lm', '-o', exe], check=True)
    run = subprocess.run([exe], capture_output=True, text=True)
    failures = int(failed_at is not None)
    expected = f'{count} tests, {failures} failures\n'
    diagnostic = f'{source}:{failed_at}: assertion failed\n' if failed_at else ''
    if run.returncode != failures or run.stdout != expected or run.stderr != diagnostic:
        raise SystemExit(f'Wrong assertions for {source}\n{run.stdout}{run.stderr}')


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    for name, count in [('caltrain', 5), ('shop', 7)]:
        check(folder, base.parent / 'apps' / name / 'app.contract', count)
    entry = folder / 'app.contract'
    entry.write_text('''fn twice(n: number) -> number = n * 2
assert twice(3) === 6
assert twice(4) < 7
assert "x===y" === "x===y"
component App:
  view:
    text "body"
''', encoding='utf8')
    check(folder, entry, 3, 3)
    released = subprocess.check_output([compiler, entry])
    entry.write_text(''.join(line for line in entry.read_text().splitlines(keepends=True)
                             if not line.startswith('assert ')))
    if subprocess.check_output([compiler, entry]) != released:
        raise SystemExit('Assertions affected a shipped header')
print('Caltrain and Shop: 12 function assertions passed. Failure reporting and release isolation passed.')
