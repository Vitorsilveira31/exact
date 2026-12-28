"""Exercise the same Unicode expressions against each native model."""
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

compiler = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parent.parent
cc = shlex.split(os.environ.get('HOSTCC', 'cc')) + shlex.split(os.environ.get('CFLAGS', '-std=c23'))
examples = root.parent / 'apps/web-fixture/expr'

with TemporaryDirectory() as tmp:
    app = Path(tmp) / 'app.contract'
    header = Path(tmp) / 'app.h'
    program = Path(tmp) / 'check'

    def run(target, source):
        header.write_bytes(subprocess.check_output([compiler, '--target', target, source]))
        subprocess.run([*cc, '-DEX_TEST', '-I', tmp, root / 'exact.c', root / 'headless.c',
                        '-o', program, '-lm'], check=True)
        result = subprocess.check_output([program], text=True)
        assert result == '1 tests, 0 failures\n', (target, source, result)

    for host in ['web', 'linux', 'android']:
        for fixture in ['graphemes', 'languages']:
            run(host, examples / (fixture + '.contract'))

    (app.parent / 'app.json').write_text(json.dumps({'lang': 'pt-BR'}))
    app.write_text('''component App:
  state seen = ""
  state word = "👩‍💻葛É"
  action look:
    seen = langOf("missing")
  view:
    column:
      text seen testId="seen"
      button "Ask" press=look testId="look"
      text Array.from(word).length.toString() testId="scalars"
      text graphemes(word).map(g => g.segment + g.index.toString()).join("") testId="parts"
      text foldAccents(word.normalize("NFD")) testId="base"
      text (isIdeographic(word) ? "yes" : "no") testId="ideo"

test "the indices count UTF-16 units":
  tap "look"
  expect text "seen" == "pt-BR"
  expect text "scalars" == "5"
  expect text "parts" == "👩‍💻0葛5É6"
  expect text "base" == "👩‍💻葛E"
  expect text "ideo" == "yes"
''')
    for host in ['web', 'linux', 'android']:
        run(host, app)

    for expr in ['firstGraphemes(word, 1.5)', 'firstGraphemes(word, -1.5)',
                 'firstGraphemes(word, word)', 'firstGraphemes([word], 2)',
                 'word.normalize("nfc")', 'word.normalize(word)', 'word.normalize("NFD", "NFC")',
                 'Array.from(word)', 'Array.from(12).length', 'Array.from(word, word).length',
                 'word.firstGraphemes(1)', 'graphemes(1)', 'isIdeographic(1)', 'foldAccents(1)']:
        app.write_text(f'component App:\n  state word = "abc"\n  derive x = {expr}\n  view:\n    text word\n')
        result = subprocess.run([compiler, app], capture_output=True, text=True)
        assert result.returncode == 1 and 'app.contract:3:' in result.stderr, (expr, result)

    # An app-defined function shadows the built-in and needs no Unicode table.
    app.write_text('fn firstGraphemes() -> number = 2\ncomponent App:\n  view:\n    text firstGraphemes().toString()\n')
    generated = subprocess.check_output([compiler, app], text=True)
    assert 'EX_GRAPHEMES' not in generated

print('Unicode expressions, page language, local names and invalid arguments passed')
