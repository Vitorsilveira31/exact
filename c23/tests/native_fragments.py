"""Compare native sibling order and text with the original expression fixture."""

import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
fixture = root.parent / 'apps/web-fixture/expr'
data = (fixture / 'rows.json').read_bytes()
rows = json.loads(data, parse_int=lambda value: -0.0 if value == '-0' else int(value))
texts = json.loads((root.parent / 'web/tests/expr-chrome.json').read_bytes())['texts']
assert len(texts) == 636
if sys.argv[1] == '--gtk':
    labels = Path(sys.argv[2]).read_bytes().decode('utf-8').split('\0')
    assert labels == [value for pair in texts.items() for value in pair] + ['']
    print(f'GTK: {len(texts)} mounted IDs and texts match Chromium in sibling order')
    sys.exit(0)

# Keep the order in Chromium's recording, including the nested loops and
# the optional siblings. Each test ID contains the source row's key.
groups = {row['id']: [] for row in rows}
for key, text in texts.items():
    groups[key.split('-')[1]].append((key, text))
assert [pair for group in groups.values() for pair in group] == list(texts.items())


def check(exe, response, order):
    fields = subprocess.check_output([exe], input=response).decode('utf-8').split('\0')
    assert fields.pop() == '' and len(fields) % 3 == 0
    actual = list(zip(fields[::3], fields[1::3], fields[2::3]))
    visits = list(enumerate(order))
    expected = [(str(i), key, text) for i, row in visits + visits[::-1] for key, text in groups[row['id']]]
    assert len(actual) == len(expected), (len(actual), len(expected))
    for i, (found, wanted) in enumerate(zip(actual, expected)):
        assert found == wanted, (i, found, wanted)


cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
with TemporaryDirectory() as tmp:
    work = Path(tmp)
    exe = work / 'check'
    for host in ['linux', 'android', 'macos', 'ios']:
        header = subprocess.check_output([sys.argv[1], '--target', host, fixture / 'app.contract'])
        (work / 'app.h').write_bytes(header)
        subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'tests/native-fragments.c',
                        '-o', exe, '-lm'], check=True)
        check(exe, data, rows)
        check(exe, json.dumps(rows[::-1]).encode(), rows[::-1])
        check(exe, b'[]', [])
        print(f'{host}: {len(texts)} native IDs and texts match Chromium in sibling order, including rebinds')
