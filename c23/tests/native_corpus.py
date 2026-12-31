"""Compare isolated Contract roots on native hosts, then compile each C model."""
import argparse
from collections import Counter
import os
from pathlib import Path
import shlex
import shutil
import subprocess
from tempfile import TemporaryDirectory

from nested_targets import accepts


def compare(compiler, rust, hosts):
    base = Path(__file__).resolve().parents[1]
    corpus = base.parent / 'contract/corpus'
    files = sorted(corpus.rglob('*.contract'))
    if not files:
        raise SystemExit('No Contract fixtures found')
    cc = shlex.split(os.environ.get('HOSTCC', 'cc'))
    flags = shlex.split(os.environ.get('CFLAGS', '-std=c23 -O0'))
    counts = Counter()
    for source in files:
        # Use the same inputs as contract-reference.mjs. In particular, do
        # not borrow handlers or an app manifest from an unrelated example.
        with TemporaryDirectory() as tmp:
            app = Path(tmp) / 'app.contract'
            shutil.copyfile(source, app)
            app.with_suffix('.json').write_text('{"app":{"name":"Fixture","id":"dev.exact.fixture"}}')
            if source == corpus / 'use/app.contract':
                shutil.copyfile(source.with_name('row.contract'), app.with_name('row.contract'))
            for host in hosts:
                expected = accepts([rust, 'check', host], app, rust=True)
                checked = accepts([compiler, '--check', host], app)
                if checked != expected:
                    print(host, 'Rust only' if expected else 'C23 only', source.relative_to(corpus))
                counts[host, expected, checked] += 1
                if not checked:
                    continue
                header = subprocess.check_output([compiler, '--target', host, app])
                (Path(tmp) / 'app.h').write_bytes(header)
                subprocess.run([*cc, *flags, '-I.', '-I' + tmp, '-c', 'exact.c',
                                '-o', str(Path(tmp) / 'model.o')], cwd=base, check=True)
    for host in hosts:
        print(host, 'both accepted and C compiled', counts[host, True, True],
              'both refused', counts[host, False, False],
              'Rust only', counts[host, True, False], 'C23 only', counts[host, False, True])
    if any(n for (_, expected, checked), n in counts.items() if checked != expected):
        raise SystemExit('A native Contract check disagreed with the original Exact CLI')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, required=True)
    parser.add_argument('--hosts', nargs='+', choices=('linux', 'android', 'macos', 'ios'),
                        default=('linux', 'android'))
    args = parser.parse_args()
    compare(args.compiler, args.rust, args.hosts)
