"""Web staging checks over the original TypeScript workers. No JS is executed by C23."""
import argparse
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory


apps = Path(__file__).resolve().parents[2] / 'apps'
collection = 'top-level mutable collection/object'
identifier = 'not a const declared above'
worker = 'export function countLetters(text: string): number { return text.length; }\n'


def variants():
    # web/tests/llp1184_web_p1.rs covers these top-level declarations.
    for prefix in [
        'const log: string[] = [];',
        'const cache: Record<string, number> = {};',
        'const names = ["one"] as const;',
        'const n = 2, choices = [n];',
        'const [first] = ["a"];',
        'const value /* bracket */ = /* comment */ ( { x: 1 } );',
        'const letters = "ab"\nconst pattern = /^[+-]?[0-9]+$/\nconst values = [1]',
    ]:
        yield prefix + '\n' + worker, collection
    for prefix in [
        'const alias = countLetters;',
        'const first = later; const later = 7;',
        'const earlier = 1; const alias = (other);',
    ]:
        yield prefix + '\n' + worker, identifier
    include = 'import { size as read } from "./helper";\n'
    yield include + 'export const countLetters: (s: string) => number = read;', identifier
    yield include + 'export const countLetters = (s: string) => read(s);', ''
    yield 'const size = (s: string) => s.length; export const countLetters = size;', ''
    for prefix in [
        'const n = 1, next = n; const last = next;',
        'const labels = Object.freeze(["Weak", "Strong"]);',
        'const {value} = Object.freeze({value: 1});',
        'const action = (values: number[] = []) => values;',
        'const deferred = () => [1, 2];',
        'function create() { const cache = {}; return cache; }',
        '/* const items = []; */ const text = "const names = {}"; // const what = missing',
        'const marker = `const items = []`;',
        r'const matcher = /[}]{1,2}const x = \[\]/;',
        'type Cache = { item: string[] }; const empty = undefined;',
    ]:
        yield prefix + '\n' + worker, ''


def test(compiler, rust, work):
    def check(app, diagnosis):
        if rust:
            ref = subprocess.run([rust, 'check', 'web', app], capture_output=True)
            assert ref.returncode == int(bool(diagnosis)), (app, ref.stdout[-480:], ref.stderr[-480:])
            assert diagnosis.encode() in ref.stdout + ref.stderr, (app, diagnosis, ref.stderr[:640])
        checked = subprocess.run([compiler, '--check', 'web', app], capture_output=True)
        assert checked.returncode == int(bool(diagnosis)), (app, diagnosis, checked.stderr)
        assert diagnosis.encode() in checked.stderr and not checked.stdout, checked.stderr
        subprocess.run([compiler, '--target', 'web', app], stdout=subprocess.DEVNULL, check=True)

    check(apps / 'sheet/app.contract', collection)
    check(apps / 'fieldbook/app.contract', identifier)
    fixture = apps / 'web-fixture/data'
    check(fixture / 'app.contract', '')
    for name in ['app.contract', 'app.json']:
        shutil.copyfile(fixture / name, work / name)
    (work / 'helper.ts').write_text('export function size(text: string) { return text.length; }\n')
    cases = list(variants())
    for source, diagnosis in cases:
        (work / 'app.ts').write_text(source)
        try:
            check(work / 'app.contract', diagnosis)
        except AssertionError as error:
            raise AssertionError(source) from error
    # app.ts beside a document with no source calls is not a worker.
    (work / 'app.ts').write_text('const cache = [];\n' + worker)
    (work / 'app.contract').write_text('component Page:\n  view:\n    text "No calls"\n')
    check(work / 'app.contract', '')
    print(f'Web TypeScript checks passed {len(cases) + 4} cases')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, help='compare with the Exact 3 Rust CLI')
    args = parser.parse_args()
    with TemporaryDirectory() as folder:
        test(args.compiler.resolve(), args.rust.resolve() if args.rust else None, Path(folder))
