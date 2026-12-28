"""Web data arguments in the upstream Rust worker and the C23 provider."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

apps = Path(__file__).resolve().parents[2] / 'apps'
data = apps / 'web-fixture/data'
rejection = 'web.rust-bake-carrier'


def check(command, path, refused):
    result = subprocess.run([*command, path], text=True, capture_output=True)
    assert result.returncode == int(refused), (command, path, result.stderr[-900:])
    if refused:
        assert rejection in result.stderr + result.stdout, (command, path, result.stderr[-900:])


def survey(compiler, rust, root):
    def compare(path, refused):
        if rust:
            check([rust, 'check', 'web'], path, refused)
        check([compiler, '--check', 'web'], path, refused)
        subprocess.run([compiler, '--target', 'web', path], check=True, stdout=subprocess.DEVNULL)

    # Start with the original data publication and use its alternate manifest.
    # Keep dependency paths valid when the test runs outside the workspace.
    shutil.copyfile(data / 'app.rust.json', root / 'app.json')
    shutil.copytree(data / 'rust/src', root / 'rust/src')
    cargo = (data / 'rust/Cargo.toml').read_text()
    (root / 'rust/Cargo.toml').write_text(cargo.replace('../../../../', apps.parent.as_posix() + '/'))
    app = root / 'app.contract'
    original = (data / 'app.contract').read_text()
    app.write_text(original)
    compare(app, False)
    cases = [
        ('word', 'unused', False),
        ('word', 'word', True),
        ('copy', 'word', True),
        ('copy', 'unused', False),
        ('"word"', 'word', False),
        ('word + "a"', 'word', True),
        ('"a" + unused', 'word', False),
    ]
    def program(argument, assigned):
        return f'''component Letters:
  state word = "a"
  state unused = "b"
  derive copy = word + "a"
  resource answer = countLetters({argument}) as shape number
  action update:
    {assigned} = "aa"
  view:
    column:
      text `${{answer}}`
      button "Update" press=update
'''
    for argument, assigned, refused in cases:
        app.write_text(program(argument, assigned))
        compare(app, refused)
    # An ordinary runtime export can recalculate the same input.
    (root / 'app.ts').write_text('export function countLetters(text: string) { return text.length; }')
    shutil.copyfile(data / 'app.json', root / 'app.json')
    app.write_text(program('word', 'word'))
    compare(app, False)
    compare(apps / 'caltrain/app.contract', True)
    print(f'{len(cases)+3} static and changing Web provider checks passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        survey(args.compiler.resolve(), args.rust, Path(temp))
