"""Replay the upstream Linux editor on native models."""

import argparse
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
editor = (root.parent / 'host/linux/tests/desktop/editor.rs').read_text()
case = editor.split('fn seeded_focus_cycles_deliver_the_final_edit_once()', 1)[1]
source = case.split('let source = r#"', 1)[1].split('"#;', 1)[0]


def extract(work):
    work.mkdir(parents=True, exist_ok=True)
    (work / 'app.json').write_text('{"app":{"id":"dev.exact.editor","name":"Editor"}}\n')
    app = work / 'app.contract'
    app.write_text(source)
    return app


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path, nargs='?')
parser.add_argument('--extract', type=Path, help='write the original fixture for host tests')
parser.add_argument('--multiline', action='store_true', help='substitute a textarea when extracting')
args = parser.parse_args()
if bool(args.compiler) == bool(args.extract):
    parser.error('specify a compiler or --extract DIRECTORY')
if args.extract:
    path = extract(args.extract)
    if args.multiline:
        path.write_text(source.replace('input id="editor"', 'textarea id="editor"'))
    raise SystemExit

cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
listeners = 'input=write change=committed'
assert source.count(listeners) == 1
with TemporaryDirectory() as tmp:
    work = Path(tmp)
    app = extract(work)
    exe = work / 'check'
    for order, mode in [(listeners, 'focus'), ('change=committed input=write', 'focus'),
                        (listeners, 'plain'), (listeners, 'submit')]:
        case = source.replace(listeners, order)
        if mode == 'plain':
            case = case.replace('focus=entered blur=left ', '')
        if mode == 'submit':
            case = case.replace('input id="editor"', 'textarea id="editor" submit=dismiss')
        app.write_text(case)
        for host in ['linux', 'android', 'macos', 'ios']:
            if mode == 'submit':
                check = subprocess.run([args.compiler, '--check', host, app], capture_output=True)
                assert check.returncode == 1 and b'lower-handler-tag' in check.stderr, check
            header = subprocess.check_output([args.compiler, '--target', host, app])
            (work / 'app.h').write_bytes(header)
            subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'tests/native-editor.c',
                            '-o', exe, '-lm'], check=True)
            subprocess.run([exe, mode], check=True)
            print(f'{host} {order} ({mode}) passed')
