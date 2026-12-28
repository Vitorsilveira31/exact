"""Android resource signatures, runner fields and visible-key projections."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from rejections import fixtures


def cases():
    selected = {'type-source-signature', 'bake-midi-field', 'bake-transport-field',
                'type-geometry-argument', 'type-geometry-threshold', 'lower-visible-keys'}
    for code, source in fixtures():
        if code not in selected:
            continue
        yield code, source
        if code == 'type-source-signature':
            yield None, source.replace('same(1)', 'same("y")')
            yield code, source.replace('same(1)', 'same()')
            yield code, source.replace('same(1) as shape S', 'same("y") as shape string')
            send = source.replace('  resource two = same(1) as shape S', '''  mutation outcome as shape S
  action go
    send outcome = same(1)''').replace('    text one.a','    button press=go\n      text one.a')
            yield code, send
            yield None, send.replace('same(1)', 'same("b")')
        if code == 'bake-transport-field':
            yield None, source.replace('beat:', 'anchorBeat:')
        if code == 'bake-midi-field':
            yield None, source.replace('channel: number', 'manufacturer: string')
            yield code, source.replace('outputs: Port[]', 'inputs: string[]')
            yield code, source.replace('outputs: Port[]', 'sent: Port[]')
        if code == 'type-geometry-argument':
            valid = source.replace(', 0.5', ', threshold=0.5')
            yield None, valid
            yield None, valid.replace('0.5', '0')
            yield None, valid.replace('0.5', '1')
            yield None, valid.replace('string[]', 'number[]').replace('["A", "B"]', '[1, 2]').replace(
                'text word', 'text word.toString()')
            yield None, valid.replace('  view:', '  state key = "words"\n  view:').replace('id="words"', 'id=key')
            yield None, source.replace(', 0.5', '')
            yield code, valid.replace('threshold=', 'share=')
            yield 'type-geometry-threshold', valid.replace('0.5', '0.5 + 0.1')
            yield 'lower-visible-keys', valid.replace('string[]', 'bool[]')


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Checks","id":"dev.exact.checks"}}')
    for code, source in cases():
        app.write_text(source)
        # The Android host refuses these operations even with a valid schema.
        # --target allows host extensions but still validates their projections.
        host_error = next((f'resource.{op}' for op in ('exactMIDI', 'exactTransport')
                           if op + '(' in source), None)
        if rust:
            ref = subprocess.run([rust, 'check', 'android', app], capture_output=True)
            expected = host_error or code
            assert ref.returncode == int(bool(expected)), (source, ref)
            if expected:
                assert expected.encode() in ref.stdout + ref.stderr, (source, ref)
        for mode in ('--check', '--target'):
            result = subprocess.run([compiler, mode, 'android', app],
                                    stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            expected = f'[{code}]' if code else host_error if mode == '--check' else None
            assert result.returncode == int(bool(expected)), (source, result)
            if expected:
                assert expected.encode() in result.stderr, (source, result)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler.resolve(), args.rust, Path(tmp))
