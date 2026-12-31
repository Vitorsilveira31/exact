"""Run list operations lowered by contract/syntax/src/parser/vnext.rs."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

program = '''type Item = { title: string }
type Batch = { nodes: Item[2] }
type Section = { batch: Batch? }

component App:
  state recent: string[5] = ["a", "b", "a"]
  state ids: number[5] = [3, 2, 3]
  state empty: string[2] = []
  state checks: bool[3] = [true, false, true]
  state marked = [false, true]
  state pending: bool[3] = []
  state batches: Batch[3] = [Batch(nodes=[Item(title="A"), Item(title="B")]), Batch(nodes=[]), Batch(nodes=[Item(title="C")])]
  state sections: Section[3] = [Section(batch=some(Batch(nodes=[Item(title="X")]))), Section(batch=none), Section(batch=some(Batch(nodes=[Item(title="Y")])))]
  derive combined = batches.map(x => x.nodes).flat()
  derive optional = sections.map(x => x.batch?.nodes ?? []).flat()
  derive names = recent.join(",")
  derive numbers = ids.join(",")
  derive query = "b"
  derive found = recent.find(name => name == query) ?? "missing"
  derive first = ids.find(value => value > 2) ?? -1
  derive labels = ids.map((n, i) => `${i}:${n}`).filter(s => s != "0:3")
  derive pairs = ids.map(n => [Item(title=`#${n}`), Item(title=`#${n + 1}`)]).flat()
  derive groups = batches.map(batch => batch.nodes)
  derive retained = groups.filter(group => group.length > 0)
  derive offsets = ids.map(n => [n, n + 1]).filter((row, i) => i != 1 && row.length == 2)
  action choose:
    recent = recent.toggle("a", 3)
    ids = ids.toggle(3, 3)
    checks = checks.toggle(true, 3)
    marked = marked.toggle(false)
    pending = pending.append(false)
  action add:
    recent = recent.append("z").prepend("x", 3)
    ids = ids.append(4).prepend(5, 3)
    pending = []
  action clearBatches:
    batches = []
    sections = []
  view:
    column:
      text `${names}|${numbers}` testId="rows"
      text `${found} ${first}` testId="first"
      text (labels.find(s => s == "1:2") ?? "missing") testId="label"
      text (pairs.map(row => row.title).join(",")) testId="pairs"
      text `${ids.map(n => n > 2).filter(v => v).length}:${ids.map(n => [n > 2, n == 2]).flat().join(",")}` testId="truth"
      text (range(ids.length).map(i => i > 0).join("|")) testId="indices"
      text `${groups.length}/${retained.length}:${retained.flat().map(row => row.title).join(",")}` testId="groups"
      text (offsets.flat().join(",")) testId="offsets"
      text `${recent.some(v => v == "a")} ${ids.every(v => v > 1)}` testId="flags"
      text `${empty.some(v => true)} ${empty.every(v => false)}` testId="empty"
      text `${recent.find(v => v == "b").isSome()} ${ids.find(n => n == 1).isNone()}` testId="options"
      text (["a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p"].prepend("z",16).join("")) testId="full"
      text ([true, false, true].toggle(true).append(true).join(",")) testId="bits"
      text `${checks.join(",")}|${marked.join(",")}|${pending.join(",")}` testId="checks"
      button "Choose" press=choose testId="choose"
      button "Add" press=add testId="add"
      text `${combined.length}:${combined.map(item => item.title).join(",")}` testId="combined"
      text `${optional.length}:${optional.map(item => item.title).join(",")}` testId="optional"
      button "Clear" press=clearBatches testId="clear"
'''
cases = '''test "remove duplicates and add to front":
  expect text "rows" == "a,b,a|3,2,3"
  expect text "first" == "b 3"
  expect text "label" == "1:2"
  expect text "pairs" == "#3,#4,#2,#3,#3,#4"
  expect text "truth" == "2:true,false,false,true,true,false"
  expect text "indices" == "false|true|true"
  expect text "offsets" == "3,4,3,4"
  expect text "flags" == "true true"
  expect text "empty" == "false true"
  expect text "options" == "true true"
  expect text "full" == "zabcdefghijklmno"
  expect text "bits" == "false,true"
  expect text "checks" == "true,false,true|false,true|"
  tap "choose"
  expect text "checks" == "false|true|false"
  expect text "rows" == "b|2"
  expect text "first" == "b -1"
  expect text "label" == "missing"
  expect text "pairs" == "#2,#3"
  expect text "truth" == "0:false,true"
  expect text "indices" == "false"
  expect text "offsets" == "2,3"
  expect text "flags" == "false true"
  tap "choose"
  expect text "rows" == "a,b|3,2"
  expect text "checks" == "true,false|false,true|false,false"
  tap "add"
  expect text "checks" == "true,false|false,true|"
  expect text "rows" == "x,a,b|5,3,2"
  tap "choose"
  tap "add"
  expect text "rows" == "x,x,b|5,5,2"

test "bounded insertion":
  tap "add"
  expect text "rows" == "x,a,b|5,3,2"
  tap "add"
  expect text "rows" == "x,x,a|5,5,3"
  expect text "first" == "missing 5"
  expect text "options" == "false true"
  tap "choose"
  tap "choose"
  expect text "rows" == "a,x,x|3,5,5"

test "flatten lists of records":
  expect text "groups" == "3/2:A,B,C"
  expect text "combined" == "3:A,B,C"
  expect text "optional" == "2:X,Y"
  tap "clear"
  expect text "groups" == "0/0:"
  expect text "combined" == "0:"
  expect text "optional" == "0:"
'''


def optional_settings(compiler, cc, work, root):
    app = work / "app.contract"
    source = '''component Filters:
  state delay = none persist
  state active = none persist
  state label = none persist
  state memo: string? = some("initial") persist
  derive length = (memo ?? "").length
  derive display = `${delay ?? 8}|${active ?? true}|${label ?? "empty"}|${length}`
  action edit:
    delay = some(0)
    active = some(false)
    label = some("")
    memo = none
  view:
    button display press=edit
'''
    app.write_text(source)
    (work / "app.h").write_bytes(subprocess.check_output([compiler, app]))
    (work / "options.c").write_text(r'''#include "exact.h"
#include <assert.h>
#include <string.h>
int main(void) {
    ex_init();
    assert(ex_ready() && ex_persist_count() == 4);
    assert(!strcmp(ex_text(0), "8|true|empty|7"));
    assert(ex_press(0));
    assert(!strcmp(ex_text(0), "0|false||0"));
    const char *values[] = {"0", "false", "\"\"", "null"};
    for (int i = 0; i < 4; ++i) assert(!strcmp(ex_persist_json(i), values[i]));
    ex_init();
    ex_persist_begin();
    for (int i = 0; i < 3; ++i) assert(ex_persist_load(i, values[i], strlen(values[i])));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(0), "0|false||7"));
    ex_persist_begin();
    assert(!ex_persist_load(1, "0", 1));
    assert(!ex_persist_load(2, "false", 5));
    assert(ex_persist_load(0, "null", 4) && ex_persist_load(3, "null", 4));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(0), "8|false||0"));
    char memo[1503];
    memset(memo + 1, 'x', 1500);
    memo[0] = memo[1501] = '"';
    memo[1502] = 0;
    ex_persist_begin();
    assert(ex_persist_load(3, memo, sizeof memo - 1));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(0), "8|false||1500"));
    assert(!strcmp(ex_persist_json(3), memo));
}
''')
    subprocess.run([*cc, "-I", work, "-I", root, root / "exact.c", work / "options.c",
                    "-o", work / "options", "-lm"], check=True)
    subprocess.run([work / "options"], check=True)
    for value, expected in (("none", "type-cannot-infer"), ("delay", "type-cannot-infer"),
                            ('some("wrong")', "type mismatch")):
        app.write_text(source.replace("delay = some(0)", "delay = " + value))
        result = subprocess.run([compiler, app], capture_output=True, text=True)
        assert result.returncode == 1 and expected in result.stderr, (value, result.stderr)


def nested_settings(compiler, cc, work, root):
    app = work / "app.contract"
    app.write_text('''type Board = { rows: number[2][], picks: option<number>[] }
component App:
  state board = Board(rows=[[1,2],[],[3]], picks=[some(1),none,some(5)]) persist
  state grid: number[2][] = [[1,2],[],[3]] persist
  state names = [["a"],["b"]] persist
  state cubes = [[[1],[]],[[2,3]]] persist
  state readings: option<number>[] = [some(1), none] persist
  view:
    text `${grid.length} ${board.rows.length} ${names.length} ${cubes.length} ${readings.length}`
''')
    (work / "app.h").write_bytes(subprocess.check_output([compiler, app]))
    (work / "nested.c").write_text(r'''#include "exact.h"
#include <assert.h>
#include <string.h>

static int load(int slot, const char *wire) {
    return ex_persist_load(slot, wire, (int)strlen(wire));
}

int main(void) {
    const char *initial[] = {
        "[\"{rows:**n,picks:*?n,}\",[[[1,2],[],[3]],[1,null,5]]]",
        "[[1,2],[],[3]]", "[[\"a\"],[\"b\"]]", "[[[1],[]],[[2,3]]]", "[1,null]"
    };
    const char *saved[] = {
        "[\"{rows:**n,picks:*?n,}\",[[[5,6]],[null,0]]]",
        "[[10],[],[20,30],[]]", "[[\"new\",\"\"]]", "[[[],[4]]]", "[null,0,2]"
    };
    ex_init();
    assert(ex_ready() && ex_persist_count() == 5);
    for (int i = 0; i < 5; ++i) assert(!strcmp(ex_persist_json(i), initial[i]));
    ex_persist_begin();
    assert(!load(0, "[\"{rows:**n,picks:*?n,}\",[[[1,2,3]],[null]]]"));
    assert(!load(0, "[\"{rows:**n,picks:*n,}\",[[[1]],[2]]]"));
    assert(!load(1, "[[1,2,3]]"));
    assert(!load(1, "[[null]]"));
    assert(!load(2, "[[1]]"));
    assert(!load(3, "[[4]]"));
    assert(!load(4, "[false]"));
    for (int i = 0; i < 5; ++i) assert(load(i, saved[i]));
    assert(ex_persist_apply() && ex_ready());
    assert(!strcmp(ex_text(0), "4 1 1 1 3"));
    for (int i = 0; i < 5; ++i) assert(!strcmp(ex_persist_json(i), saved[i]));
}
''')
    subprocess.run([*cc, "-I", work, "-I", root, root / "exact.c", work / "nested.c",
                    "-o", work / "nested", "-lm"], check=True)
    subprocess.run([work / "nested"], check=True)


def live_settings(compiler, cc, work, root):
    app = work / "app.contract"
    app.write_text('''type Message = { id: string, body: string }
type Window = { rows: Message[], conversation: string, earlier: string, later: string, anchor: string, total: number, unread: number, queued: number }
type Connection = { status: string, serial: number }
type Change = { op: string, conversation: string }
component Inbox:
  state online = 7 persist
  state connected = true persist
  state room = "" persist
  state shown = false persist
  resource page = loadWindow(room, "") with 1 when shown as shape Window else empty()
  resource feed = events(room, 0) when shown && connected as shape Connection else empty() transient
  mutation message as shape Change
  action enter:
    send message = change("seed", "1000", "")
    room = "1000"
    shown = true
    connected = false
  view:
    column:
      button "Enter" press=enter
      text `${room} ${shown} ${connected} ${page.total}`
''')
    (work / "app.h").write_bytes(subprocess.check_output([compiler, app]))
    (work / "inbox.c").write_text('''#include "exact.h"
#include <assert.h>
#include <string.h>
int main(void) {
    ex_init();
    assert(ex_ready() && ex_persist_count()==1);
    assert(!strcmp(ex_persist_key(0),"exact:persist:v1::online"));
    ex_store_client("00000000000000000000000000000001");
    assert(ex_press(1));
    unsigned char data[512];
    int size=ex_store_size();
    assert(size>0 && size<=(int)sizeof data);
    memcpy(data,ex_store_data(),size);
    ex_init();
    ex_persist_begin();
    assert(ex_persist_load(0,"12",2) && ex_persist_apply());
    assert(ex_store_load(data,size));
    assert(!strcmp(ex_text(2),"1000 true false 1000"));
    assert(!strcmp(ex_persist_json(0),"12"));
}
''')
    subprocess.run([*cc, "-I", work, "-I", root, root / "exact.c", work / "inbox.c",
                    "-o", work / "inbox", "-lm"], check=True)
    subprocess.run([work / "inbox"], check=True)


def main(compiler):
    root = Path(__file__).resolve().parent.parent
    cc = shlex.split(os.environ.get("HOSTCC", "cc"))
    flags = shlex.split(os.environ.get("CFLAGS", "-std=c23 -Wall -Wextra"))
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        app = work / "app.contract"
        rust = os.environ.get("RUST_EXACT")
        if rust:
            app.write_text(program)
            (work / "app.test.contract").write_text(cases)
            report = subprocess.check_output([rust, "test", "app.test.contract"], cwd=work, text=True)
            assert "3 tests, 0 failed" in report.splitlines(), report
        app.write_text(program + "\n" + cases)
        (work / "app.h").write_bytes(subprocess.check_output([compiler, app]))
        subprocess.run([*cc, *flags, "-DEX_TEST", "-I", tmp, root / "exact.c", root / "headless.c",
                        "-o", work / "check", "-lm"], check=True)
        assert subprocess.check_output([work / "check"], text=True).strip() == "3 tests, 0 failures"
        # Persist both boolean forms alongside a list larger than the default capacity.
        source = program.replace(' = [true, false, true]', ' = [true, false, true] persist')
        source = source.replace('  derive names', '  state readings: number[18] = [] persist\n  derive names')
        app.write_text(source.replace(' = [false, true]', ' = [false, true] persist'))
        (work / "app.h").write_bytes(subprocess.check_output([compiler, app]))
        (work / "restore.c").write_text('''#include "exact.h"
#include <assert.h>
#include <string.h>
int main(void) {
    ex_init();
    assert(ex_ready() && ex_persist_count()==3);
    assert(!strcmp(ex_persist_json(0),"[true,false,true]"));
    assert(!strcmp(ex_persist_json(1),"[false,true]"));
    ex_persist_begin();
    assert(!ex_persist_load(0,"[1]",3));
    assert(!ex_persist_load(1,"[0]",3));
    assert(ex_persist_load(0,"[false,true]",12));
    assert(ex_persist_load(1,"[true]",6));
    const char readings[] = "[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17]";
    assert(ex_persist_load(2,readings,sizeof readings-1));
    assert(ex_persist_apply() && ex_ready());
    assert(!strcmp(ex_persist_json(0),"[false,true]"));
    assert(!strcmp(ex_persist_json(1),"[true]"));
    assert(!strcmp(ex_persist_json(2),readings));
}
''')
        subprocess.run([*cc, *flags, "-I", tmp, "-I", root, root / "exact.c", work / "restore.c",
                        "-o", work / "restore", "-lm"], check=True)
        subprocess.run([work / "restore"], check=True)
        optional_settings(compiler, [*cc, *flags], work, root)
        nested_settings(compiler, [*cc, *flags], work, root)
        live_settings(compiler, [*cc, *flags], work, root)
        for value in ("prepend(1, 0)", "prepend(1, 1.5)", "toggle(1, -1)", "toggle(1, 2 + 1)",
                      "append(1, 3)", "some(v => v)", "every(v => v)", 'toggle("bad")',
                      "find(v => true).isNone(1)", "toggle(1, 3000000000.5)"):
            app.write_text(f'component App:\n  derive bad = [1, 2].{value}\n  view:\n    text "Bad"\n')
            result = subprocess.run([compiler, app], capture_output=True, text=True)
            assert result.returncode == 1 and "app.contract:2:" in result.stderr, (value, result)
    print("Scalar lists, predicates and invalid method arguments passed")


if __name__ == "__main__":
    main(sys.argv[1])
