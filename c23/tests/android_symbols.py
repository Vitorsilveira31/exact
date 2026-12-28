"""Compare the Android image assets in a running C model with the Exact schema."""
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory


def model(compiler, work, source):
    app = work / 'app.contract'
    app.write_text(source)
    with (work / 'app.h').open('wb') as header:
        subprocess.run([compiler, '--target', 'android', app], stdout=header, check=True)
    cc = shlex.split(os.environ.get('HOSTCC', 'cc'))
    binary = work / 'symbols'
    subprocess.run([*cc, '-std=c23', '-O0', '-I.', f'-I{work}', 'exact.c',
                    'tests/android-images.c', '-o', binary, '-lm'], check=True)
    return binary


def check(compiler, work):
    schema = json.loads(Path('../kernel/tables/schema.json').read_text())
    symbols = schema['symbols']
    paths = {role: (role.endswith('-fill'), path) for role, _, path in symbols}
    for role, system, path, filled in schema['symbolGlyphs']:
        if system == 'material':
            paths[role] = filled, path

    names = {role: role for role in paths}
    for role, apple, _ in symbols:
        names.setdefault(apple, role)
        names.setdefault('sf/' + apple, role)
    names.update(schema['symbolAliases'])
    for name, role in list(names.items()):
        if not name.startswith('sf/'):
            names[name.replace('.', '_').replace('-', '_')] = role
    expected = []
    for name, role in names.items():
        filled, path = paths[role]
        expected.append((f'symbol:{name}', f'{int(filled)}{path}'))
    expected.append(('symbol:sf/not.in.exact', ''))
    images = ''.join(f'      image "{name}" width=24 height=24\n' for name, _ in expected)
    binary = model(compiler, work, 'component Symbols:\n  view:\n    column:\n' + images)
    rows = subprocess.check_output([binary, 'symbols'], text=True).splitlines()
    for actual, (name, path) in zip(rows, expected, strict=True):
        assert actual == name + '\t' + path, (name, path, actual)
    print(f'Android symbol assets matched {len(paths)} roles, {len(names)} spellings and one unknown')

    binary = model(compiler, work, """component Changing:
  state source = "symbol:sf/star.fill"
  action change:
    source = (source == "symbol:sf/star.fill" ? "/image.png" : "symbol:heart")
  view:
    column:
      image source width=24 height=24 testId="photo"
      button "Change" press=change testId="change"
""")
    subprocess.run([binary, 'changes'], check=True)


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        check(sys.argv[1], Path(tmp))
