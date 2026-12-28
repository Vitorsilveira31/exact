"""Check mounted route fragments and replay the original EditorSteps visits."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


def cases(source):
    yield source, ''
    # A call can precede the fragment, and expanded route names are public.
    decl = source[source.index('  fragment '):source.index('  cards ')]
    yield source.replace(decl, '').replace('  home "/" Cards\n', '  home "/" Cards\n' + decl), ''
    yield source.replace('path("./sentence")', 'path("cardsEdit.sentence", 7)'), ''
    typed = source.replace('"sentence" Sentence', '"sentence/:part: uint" ?draft: bool = false Sentence')
    typed = typed.replace('path("./sentence")', 'path("./sentence", 3, draft=true)')
    yield typed, ''
    yield typed.replace(', 3,', ', false,'), 'type-argument'
    yield typed.replace('draft=true', 'draft=3'), 'type-argument'
    yield source.replace('"./picker"', '"./missing"'), 'route-unknown'
    # A relative link must resolve at every mount, including the second one.
    yield source.replace('      EditorSteps()\n  home',
                         '      picker "/archive/:id: uint/edit/picker" Picker\n  home'), 'route-unknown'
    for replacement, diagnostic in [
            ('EditorSteps()', 'syntax-fragment-cycle'),
            ('sentence "picker" Picker', 'route-duplicate'),
            ('picker "sentence" Picker', 'route-shadowed'),
            ('picker ":id" Picker', 'route-pattern'),
            ('picker "/absolute" Picker', 'syntax-expected')]:
        yield source.replace('picker "picker" modal Picker', replacement), diagnostic


def check(compiler, rust, root, work):
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23 -pipe -O0'))
    source = (root.parent / 'contract/tests/fixtures/editor-steps.contract').read_text()
    driver = Path(__file__).with_name('route-fragments.c')
    app, header, runner = work / 'app.contract', work / 'app.h', work / 'visit'
    app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.steps","name":"Steps"},'
                                       '"web_routes":{"client_shell":true}}')
    for host in ('web', 'linux', 'android'):
        for index, (program, diagnostic) in enumerate(cases(source)):
            app.write_text(program)
            if rust:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(bool(diagnostic)), (host, index, program, ref)
                assert diagnostic.encode() in ref.stdout + ref.stderr, (host, index, ref)
            result = subprocess.run([compiler, '--check', host, app], capture_output=True)
            assert result.returncode == int(bool(diagnostic)), (host, index, program, result)
            assert not result.stdout and (not diagnostic or b'.contract:' in result.stderr), result
        app.write_text(source)
        header.write_bytes(subprocess.check_output([compiler, '--target', host, app]))
        subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', driver,
                        '-o', runner, '-lm'], check=True)
        subprocess.run([runner], check=True)
        print(f'{host} passed {index+1} fragment checks and both editor journeys', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        check(args.compiler, args.rust, Path(__file__).resolve().parents[1], Path(tmp))
