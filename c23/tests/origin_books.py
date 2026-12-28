"""Replay the Books example and two atomic action variants on the Linux model."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
page = (root.parent / 'docs/site/pages/data.md').read_text().split('## Keep records in a collection', 1)[1]
manifest = page.split('```json app.json\n', 1)[1].split('```', 1)[0]
books = page.split('```contract\n', 1)[1].split('```', 1)[0]
actions = '''  action pair:
    write firstBook = books.add(Book(title="Alpha", read=false, addedAt=100))
    write secondBook = books.add(Book(title="Beta", read=false, addedAt=200))
    write marked = books.set(firstBook.id, read=true)
    lastAdded = secondBook.id
  action broken:
    write trial = books.add(Book(title="Gamma", read=false, addedAt=300))
    write retitled = books.set(lastAdded, title="Changed")
    write missing = books.set("not-a-book", read=true)
'''
controls = '''      button "Pair" press=pair
      button "Invalid" press=broken
      text lastAdded testId="last"
      if pending(firstBook) && pending(secondBook) && pending(marked):
        text "Saving pair" testId="pair-pending"
      if pending(trial) && pending(retitled) && pending(missing):
        text "Saving changes" testId="broken-pending"
      if failed(trial) && failed(retitled) && failed(missing):
        text "Changes refused" testId="broken-failed"
'''
variant = books.replace('  view:\n', actions + '  view:\n')
variant = variant.replace('      if failed(books):', controls + '      if failed(books):')
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path, help='also check both sources with Exact')
parser.add_argument('--gtk-header', type=Path, help='generate the original Books header for GTK only')
args = parser.parse_args()
cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))


def expected(batch):
    epoch = 1_700_000_000_000
    if batch:
        # The missing key rejects the whole second action. Its generated
        # key c was drawn, but none of that action reached the store.
        pair = {'a': ('Alpha', True, 100), 'b': ('Beta', False, 200)}
        return [pair, {**pair, 'd': ('Delta', False, epoch + 300)}]
    red = ('Red', False, epoch + 100)
    blue = ('Blue', False, epoch + 200)
    read = ('Red', True, epoch + 100)
    renamed = ('Green', True, epoch + 100)
    return [{'a': red}, {'a': red, 'b': blue}, {'a': read, 'b': blue},
            {'a': renamed, 'b': blue}, {'a': renamed}, {}]


def replay(exe, batch):
    stages = subprocess.check_output([exe, 'batch' if batch else 'original']).split(b'\0')
    writes = expected(batch)
    assert stages.pop() == b'' and len(stages) == len(writes)
    for stage, snapshot in zip(stages, writes):
        data = json.loads(stage)
        assert data['collection'] == 'books' and data['version'] == 1
        rows = data['rows']
        assert len(rows) == len(snapshot) and all(type(row['read']) is bool for row in rows)
        actual = {r['id']: (r['title'], r['read'], r['addedAt']) for r in rows}
        assert actual == {key * 32: values for key, values in snapshot.items()}, data


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    source = work / 'app.contract'
    (work / 'app.json').write_text(manifest)
    exe = work / 'check'
    for body in [books, variant]:
        source.write_text(body)
        if args.rust:
            subprocess.run([args.rust.resolve(), 'check', 'linux', source],
                           cwd=work, stdout=subprocess.DEVNULL, check=True)
        header = subprocess.check_output([args.compiler, '--target', 'linux', source])
        if args.gtk_header:
            args.gtk_header.write_bytes(header)
            raise SystemExit(0)
        (work / 'app.h').write_bytes(header)
        subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'tests/origin-books.c',
                        '-o', exe, '-lm'], check=True)
        replay(exe, body == variant)
print('Linux Books passed generated IDs, edits, ordered rows, atomic writes, rollback and replay')
