"""Exercise Unicode and numeric display expressions against each model."""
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

    # Forwarding and mixed-carrier ternaries from contract/cli/tests/it/
    # fns.rs and compose.rs. Keep the original decimal fixture's refund
    # action so the test also observes a change to the chosen branch.
    decimal = root.parent / 'semantics/corpus/format/format-decimal.contract'
    source = decimal.read_text().split('\ntest ', 1)[0]
    source = source.replace('component App:', '''type Item = { id: Id<Item,number> }
fn print(id: Id<Item>) -> string = formatId(id)
fn forward(id: Id<Item, number>) -> string = print(id)
component App:
  state key: Id<Item, number> = parseId<Item, number>(41)
  state other: Id<Item, number> = parseId<Item, number>(2)
  state padded: Id<Item> = parseId<Item>("002")''')
    source = source.replace('  action set(', '''  derive chosen = price > 0 ? (zero > 0 ? key : other) : padded
  derive row = Item(id=other)
  derive rows = [Item(id=key)]
  action set(''')
    app.write_text(source + '''      text forward(key) testId="forward"
      text formatId(chosen) testId="chosen"
      text formatId(parseId<Item, number>(price * zero)) testId="zero"
      text formatId(parseId<Item, number>(1e21)) testId="large"
      text formatId(row.id) testId="projected"
      text formatId(rows.at(0)?.id ?? other) testId="first"
      text formatId(rows.at(1)?.id ?? other) testId="missing"
      text (key == parseId<Item>("41") ? "same" : "different") testId="compare"

test "number IDs use canonical text and string IDs keep leading zeros":
  expect text "forward" == "41"
  expect text "chosen" == "2"
  expect text "compare" == "same"
  expect text "large" == "1e+21"
  expect text "projected" == "2"
  expect text "first" == "41"
  expect text "missing" == "2"
  tap "refund"
  expect text "chosen" == "002"
  expect text "zero" == "0"
''')
    for host in ['web', 'linux', 'android']:
        run(host, app)

    # The same numeric carrier must reach JSON as a number. A missing
    # required ID starts at zero and an invalid send must publish nothing.
    wire = source.replace('fn print(','''source readId() -> Id<Item, number>:
  url "https://requests.example/id"
source readItem() -> Item:
  url "https://requests.example/item"
source save(id: Id<Item,number>) -> Id<Item, number>:
  url "https://requests.example/write"
  method "POST"
  body json
fn print(''').replace('  action set(', '''  resource remote = readId() as shape Id<Item, number> else empty()
  resource currentItem = readItem() as shape Item else empty()
  mutation saved as shape Id<Item, number>
  action store:
    send saved = save(key)
  action invalid:
    send saved = save(parseId<Item, number>(1 / zero))
  action set(''')
    wire += '''      text formatId(remote) testId="remote"
      text formatId(currentItem.id) testId="projected"
      text formatId(saved ?? other) testId="reply"
      button "Save" press=store testId="save"
      button "Invalid" press=invalid testId="invalid"
'''
    probe = Path(tmp) / 'ids.c'
    probe.write_text(r'''#include "exact.h"
#include <assert.h>
#include <string.h>
static int find_id(const char *id) {
    for (int i=0;i<ex_count();++i) if (!strcmp(ex_id(i),id)) return i;
    assert(0);
    return -1;
}
static void answer(int slot,const char *text) {
    assert(ex_respond(slot,ex_request_token(slot),text,(int)strlen(text)));
}
int main(void) {
    ex_init();
    assert(ex_ready());
    assert(!strcmp(ex_text(find_id("remote")),"0"));
    assert(!strcmp(ex_text(find_id("projected")),"0"));
    assert(!strcmp(ex_text(find_id("reply")),"2"));
    answer(0,"71");
    answer(1,"{\"id\":42}");
    assert(!strcmp(ex_text(find_id("remote")),"71"));
    assert(!strcmp(ex_text(find_id("projected")),"42"));
    assert(!ex_press(find_id("invalid")));
    assert(!ex_request_token(2));
    assert(ex_press(find_id("save")));
    assert(!strcmp(ex_request_body(2),"{\"id\":41}"));
    answer(2,"43");
    assert(!strcmp(ex_text(find_id("reply")),"43"));
}
''')
    def run_requests():
        for host in ['web', 'linux', 'android']:
            header.write_bytes(subprocess.check_output([compiler, '--target', host, app]))
            subprocess.run([*cc, '-I', tmp, '-I', root, root / 'exact.c', probe,
                            '-o', program, '-lm'], check=True)
            subprocess.run([program], check=True)

    app.write_text(wire)
    run_requests()

    # Check response projection, list-valued arguments and mutation replies
    # using the same fixture and the same host boundary as the scalar tests.
    app.write_bytes((root / 'tests/id-list-requests.contract').read_bytes())
    helpers = probe.read_text().split('int main(void)', 1)[0]
    probe.write_text(helpers + r'''int main(void) {
    ex_init();
    assert(ex_ready());
    assert(!strcmp(ex_text(find_id("remote")),""));
    answer(0,"[71,-2,0]");
    answer(1,"{\"ids\":[42,0],\"labels\":[\"042\",\"42\"]}");
    assert(!strcmp(ex_text(find_id("remote")),"71,-2,0"));
    assert(!strcmp(ex_text(find_id("ids")),"42,0"));
    assert(!strcmp(ex_text(find_id("labels")),"042,42"));
    assert(ex_press(find_id("save")));
    assert(!strcmp(ex_request_body(2),"{\"ids\":[71,-2,0],\"labels\":[\"042\"]}"));
    answer(2,"[43,-7]");
    assert(!strcmp(ex_text(find_id("reply")),"43,-7"));
}
''')
    run_requests()

    # Extend the forwarded-ID example with a select and saved state.
    # These JSON values also come from the Rust static host's PERSIST_SLOTS.
    (app.parent / 'app.json').write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
    app.write_text('''type Item = { id: Id<Item,number>, value: Id<Item,number>? }
type Shelf = { item: Item }
fn forward(id: Id<Item>) -> string = formatId(id)
component App:
  state key: Id<Item,number> = parseId<Item,number>(41) persist
  state optional: Id<Item,number>? = some(parseId<Item,number>(42)) persist
  state selected: Item = Item(id=parseId<Item,number>(43), value=none) persist
  state nested: Shelf = Shelf(item=Item(id=parseId<Item,number>(44), value=some(parseId<Item,number>(45)))) persist
  state items: Item[] = [Item(id=parseId<Item,number>(46), value=some(parseId<Item,number>(47)))] persist
  state choice: Id<Item> = parseId<Item>("041") persist
  action choose(value: Id<Item>, event: InputEvent):
    if formatId(value) == event.value && event.selectionDirection == "none" && event.data.isNone() && !event.checked:
      choice = parseId<Item>(event.value)
  view:
    column:
      text forward(key) testId="key"
      text formatId(optional ?? key) testId="optional"
      text formatId(nested.item.value ?? key) testId="nested"
      select change=choose testId="select" value=choice aria-label="Item":
        option "Padded" value=parseId<Item>("041")
        option "Selected" value=selected.id
      text formatId(choice) testId="chosen"
''')
    for host in ['web', 'linux', 'android']:
        header.write_bytes(subprocess.check_output([compiler, '--target', host, app]))
        subprocess.run([*cc, '-I', tmp, '-I', root, root / 'exact.c', root / 'tests/id_storage.c',
                        '-o', program, '-lm'], check=True)
        subprocess.run([program], check=True)

    # contract/cli/tests/it/format.rs distinguishes integer minor units
    # (up to 20 places) from fixed and localized formats (up to 100).
    for expr in ['formatDecimal(5, 20)', 'formatNumber(1, "percent", 100)',
                 '(1.5).toFixed(100)', 'formatNumber(1, "decimal", 100)']:
        app.write_text(source + f'      text {expr}\n')
        subprocess.check_output([compiler, app])
    for expr, reason in [
        ('formatDecimal(5, 21)', '0 to 20 decimal places'),
        ('formatNumber(1, "decimal", 101)', '0 to 100 decimal places'),
        ('(1.5).toFixed(101)', '0 to 100 decimal places'),
        ('formatNumber(1, "percent", 1.5)', '0 to 100 decimal places'),
        ('formatId(parseId<Item, number>("41"))', 'expected number'),
        ('formatId(parseId<Item>(41))', 'expected string'),
    ]:
        app.write_text(source + f'      text {expr}\n')
        result = subprocess.run([compiler, app], capture_output=True, text=True)
        assert result.returncode == 1 and reason in result.stderr, (expr, result)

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

print('Unicode expressions, numeric IDs, page language, local names and invalid arguments passed')
