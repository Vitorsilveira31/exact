"""Run the generated ID-list persistence model for each tested host."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

compiler = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parent.parent
cc = shlex.split(os.environ.get('HOSTCC', 'cc')) + shlex.split(os.environ.get('CFLAGS', '-std=c23'))

# Extend the forwarded_ids example in contract/cli/tests/it/fns.rs
# with bounded lists and a saved record. The wire values in
# id_list_storage.c follow the Rust static host's PERSIST_SLOTS.
source = '''type Item = { id: Id<Item, number> }
type Shelf = { keys: Id<Item, number>[2], labels: Id<Item>[2] }
fn print(id: Id<Item, string>) -> string = formatId(id)
fn forward(id: Id<Item, number>) -> string = print(id)
component App:
  state keys: Id<Item, number>[2] = [parseId<Item, number>(41), parseId<Item, number>(42)] persist
  state labels: Id<Item>[2] = [parseId<Item>("0041")] persist
  state shelf: Shelf = Shelf(keys=[parseId<Item, number>(43)], labels=[parseId<Item>("0043")]) persist
  state optional: Id<Item, number>[2]? = some([parseId<Item, number>(44)]) persist
  view:
    column:
      text forward(keys.at(0) ?? parseId<Item, number>(0)) testId="number"
      text formatId(labels.at(0) ?? parseId<Item>("empty")) testId="label"
      text forward(shelf.keys.at(0) ?? parseId<Item, number>(0)) testId="nested"
      text formatId(shelf.labels.at(0) ?? parseId<Item>("empty")) testId="padded"
      text (optional.isNone() ? "absent" : "present") testId="optional"
'''

# Rust accepts the widening append inline but rejects a mixed-carrier
# derive at startup. Keep the sorted and filtered IDs in one carrier.
methods = source.split('  state shelf:', 1)[0].replace('[2]', '[]') + '''
  derive padded = parseId<Item>("0041")
  derive wide = [parseId<Item>("41"), parseId<Item>("42")].append(padded)
  derive sorted = sortBy(wide, id => formatId(id))
  action edit:
    labels = wide.toggle(parseId<Item>("41")).prepend(parseId<Item>("07"), 3)
    keys = keys.toggle(parseId<Item, number>(41), 2).prepend(parseId<Item, number>(9), 2)
  view:
    column:
      text keys.append(padded).map(id => formatId(id)).join(",") testId="widened"
      text sorted.map(id => formatId(id)).join(",") testId="sorted"
      text formatId(first(sorted) ?? padded) testId="first"
      text forward(keys.find(id => formatId(id) == "42") ?? parseId<Item, number>(0)) testId="found"
      text formatId(wide.filter(id => id != padded).at(-1) ?? padded) testId="last"
      text `${wide.includes(padded)}:${wide.indexOf(padded)}:${labels == [padded]}` testId="match"
      text labels.map(id => formatId(id)).join(",") testId="selected"
      button "Edit" press=edit testId="edit"

test "ID lists preserve values through queries and writes":
  expect state keys.0 == 41
  expect state labels.0 == "0041"
  expect text "widened" == "41,42,0041"
  expect text "sorted" == "0041,41,42"
  expect text "first" == "0041"
  expect text "found" == "42"
  expect text "last" == "42"
  expect text "match" == "true:2:true"
  expect text "selected" == "0041"
  tap "edit"
  expect state keys.0 == 9
  expect state labels.1 == "42"
  expect text "match" == "true:2:false"
  expect text "selected" == "07,42,0041"
  expect text "widened" == "9,42,0041"
'''

with TemporaryDirectory() as tmp:
    app = Path(tmp) / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.idlists","name":"ID lists"}}')
    header = Path(tmp) / 'app.h'
    program = Path(tmp) / 'check'
    for target in ['web', 'linux', 'android']:
        app.write_text(source)
        header.write_bytes(subprocess.check_output([compiler, '--target', target, app]))
        subprocess.run([*cc, '-I', tmp, '-I', root, root / 'exact.c', root / 'tests/id_list_storage.c',
                        '-o', program, '-lm'], check=True)
        subprocess.run([program], check=True)

        app.write_text(methods)
        header.write_bytes(subprocess.check_output([compiler, '--target', target, app]))
        subprocess.run([*cc, '-DEX_TEST', '-I', tmp, root / 'exact.c', root / 'headless.c',
                        '-o', program, '-lm'], check=True)
        result = subprocess.check_output([program], text=True)
        assert result == '1 tests, 0 failures\n', (target, result)

print('ID list persistence and methods passed for Web, Linux and Android models')
