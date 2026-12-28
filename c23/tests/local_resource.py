"""Compare Linux local v1 admission with Exact, using copies of the original Notes app."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


fixture = Path(__file__).resolve().parents[2] / 'apps/notes'
source = (fixture / 'app.contract').read_text()
manifest = json.loads((fixture / 'app.json').read_text())
local = manifest['host']['linux']['local']
seed = (fixture / local['seed']).read_bytes()
base = local['url']


def binding(value=local, **updates):
    return dict(manifest, host={'linux': {'local': dict(value, **updates) if updates else value}})


def cases():
    yield 'original', True, {}
    # No name/path matching. Preserve the original JSON bytes, including
    # harmless syntax that would be dangerous in an unescaped C literal.
    url = 'https://catalog.example:8443/items%20here'
    meta = dict(binding(url=url), app={'name': 'Libros', 'id': 'org.example.books-2'})
    renamed = source.replace(base, url).replace('allNotes', 'catalog').replace('oneNote', 'item')
    rows = [{'title': '"} \\\\ #error 100% café 東京 🐝\t', 'id': 4294967295}, {'id': 3, 'title': ''}]
    yield 'renamed', True, dict(body=renamed, meta=meta, data=json.dumps(rows, ensure_ascii=False).encode())
    yield 'escaped fields', True, dict(data=br'[{"\u0069d" : 2, "title": "\ud83d\udc1d"}]',
                                      meta=json.dumps(manifest).replace('"version"', r'"v\u0065rsion"'))
    yield 'internal link', True, dict(meta=binding(seed='alias.json'))
    yield 'relative path', True, dict(meta=binding(seed='data/../data/notes.json'))
    yield 'reused source', True, dict(body=source.replace('  resource list',
          '  resource more = allNotes() as shape Note[] else empty()\n  resource list'))
    spare = source.replace('source allNotes', 'source extra() -> Note[]:\n  url "https://example.org/"\n\nsource allNotes')
    yield 'unused source', True, dict(body=spare)
    yield 'extra source', False, dict(body=spare.replace('  resource list',
          '  resource more = extra() as shape Note[] else empty()\n  resource list'))
    yield 'missing patch', False, dict(body=source.replace('send saved = rename(openId, title)', 'refresh list'))
    yield 'local URI only', True, dict(meta=binding(url=base.replace('.example', '.example:99999')),
                                       body=source.replace('.example', '.example:99999'))
    yield 'patch instead of post', False, dict(body=source.replace('"PATCH"', '"POST"'))
    yield 'missing JSON', False, dict(body=source.replace('  body json\n', ''))
    yield 'wrong parameter order', False, dict(body=source.replace('id: Id<Note, string>, title: string',
          'title: string, id: Id<Note, string>').replace('rename(openId, title)', 'rename(title, openId)'))
    yield 'wrong parameter name', False, dict(body=source.replace(', title: string) -> Note:', ', label: string) -> Note:'))
    for h in ['"Content-Type" "application/json"', '"Accept" "application/json"', '"X-Other" "ok"']:
        yield h, False, dict(body=source.replace('  body json', f'  body json\n  header {h}'))
    yield 'mismatched URL', False, dict(meta=binding(url=base+'2'))
    yield 'wrong item path', False, dict(body=source.replace('/{id}', '/items/{id}', 1))
    for url in [base+'/', base+'#frag', 'http://127.0.0.1:9999/notes']:
        yield url, False, dict(meta=binding(url=url), body=source.replace(base, url))
    for name in ('missing.json', '../notes-other/data.json', 'outside.json', 'outside/data.json', 'data'):
        yield name, False, dict(meta=binding(seed=name))
    for setting in [None, 1, {}, dict(local, extra=0), dict(local, url=None), dict(local, seed=1),
                    dict(local, version=2), dict(local, version=True), dict(local, version=1.0)]:
        yield str(setting), False, dict(meta=binding(setting))
    for app in [{}, {'name': 'Notes'}, {'id': 'org.test'}, {'name': 'Wrong\nName', 'id': 'org.test'}]:
        yield str(app), False, dict(meta=dict(manifest, app=app))
    for app_id in ['invalid', 'org.Name', 'org..name', '../test', 'com.exact.2bad']:
        yield app_id, False, dict(meta=dict(manifest, app=dict(manifest['app'], id=app_id)))
    for bad in [[], {}, [0], [{'id': 1}], [{'title': 'a'}], [{'id': 1, 'title': 'a', 'extra': 0}],
                [{'id': 1, 'title': 'a'}, {'id': 1, 'title': 'b'}]]:
        yield str(bad), False, dict(data=json.dumps(bad).encode())
    for key in [0, -1, 1.0, 1.5, 4294967296, '2', True, None]:
        yield repr(key), False, dict(data=json.dumps([{'id': key, 'title': 'X'}]).encode())
    for title in [None, 1, True, '\0', 'a\nb', 'a\rb']:
        yield repr(title), False, dict(data=json.dumps([{'id': 1, 'title': title}]).encode())
    for data in [b'', b'[', b'[{"id":1e0,"title":"x"}]', b'[{"id":1,"id":2,"title":"x"}]',
                 b'[{"id":1,"title":"\xff"}]', b'[{"id":1,"title":"x"}]0']:
        yield repr(data), False, dict(data=data)


def macros(header, meta, data):
    config = header.split(b'#ifndef EX_CONFIG\n')[0]
    assert b'#define EX_LOCAL_RESOURCE 1\n' in config
    assert b'#define EX_SAMPLE_' not in header
    if isinstance(meta, str):
        meta = json.loads(meta)
    for key, expected in [('SEED', data), ('APP_ID', meta['app']['id'].encode()),
                          ('URL', meta['host']['linux']['local']['url'].encode())]:
        line = re.search(rb'^#define EX_LOCAL_' + key.encode() + rb' "((?:[ -!#-\[\]-~]|\\[0-7]{3})*)"$', config, re.M)
        assert line, key
        decoded = re.sub(rb'\\([0-7]{3})', lambda m: bytes([int(m[1], 8)]), line[1])
        assert decoded == expected, key


def test(work, compiler, rust):
    # Deliberately a prefix of the outside directory name.
    home = work / 'notes'
    outside = work / 'notes-other'
    outside.mkdir()
    (outside / 'data.json').write_bytes(seed)
    (home / 'data').mkdir(parents=True)
    (home / 'alias.json').symlink_to('data/notes.json')
    (home / 'outside.json').symlink_to(outside / 'data.json')
    (home / 'outside').symlink_to(outside)
    (home / 'app.forma').write_bytes((fixture / 'app.forma').read_bytes())
    app = home / 'app.contract'
    env = dict(os.environ, SAMPLE_DATA='1')

    def check(name, valid, *, body=source, meta=manifest, data=seed, shared=True):
        app.write_text(body)
        (home / 'app.json').write_text(meta if isinstance(meta, str) else json.dumps(meta))
        (home / local['seed']).write_bytes(data)
        if shared and rust:
            ref = subprocess.run([rust, 'check', 'linux', app], cwd=home, capture_output=True)
            assert ref.returncode == int(not valid), (name, ref.stderr, ref.stdout)
        for mode in ['--check', '--target']:
            result = subprocess.run([compiler, mode, 'linux', app], capture_output=True, env=env)
            assert result.returncode == int(not valid), (name, mode, result.stderr)
            if valid and mode == '--target':
                macros(result.stdout, meta, data)
            else:
                assert not result.stdout, (name, mode)

    shared_cases = list(cases())
    for name, accepted, options in shared_cases:
        check(name, accepted, **options)
    # Match the model's JSON document, unrolled row and text capacities.
    check('too many rows', False, shared=False,
          data=json.dumps([{'id': i + 1, 'title': ''} for i in range(17)]).encode())
    check('title too long', False, shared=False, data=json.dumps([{'id': 1, 'title': 'x'*1024}]).encode())
    check('oversized file', False, shared=False, data=seed.ljust(65536, b' '))
    for key, shadow in [('host', '{}'), ('linux', 'null'), ('local', '{}'), ('id', '"org.other"')]:
        text = json.dumps(manifest).replace(f'"{key}":', f'"{key}": {shadow}, "{key}":')
        check('duplicate ' + key, False, meta=text, shared=False)
    (home / local['seed']).write_bytes(seed.ljust(65536, b' '))
    # An invalid Linux-only binding must not affect unrelated targets.
    for args in [[], ['--target', 'web'], ['--target', 'android']]:
        result = subprocess.run([compiler, *args, app], capture_output=True, env=dict(os.environ, SAMPLE_DATA='0'))
        assert not result.returncode and b'EX_LOCAL_RESOURCE' not in result.stdout, (args, result.stderr)
    print(f'Linux local resources passed {len(shared_cases)} shared cases, 3 limits, 4 duplicate keys and 3 other targets')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--rust', type=Path)
args = parser.parse_args()
with TemporaryDirectory() as temporary:
    test(Path(temporary), args.compiler.resolve(), args.rust.resolve() if args.rust else None)
