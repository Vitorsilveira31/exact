"""Run the same Notebook writes and row assertions on C23 and optionally Rust."""
import argparse
import ctypes as c
import json
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
notebook = root.parent / 'apps/notes/fixtures/local/app.contract'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path, help='run the same actions via exact test --target linux')
args = parser.parse_args()

# Only add generates a 32-digit key. put accepts caller-supplied strings.
sample = ('sample', 'Zulu', 10)
empty = ('', 'Beta', 2)
unicode = ('💙/chá', 'Alpha', 2)
renamed = ('sample', 'Alpha', 10)
moved = ('', 'Beta', 12)
steps = [
    ('removed = notes.remove("sample")', ()),
    ('patched = notes.set("sample", title="missing")', ()),
    ('notes.put(Note(updatedAt=10, title="Zulu", id="sample"))', (sample,)),
    ('notes.put(Note(id="", title="Beta", updatedAt=2))', (sample, empty)),
    ('notes.put(Note(id="💙/chá", title="Alpha", updatedAt=2))', (sample, empty, unicode)),
    ('notes.set("sample", title="Alpha")', (renamed, empty, unicode)),
    ('notes.set("", updatedAt=12)', (renamed, moved, unicode)),
    ('notes.remove("💙/chá")', (renamed, moved)),
    ('notes.remove("")', (renamed,)),
    ('notes.remove("sample")', ()),
]


def contract(order, writes):
    # Retain the original schema, collection and virtualized list. Replace
    # interactive editing with one button per write and expose the row index.
    app = notebook.read_text()
    header = app[:app.index('type Clock')].replace('updatedAt desc', order)
    window = app[app.index('      list '):app.index('            button press=open')]
    actions = ''
    receipts = []
    for i, (write, _) in enumerate(writes):
        if write.startswith('notes.'):
            write = f'write{i} = {write}'
        receipt = write.split(' = ')[0]
        receipts.append(f'pending({receipt})')
        actions += f'  action step{i}:\n    write {write}\n'
    buttons = ''.join(f'      button "{i}" testId="b{i}" press=step{i}\n' for i in range(len(writes)))
    return (header + 'component Notebook:\n  derive loading = pending(notes)\n'
            + '  derive writing = ' + ' || '.join(receipts) + '\n'
            + actions + '  view:\n    column:\n' + buttons
            + '      text `${failed(patched)}|${failed(removed)}` testId="errors"\n'
            + '      text failed(oversize).toString() testId="oversize"\n'
            + window.replace('for n in notes:', 'for n, i in notes:')
            + '            text `${n.id}|${n.title}|${n.updatedAt}` testId=`item-${i}`\n'
            + '            text `Position ${i}: ${n.title}` testId=`position-${i}`\n')


def model(work):
    result = subprocess.run([args.compiler, '--target', 'linux', work / 'app.contract'],
                            stdout=subprocess.PIPE, check=True)
    (work / 'app.h').write_bytes(result.stdout)
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
    lib = work / 'model.so'
    subprocess.run([*cc, '-shared', '-fPIC', '-I', root, '-I', work, root / 'exact.c', '-o', lib, '-lm'],
                   check=True)
    ex = c.CDLL(str(lib))
    ex.ex_init.restype = None
    ex.ex_origin_open.argtypes = [c.c_char_p, c.c_int, c.c_double]
    ex.ex_origin_stage.argtypes = [c.c_char_p]
    for fn in [ex.ex_origin_stage, ex.ex_id, ex.ex_text, ex.ex_list_key]:
        fn.restype = c.c_char_p
    return ex


def replay(work, order, limit):
    # 1024 bytes less the order prefix, tags, scalar and string terminators
    # in store/collection-api/src/descriptor.rs. Measure UTF-8, not characters.
    key = 'á' + 'x' * (limit - 2)
    at_limit = ((key, 'one', 1),)
    writes = steps + [
        (f'notes.put(Note(id="{key}", title="one", updatedAt=1))', at_limit),
        (f'oversize = notes.put(Note(id="{key}x", title="one", updatedAt=1))', at_limit),
    ]
    manifest = json.loads(notebook.with_suffix('.json').read_text())
    manifest['host']['linux'] = {}
    (work / 'app.json').write_text(json.dumps(manifest))
    (work / 'app.contract').write_text(contract(order, writes))
    ex = model(work)

    def find(name):
        for i in range(ex.ex_count()):
            if ex.ex_visible(i) and ex.ex_id(i) == name.encode():
                return i
        raise AssertionError(f'{order}: missing {name}')

    def restore(data):
        ex.ex_init()
        assert ex.ex_origin_open(data, len(data or b''), 1700000000000.)

    def rows(expected, assertions):
        node = find('notes')
        assert ex.ex_list_count(node) == len(expected)
        for index, (key, label, number) in enumerate(expected):
            assert ex.ex_list_key(node, index).decode() == key
            assert ex.ex_list_bind(node, index)
            text = f'{key}|{label}|{number}'
            assert ex.ex_text(find(f'item-{index}')).decode() == text
            assertions.append(f'  expect text "item-{index}" == "{text}"')
        assert ex.ex_list_bind(node, -1)
        assertions.append(f'  expect tree missing "item-{len(expected)}"')

    # The Rust session loads the collection asynchronously on each reload.
    loaded = '  clock until state loading == false within 5000'
    tests = ['test "Writes and ordering":', loaded]
    restore(None)
    field = ['id', 'title', 'updatedAt'].index(order.split()[0])
    for i, (write, state) in enumerate(writes):
        tests += [f'  tap "b{i}"', '  clock until state writing == false within 5000',
                  '  clock data', '  clock settle']
        assert ex.ex_press(find(f'b{i}')) and ex.ex_origin_pending(), write
        data = ex.ex_origin_stage(None)
        assert (data is None) == (i == 1 or i == len(writes) - 1), write
        assert ex.ex_origin_finish(int(data is not None)) and not ex.ex_origin_pending()
        if i < 2:
            errors = 'true|false' if i else 'false|false'
            assert ex.ex_text(find('errors')).decode() == errors
            tests.append(f'  expect text "errors" == "{errors}"')
        if i == len(writes) - 1:
            assert ex.ex_text(find('oversize')) == b'true'
            tests.append('  expect text "oversize" == "true"')
        # The tie-break remains ascending even for a descending order.
        expected = sorted(sorted(state), key=lambda row: row[field], reverse=order.endswith('desc'))
        if data is not None:
            rows(expected, [])
            restore(data)
            tests += ['  reload', loaded]
        rows(expected, tests)
    if args.rust:
        test = work / 'app.test.contract'
        test.write_text('\n'.join(tests) + '\n')
        subprocess.run([args.rust.resolve(), 'test', test, '--target', 'linux'], cwd=work, check=True)

    if order == 'updatedAt desc':
        # C23 labels hold 1023 bytes. Inserting one newer note moves an
        # untouched title from index 9 to 10. Never persist an unreadable row.
        for fits in (False, True):
            title = 'x' * (1023 - len('Position 9: ') - int(fits))
            seed = [dict(id=f'k{i}', title=title if i == 9 else 'one', updatedAt=-i)
                    for i in range(10)]
            original = json.dumps(dict(version=1, collection='notes', rows=seed)).encode()
            restore(original)
            assert ex.ex_press(find('b2')) and ex.ex_origin_pending()
            data = ex.ex_origin_stage(None)
            assert (data is not None) == fits, 'inserting one row changed another label width'
            assert ex.ex_origin_finish(int(fits)) and not ex.ex_origin_pending()
            index = 10 if fits else 9
            for reload in (False, True):
                if reload:
                    restore(data if fits else original)
                node = find('notes')
                assert ex.ex_list_count(node) == index + 1
                assert ex.ex_list_bind(node, index)
                assert ex.ex_text(find(f'position-{index}')) == f'Position {index}: {title}'.encode()
                assert ex.ex_list_bind(node, -1)


with TemporaryDirectory() as tmp:
    for order, limit in [('updatedAt desc', 993), ('title desc', 996), ('id', 499)]:
        work = Path(tmp) / order.split()[0]
        work.mkdir()
        replay(work, order, limit)
    print('Notebook keys passed put, partial updates, removals, missing rows, three orders and replay')
