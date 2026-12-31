"""Check app.ts value exports and macOS store ownership."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

from nested_targets import accepts


apps = Path(__file__).resolve().parents[2] / 'apps'


def check(compiler, rust, work):
    total = 0

    def copy(app):
        directory = work / app
        directory.mkdir(parents=True)
        for name in ('app.json', 'app.contract'):
            shutil.copyfile(apps / app / name, directory / name)
        if (apps / app / 'app.forma').is_file():
            shutil.copyfile(apps / app / 'app.forma', directory / 'app.forma')
        if (apps / app / 'modules').is_dir():
            shutil.copytree(apps / app / 'modules', directory / 'modules')
        return directory

    def verify(directory, source, missing=()):
        nonlocal total
        (directory / 'app.ts').write_text(source)
        entry = directory / 'app.contract'
        if rust:
            result = subprocess.run([rust, 'check', 'android', entry], capture_output=True, text=True)
            diagnostic = result.stdout + result.stderr
            assert result.returncode == int(bool(missing)), (entry, diagnostic[-1200:])
            for name in missing:
                assert f"Property '{name}' does not exist" in diagnostic, (entry, name, diagnostic[-1200:])
        result = subprocess.run([compiler, '--check', 'android', entry], capture_output=True, text=True)
        assert result.returncode == int(bool(missing)), (entry, missing, result.stderr)
        assert not result.stdout
        if missing:
            assert '[contract-ts-typecheck]' in result.stderr
            for name in missing:
                assert result.stderr.count(name) == 1, result.stderr
        total += 1

    book = copy('fieldbook')
    shutil.copyfile(apps / 'fieldbook/writing.ts', book / 'writing.ts')
    original = (apps / 'fieldbook/app.ts').read_text()
    manifest = json.loads((book / 'app.json').read_text())
    native = manifest['host']['linux']['store']
    names = sorted(native['sources'])
    verify(book, original, names)
    # Build mode still uses the C implementation. The Linux store is independent.
    subprocess.run([compiler, '--target', 'android', book / 'app.contract'], check=True,
                   stdout=subprocess.DEVNULL)
    subprocess.run([compiler, '--check', 'linux', book / 'app.contract'], check=True)
    mac = manifest['host']['macos']

    def store(accepted):
        nonlocal total
        (book / 'app.json').write_text(json.dumps(manifest))
        if rust:
            assert accepts([rust, 'check', 'macos'], book / 'app.contract', rust=True) == accepted, mac
        assert accepts([compiler, '--check', 'macos'], book / 'app.contract') == accepted, mac
        total += 1

    store(False)  # Missing store.rs.
    shutil.copyfile(apps / 'fieldbook/store.rs', book / 'store.rs')
    store(True)
    mac['store'] = False
    store(False)
    mac['store'] = True
    for sources in ([], names[:-1], ['unknown'], [names[0], names[0]], names + ['writingStats']):
        mac['storeSources'] = sources
        store(False)
    del mac['storeSources']
    store(False)
    (book / 'app.ts').unlink()
    store(True)
    mac['storeSources'] = names

    # Android's upstream check always checks the app sources. Copying the
    # desktop-only store configuration to that host does not change ownership.
    manifest['host']['android'] = {'store': native}
    (book / 'app.json').write_text(json.dumps(manifest))
    verify(book, original, names)

    def declaration(name):
        return f'export const {name}: TypeScriptSources["{name}"] = () => {{ throw new Error("fixture") }};\n'

    declarations = ''.join(map(declaration, names))
    verify(book, original + declarations)
    verify(book, original + declarations.replace(declaration('saveNote'), ''), ['saveNote'])
    verify(book, original.replace('export const writingStats', 'const writingStats') + declarations,
           ['writingStats'])

    letters = copy('web-fixture/data')
    implementation = (apps / 'web-fixture/data/app.ts').read_text()
    (letters / 'helper.ts').write_text(implementation)
    verify(letters, implementation)
    verify(letters, 'const count = (s: string) => s.length;\nexport { count as countLetters }')
    verify(letters, 'export {countLetters} from "./helper";')
    verify(letters, 'export * from "./helper";')
    verify(letters, 'export type countLetters = number;\n// export const countLetters = 1',
           ['countLetters'])
    verify(copy('process-identity'), 'export {};', ['readHost'])

    # Neither HTTP resources and sends nor native module imports need app.ts.
    for app in ('notes', 'stocktake'):
        verify(copy(app), 'export {};')
    print(f'{total} Android and macOS worker checks passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as temp:
        check(args.compiler.resolve(), args.rust, Path(temp))
