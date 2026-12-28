"""Exercise the original Linux Notebook model with a host-controlled write acknowledgement."""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
app = root.parent / 'apps/notes/fixtures/local/app.contract'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path, help='also check the source and refusals with Exact')
args = parser.parse_args()


def check(source, accepted):
    if args.rust:
        reference = subprocess.run([args.rust.resolve(), 'check', 'linux', source],
                                   cwd=source.parent, capture_output=True)
        assert reference.returncode == int(not accepted), reference.stderr
    result = subprocess.run([args.compiler, '--target', 'linux', source], capture_output=True)
    assert result.returncode == int(not accepted), (source.read_text(), result.stderr)
    return result.stdout


def refusals(work):
    original = app.read_text()
    source = work / 'app.contract'
    (work / 'app.json').write_bytes(app.with_suffix('.json').read_bytes())
    order = 'order (updatedAt desc)'
    for before, after in [
        (order, order + '\n  partition account keep-sealed'),
        (order, 'order (missing desc)'),
        ('notes.add(', 'missing.add('),
        ('notes.add(', 'notes.unknown('),
        ('notes.add(Note(title=', 'notes.add(Note(id=opened, title='),
        ('notes.put(Note(id=opened, ', 'notes.put(Note('),
        ('id=opened, title=title', 'id=42, title=title'),
        ('title=draft,', 'title=42,'),
        ('for n in notes:', 'for n in notes key=n.id:'),
        ('virtualized=true', 'virtualized=false'),
        ('estimated-item-height=48', 'estimated-item-height=0'),
        ('estimated-item-height=48', ''),
        ('height=384 ', ''),
        ('  derive addWhy', '  derive size = notes.length\n  derive addWhy'),
        ('notes.put(Note(id=opened, title=title, updatedAt=(wall.epochAtZero + performanceNow())))',
         'notes.set(opened)'),
        ('notes.put(Note(id=opened, title=title, updatedAt=(wall.epochAtZero + performanceNow())))',
         'notes.set(opened, id="other")'),
        ('  action done:', '  action tooMany:\n' + '    write notes.remove(opened)\n' * 9 + '  action done:'),
    ]:
        assert original.count(before) == 1, before
        source.write_text(original.replace(before, after))
        check(source, False)
    # The eight-write bound is per path. Both arms can reach it.
    writes = '      write notes.remove(opened)\n' * 8
    body = '  action many:\n    if opened == "":\n' + writes + '    else:\n' + writes
    source.write_text(original.replace('  action done:', body + '  action done:'))
    check(source, True)
    # Calls count against the caller, even across a forward declaration.
    four = '  action four:\n' + '    write notes.remove(opened)\n' * 4
    call = '  action batch:\n    four()\n    four()\n'
    for extra in ['', '    write notes.remove(opened)\n']:
        body = call + extra + four + '  action done:'
        source.write_text(original.replace('  action done:', body))
        check(source, not extra)


def ascending_variant(work):
    # Keep the original actions and controls, but rename the component,
    # collection, type and all stored fields, then reverse the order.
    text = app.read_text().replace('component Notebook:', 'component Ledger:')
    for old, new in [('notes', 'entries'), ('Note', 'Entry'), ('id', 'uid'), ('updatedAt', 'rank')]:
        text = re.sub(r'\b' + old + r'\b', new, text)
    for old, new in [('title: string', 'summary: string'), ('title=draft', 'summary=draft'),
                     ('title=title', 'summary=title'), ('n.title', 'n.summary'), ('rank desc', 'rank asc')]:
        text = text.replace(old, new)
    source = work / 'app.contract'
    for key in ['id', 'uid']:
        source.write_text(text.replace('  action open(n:', f'    write entries.remove(added.{key})\n  action open(n:'))
        check(source, key == 'id')
    source.write_text(text)
    return source


def packed(rows):
    data = {'version': 1, 'collection': 'notes', 'rows': rows}
    return json.dumps(data, separators=(',', ':')).encode()


def image(count, size=None):
    rows = [{'id': f'{i:032x}', 'title': '', 'updatedAt': i} for i in range(count)]
    rows[0]['title'] = 'Oldest note to be replaced'
    if size:
        width, extra = divmod(size - len(packed(rows)), count - 1)
        for i, row in enumerate(rows[1:]):
            row['title'] = 'x' * (width + (i < extra))
        assert len(packed(rows)) == size
    return packed(rows)


def malformed():
    yield from ['', '{', '[]', '{}']
    data = {'version': 1, 'collection': 'notes', 'rows': []}
    for field, value in [('version', 2), ('version', '1'), ('collection', 'other'),
                         ('collection', 1), ('rows', {})]:
        yield json.dumps({**data, field: value})
    row = {'id': 'a' * 32, 'title': 'Test', 'updatedAt': 0}
    yield packed([row]).replace(b'Test', b'\xff')
    yield packed([{**row, 'title': 'x' * 1023}])
    yield packed([{**row, 'title': 'x' * 4096}])
    yield image(513)
    for field, value in [('title', 1), ('id', 7), ('updatedAt', '1'), ('updatedAt', True)]:
        yield json.dumps({**data, 'rows': [{**row, field: value}]})
    for rows in [[row, row], [{'id': row['id'], 'updatedAt': 0}], [None]]:
        yield json.dumps({**data, 'rows': rows})


cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))


def replay(work, source, invalid):
    (work / 'app.h').write_bytes(check(source, True))
    exe = work / 'check'
    subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'tests/native-origin.c',
                    '-o', exe, '-lm'], check=True)
    title = 'Cedar "verde" \\ chá\n🌿'
    if source == app:
        collection, fields = 'notes', ('id', 'title', 'updatedAt')
        command = [exe, title, *invalid]
    else:
        collection, fields = 'entries', ('uid', 'summary', 'rank')
        command = [exe, '--ascending', title]
    result = subprocess.run(command, stdout=subprocess.PIPE)
    assert result.returncode == 0, result.returncode
    stages = result.stdout.split(b'\0')
    writes = [('a', 'Olive', 100), ('b', 'Birch', 200), ('a', title, 400), ('c', '', 600)]
    assert len(stages) == len(writes) + 1 and stages[-1] == b''
    expected = {}
    uid, label, order = fields
    for stage, (key, text, elapsed) in zip(stages, writes):
        data = json.loads(stage)
        assert data['version'] == 1 and data['collection'] == collection
        expected[key * 32] = (text, 1_700_000_000_000 + elapsed)
        assert len(data['rows']) == len(expected)
        assert {r[uid]: (r[label], r[order]) for r in data['rows']} == expected, data
    return exe


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    invalid = list(malformed())
    exe = replay(work, app, invalid)
    for count, size in [(512, None), (300, 262144 - 1)]:
        subprocess.run([exe, '--capacity', str(count)], input=image(count, size), check=True)
    refusals(work)
    replay(work, ascending_variant(work), [])
    print(f'Linux Notebook passed both orders, writes, limits, replay and {len(invalid)} malformed snapshots')
