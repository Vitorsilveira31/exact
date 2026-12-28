"""Replay the unmodified put and set collection examples on the Linux model."""

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
corpus = root.parent / 'contract/corpus'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path, help='also check both examples with Exact')
args = parser.parse_args()
cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))


def replay(exe):
    # The first key sorts last. Replacing its title must keep its identity,
    # and removing the other note must leave exactly one reachable record.
    alpha, beta = 'f' * 32, '0' * 32
    # A key previously supplied by put may have a different form than
    # the keys the host generates for add.
    key = 'entry/custom'
    seed = {'version': 1, 'collection': 'notes', 'rows': [{'id': key, 'title': 'alpha'}]}
    expected = [{alpha: 'alpha'}, {alpha: 'alpha', beta: 'beta'},
                {alpha: 'alpha two', beta: 'beta'}, {alpha: 'alpha two'}, {},
                {key: 'alpha two'}, {}]
    stages = subprocess.check_output([exe, json.dumps(seed)]).split(b'\0')
    assert stages.pop() == b'' and len(stages) == len(expected)
    for stage, notes in zip(stages, expected):
        data = json.loads(stage)
        assert data['version'] == 1 and data['collection'] == 'notes'
        rows = data['rows']
        assert len(rows) == len(notes) and all(set(row) == {'id', 'title'} for row in rows), data
        assert {row['id']: row['title'] for row in rows} == notes, data


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    source = work / 'app.contract'
    (work / 'app.json').write_text('{"app":{"id":"dev.exact.notes","name":"Notes"}}\n')
    exe = work / 'check'
    for name in ['origin-collection.contract', 'origin-collection-set.contract']:
        source.write_bytes((corpus / name).read_bytes())
        if args.rust:
            subprocess.run([args.rust.resolve(), 'check', 'linux', source],
                           cwd=work, stdout=subprocess.DEVNULL, check=True)
        header = subprocess.check_output([args.compiler, '--target', 'linux', source])
        (work / 'app.h').write_bytes(header)
        subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'tests/origin-corpus.c',
                        '-o', exe, '-lm'], check=True)
        replay(exe)
        print(f'{name} passed Linux add, order, replacement, removal, labels and replay')
