"""Use the upstream negative fixtures without copying their programs into C23."""
import argparse
from collections import Counter
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from nested_targets import accepts


def fixtures():
    corpus = Path(__file__).resolve().parents[2] / 'contract/corpus/rejects.txt'
    for block in corpus.read_text().split('\n---\n'):
        lines = [s for s in block.splitlines() if not s.startswith('#')]
        name, *source = lines
        assert name.startswith('== '), name
        yield name[3:], '\n'.join(source) + '\n'


def run(args, app):
    app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.reject","name":"Reject"}}')
    counts = Counter()
    failures = 0
    for index, (code, source) in enumerate(fixtures(), 1):
        if not args.all and not code.startswith('route-') and code not in {
                'syntax-call-cycle', 'lower-animation-name', 'lower-exit-endless',
                'syntax-duplicate-declaration', 'type-duplicate-shape',
                'type-shape-reserved', 'type-fn-shape-name',
                'lower-keyframes', 'lower-keyframe-property',
                'type-measure-literal-id', 'type-geometry-outside-action'}:
            continue
        app.write_text(source)
        accepted = []
        for host in ('web', 'linux', 'android'):
            if args.rust and accepts([args.rust, 'check', host], app, rust=True):
                raise AssertionError(f'Rust accepted fixture {index} ({code}) on {host}')
            result = subprocess.run([args.compiler, '--check', host, app], capture_output=True)
            assert not result.stdout and result.returncode in (0, 1), (code, host, result)
            if result.returncode:
                assert b'.contract:' in result.stderr, (code, host, result.stderr)
            else:
                accepted.append(host)
            counts[host, result.returncode] += 1
        if accepted:
            print(f'Fixture {index}: {code} accepted on {", ".join(accepted)}')
            failures += 1
    for host in ('web', 'linux', 'android'):
        print(host, counts[host, 1], 'rejected,', counts[host, 0], 'unexpectedly accepted')
    if failures:
        raise SystemExit(f'{failures} invalid programs accepted by at least one target')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, help='verify each refusal with the Exact CLI')
    parser.add_argument('--all', action='store_true', help='run the entire corpus instead of the short smoke test')
    with TemporaryDirectory() as tmp:
        run(parser.parse_args(), Path(tmp) / 'app.contract')
