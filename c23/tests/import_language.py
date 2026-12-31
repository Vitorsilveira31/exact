"""Contract imports, styles, actions and route declarations."""

from pathlib import Path
import codecs
import json
import os
import shlex
import subprocess

c23 = Path(__file__).resolve().parents[1]


class ImportLanguage:
    def test_nested_predicates(self):
        source = '''type Badge = { tags: string, score: number }
fn selectRows(rows: Badge[], low: number) -> Badge[]:
  rows.filter((row, i) => row.tags.split(",").filter((tag, j) => i == j && tag.length >= low).length > 0)
component Scores:
  state entries: Badge[] = [Badge(tags="a,c",score=1), Badge(tags="d,ef",score=2)]
  state threshold = 1
  derive kept = selectRows(entries, threshold)
  derive correct = kept.every((row, i) => row.tags.split(",").some((tag, j) => j == i && tag.length == row.score))
  derive second = kept.some((row, i) => i == 1 && row.score == 2)
  action raise:
    threshold = threshold + 1
  view:
    button `${kept.length} ${correct} ${second}` press=raise testId="scores"
'''
        self.run_app(self.generate(source, "--target", "linux"), r'''
int main(void) {
    ex_init();
    int node = find("scores");
    if (strcmp(ex_text(node), "2 true true")) return 1;
    if (!ex_press(node) || strcmp(ex_text(node), "1 false false")) return 2;
    return !ex_press(node) || strcmp(ex_text(node), "0 true false");
}
''')
        self.generate(source.replace("i == 1 && row.score == 2", "row.score"),
                      refusal="predicate must return bool")

    def test_optional_record_fields(self):
        source = """type Snapshot = { title: option<string>, total: option<number>, visible: option<bool> }
component Editor:
  state amount: number? = some(0)
  state caption: string? = some("")
  state active: bool? = some(false)
  derive data = Snapshot(visible=active, total=amount, title=caption,)
  action clear:
    amount = none
    caption = none
    active = none
  view:
    column:
      text `[${data.title ?? "empty"}] ${data.total ?? 7} ${data.visible ?? true}` testId="result"
      button "Clear" press=clear testId="clear"
"""
        for target in ("linux", "web"):
            self.run_app(self.generate(source, "--target", target), r"""
#include <assert.h>
int main(void) {
    ex_init();
    assert(!strcmp(ex_text(find("result")), "[] 0 false"));
    assert(ex_press(find("clear")));
    assert(!strcmp(ex_text(find("result")), "[empty] 7 true"));
}
""")
        self.generate(source.replace("total=amount", "total=active"), refusal="type mismatch")

    def test_long_literal_lists(self):
        source = """component Sample:
  derive values = [4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72]
  derive label = ["a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p","q"].join("/")
  view:
    column:
      text label testId="title"
      for value in values key=value:
        text `Row ${value}`
"""
        self.run_app(self.generate(source, "--target", "linux"), r"""
#include <assert.h>
int main(void) {
    ex_init();
    assert(!strcmp(ex_text(find("title")), "a/b/c/d/e/f/g/h/i/j/k/l/m/n/o/p/q"));
    int rows = 0;
    for (int i=0; i<ex_count(); ++i)
        if (ex_visible(i) && !strncmp(ex_text(i), "Row ", 4)) {
            char label[32];
            snprintf(label, sizeof label, "Row %d", ++rows * 4);
            assert(!strcmp(label, ex_text(i)));
        }
    assert(rows == 18);
}
""")

    def test_record_list_arguments(self):
        source = """type Record = { flags: bool[1], ages: number[2] }
component App:
  derive a = Record(flags=[true], ages=[1,2])
  view:
    text `${a.flags.length} ${a.ages.length}` testId="size"
"""
        self.run_app(self.generate(source), r"""
#include <assert.h>
int main(void) {
    ex_init();
    assert(!strcmp(ex_text(find("size")), "1 2"));
}
""")
        for invalid in (source.replace("[true]", "[true,false]"), source.replace("[1,2]", "[1,2,3]")):
            self.generate(invalid, refusal="type-argument")
        self.generate(source.replace("[true]", "[1]"), refusal="type mismatch")

    def test_sized_record_lists(self):
        source = """type Dataset = { values: number[32] }
component Sample:
  derive panel = Dataset(values=VALUES)
  view:
    text `${panel.values.length}` testId="count"
""".replace("VALUES", str(list(range(26))))
        for capacity in ("32", ""):
            self.run_app(self.generate(source.replace("[32]", f"[{capacity}]")), r"""
#include <assert.h>
int main(void) {
    ex_init();
    assert(ex_ready() && !strcmp(ex_text(find("count")), "26"));
}
""")

    def test_record_width(self):
        def draft(width):
            fields = ", ".join(f"f{i}: number" for i in range(1, width - 1))
            values = ", ".join(f"f{i}={i}" for i in range(1, width - 1))
            return f'''type Draft = {{ title: string, {fields}, code: string }}
component App:
  state draft = Draft(title="first", {values}, code="last")
  action apply:
    draft = draft with {{ title: draft.code, f1: draft.f1 + 1 }}
  view:
    column:
      input bind=draft.code aria-label="Code" testId="code"
      button "Apply" press=apply testId="apply"
      text `${{draft.title}} ${{draft.f1}} ${{draft.f{width - 2}}} ${{draft.code}}` testId="summary"
'''
        self.assertNotIn(b"EX_OBJECT_FIELDS", self.generate(draft(24)))
        self.assertIn(b"#define EX_OBJECT_FIELDS 25\n", self.generate(draft(25)))
        self.generate(draft(97), refusal="too many shape members")
        header = self.generate(draft(96))
        self.run_app(header, r'''
#include <assert.h>
int main(void) {
    ex_init();
    assert(ex_ready() && !strcmp(ex_text(find("summary")), "first 1 94 last"));
    assert(ex_input(find("code"), "saved") && ex_press(find("apply")));
    assert(!strcmp(ex_text(find("summary")), "saved 2 94 saved"));
    assert(ex_input(find("code"), "next"));
    assert(!strcmp(ex_text(find("summary")), "saved 2 94 next"));
}
''')
        # The source supplies the base record without a local constructor.
        shape = draft(96).split("component App:")[0]
        source = shape + '''source load() -> Draft:
  url "https://example.org/entry"
component App:
  resource raw = load() as shape Draft
  derive revised = raw with { code: "done" }
  view:
    text revised.code
'''
        self.assertIn(b"#define EX_OBJECT_FIELDS 96\n", self.generate(source))
        self.assertNotIn(b"EX_OBJECT_FIELDS", self.generate(source.replace('raw with { code: "done" }', "raw")))

    def test_catalog_scroll_binding(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in (self.entry.name, "product.contract"):
                (self.root / child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        product = (shop / "product.contract").read_text()
        screen = self.root / "product.contract"
        action = "  action paged("
        page = "    page = e.clientWidth > 0 ? round(x / e.clientWidth) : 0"
        other = "  action unbound(x: number, y: number, e: ScrollEvent):\n    offset = y\n\n"
        edited = product.replace("state page = 0", "state page = 0\n  state offset = 0")
        edited = edited.replace(action, other + action).replace("i == page", "page == i")
        edited = edited.replace("detail.title, role=", '`${page}|${offset}`, role=')
        screen.write_text(edited)
        self.generate(source)
        both = edited.replace(page, "    offset = x\n" + page)
        screen.write_text(both.replace("page == i", "page == i || offset == i"))
        self.generate(source, refusal="ambiguous scroll position")
        for order, writes in (("original", None), ("first", page + "\n    offset = x"),
                              ("last", "    offset = x\n" + page)):
            with self.subTest(position=order):
                screen.write_text(edited.replace(page, writes) if writes else product)
                self.run_app(self.generate(source), r'''
int main(int argc, char **argv) {
    ex_init();
    if (argc != 2 || !ex_ready() || !ex_go("/product/hearthline-jacket")) return 1;
    int gallery = find("product-carousel");
    if (!ex_shop_scroll(gallery, 100, 100) || ex_shop_scroll(gallery, 110, 100)) return 2;
    if (ex_shop_scroll(gallery, 10000, 100) || !ex_ready()) return 3;
    if (strcmp(ex_text(find("product-title")), argv[1])) return 4;
    return !ex_shop_scroll(gallery, 0, 100);
}
''', "1|100" if writes else "Hearthline Jacket")

    def test_sheet_order_projection(self):
        source = '''type Item = { source: string, result: string, address: string, issue: bool, numeric: bool, sourceBytes: number, valueBytes: number }
type Row = { index: number, cells: Item[] }
type Edit = { row: number, column: number, text: string, fill: string, height: number, width: number }
type Grid = { start: number, rows: Row[], columns: string[] }
type Source = { csv: bool, text: string }
type Order = { descending: string, ascending: string }
component Scoreboard:
  state cache: Row[] = []
  state changes: Edit[] = []
  resource report = calculate("seed", changes, false, cache, 0) as shape Grid else empty()
  resource request = tableText() as shape Source else empty()
  resource ranking = sortRows(report.rows.slice(1, 30).map((entry, i) => `${i}:${entry.index}`)) when !pending(report) as shape Order else empty()
  action reload:
    refresh ranking
  view:
    column:
      button request.text press=reload testId="again"
      text ranking.ascending testId="keys"
'''
        # A projection over rows can exceed the 26-column limit on text lists.
        rows = [{"index": i, "cells": []} for i in range(4, 36)]
        data = json.dumps({"start": 4, "columns": [], "rows": rows})
        keys = json.dumps([[f"{i}:{i + 5}" for i in range(29)]], separators=(",", ":"))
        self.run_app(self.generate(source, "--target", "linux"), r'''
#include <assert.h>
static void reply(int slot, const char *data) {
    assert(ex_sheet_reply(slot, ex_sheet_token(slot), data, (int)strlen(data)));
}
int main(int argc, char **argv) {
    assert(argc == 3);
    ex_init();
    assert(!strcmp(ex_sheet_args(0), "[]"));
    assert(!strcmp(ex_sheet_args(1), "[\"seed\",[],false,[],0]"));
    assert(!ex_sheet_token(2));
    reply(0, "{\"text\":\"Again\",\"csv\":false}");
    reply(1, argv[1]);
    assert(!strcmp(ex_sheet_args(2), argv[2]));
    reply(2, "{\"ascending\":\"01\",\"descending\":\"10\"}");
    assert(!strcmp(ex_text(find("keys")), "01"));
    assert(ex_press(find("again")) && ex_sheet_token(2) && !ex_sheet_token(1));
}
''', data, keys)
        self.generate(source.replace("`${i}:${entry.index}`", "entry.index"),
                      "--target", "linux", refusal="expected string")

    def test_schedule_activity_kinds(self):
        original = c23.parent / "apps/caltrain"
        for child in original.iterdir():
            if child.name not in (self.entry.name, "app.json"):
                (self.root / child.name).symlink_to(child)
        manifest = json.loads((original / "app.json").read_text())
        manifest["live_activities"][0]["kind"] = "commute"
        manifest["live_activities"][1]["kind"] = "notice"
        manifest["live_activities"].reverse()
        (self.root / "app.json").write_text(json.dumps(manifest))
        source = (original / self.entry.name).read_text().replace('"departure"', '"commute"')
        self.run_app(self.generate(source, "--target", "android"), r'''
#include <assert.h>
int main(void) {
    ex_init();
    assert(ex_activity_enable(1787915400000.));
    assert(ex_press(find("start-activity")) && !strcmp(ex_activity_kind(),"commute"));
    assert(ex_activity_ack(ex_activity_token(),"work",0) && find("delay-train")>=0);
    assert(ex_activity_restore("work",0,0) && ex_press(find("delay-train")));
    assert(!strcmp(ex_activity_kind(),"commute") && ex_activity_ack(ex_activity_token(),"work",0));
    assert(ex_press(find("start-alert")) && !strcmp(ex_activity_kind(),"service-alert"));
    assert(ex_activity_ack(ex_activity_token(),"alert",0) && find("end-alert")<0);
}
''')

    def test_partial_schedule_queries(self):
        self.entry.with_suffix(".json").write_text('{"rust":{"module":{"package":"transit"}}}')
        source = '''type Origin = { lat: number, lon: number }
type Place = { id: string, name: string, zone: number, distance: number }
component Journey:
  resource here = defaultLocation() as shape Origin
  resource chosen = station("paloalto", here) as shape Place
  view:
    text chosen.name
'''
        header = self.generate(source, "--target", "android")
        self.assertIn(b"train_stop(", header)
        self.assertNotIn(b"EX_WORKER_READS", header)
        shadow = 'source search() -> string:\n  url "https://example.org/search"\n'
        self.assertEqual(header, self.generate(shadow + source, "--target", "android"))
        for mutation in ("lat: string", "distance: string"):
            with self.subTest(mutation=mutation):
                changed = source.replace(mutation.replace("string", "number"), mutation)
                header = self.generate(changed, "--target", "android")
                self.assertNotIn(b"EX_CALTRAIN", header)
                self.assertIn(b"#define EX_WORKER_READS 2", header)
        independent = source.replace('station("paloalto", here)', 'station("a", "b")')
        self.assertIn(b"#define EX_WORKER_READS 2", self.generate(independent, "--target", "android"))
        board = '''type Point = { lat: number, lon: number }
type Trip = { id: string, train: number, service: string, headsign: string, at: number }
component Journey:
  resource home = defaultLocation() as shape Point
  resource calendar = board(2, true, 4) as shape Trip[]
  view:
    text calendar.length
'''
        self.assertIn(b"#define EX_WORKER_READS 2", self.generate(board, "--target", "android"))
        active = board.replace("2, true, 4", '"sf", "north", 4')
        self.assertIn(b"train_board(", self.generate(active, "--target", "android"))

    def test_partial_guide_queries(self):
        source = self.duo_example() + "  view:\n    text reports.length\n"
        for line in source.splitlines(keepends=True):
            if not line.startswith("  resource ") or "keyboardRows(" in line:
                continue
            with self.subTest(omitted=line):
                header = self.generate(source.replace(line, ""), "--web")
                self.assertIn(b"#define EX_DUO 1", header)
        local = 'source feed() -> Story[]:\n  url "https://example.org/feed"\n'
        custom = source.replace("component App:", local + "component App:")
        custom = custom.replace("feed() as shape Story[]", "feed() as shape Story[] else empty()")
        header = self.generate(custom, "--web")
        self.assertIn(b"#define EX_HTTP_SOURCES 1", header)
        self.assertIn(b"#define EX_DUO 1", header)
        self.assertNotIn(b"&duo_feed", header)

    def test_unrelated_queries_with_matching_names(self):
        source = self.duo_example().replace("id: number", "id: string")
        header = self.generate(source + '  view:\n    text "Ready"\n', "--target", "android")
        self.assertNotIn(b"EX_DUO", header)
        self.assertIn(b"#define EX_WORKER_READS 5", header)
        ordinary = '''type Row = { id: number }
component Store:
  resource stock = items() as shape Row[]
  resource changes = feed() as shape Row[]
  view:
    text "Ready"
'''
        self.assertIn(b"#define EX_WORKER_READS 2", self.generate(ordinary, "--target", "android"))

    def test_remote_screen_parameter(self):
        source = ('source readFeed(section: string) as remote X3RS:\n'
                  '  url "https://sdui-demo.example/api/screen?section={section}"\n')
        app = 'component App:\n  view:\n    text "Open"\n'
        self.assertEqual(self.generate(app, "--web"), self.generate(source + app, "--web"))
        read = '  resource feed = readFeed("overview") when true as remote X3RS else empty() keep\n'
        bound = source + app.replace("  view:", read + "  view:")
        header = self.generate(bound, "--web")
        self.assertIn(b"#define EX_SDUI 1", header)
        renamed = bound.replace("section: string", "tab: string")
        with self.subTest(change="parameter and placeholder"):
            self.assertEqual(header, self.generate(renamed.replace("{section}", "{tab}"), "--web"))
        for old, new in (("section: string", "tab: string"), ("sdui-demo.example", "other.example"),
                         ("/api/screen", "/api/feed"), ("?section=", "?tab=")):
            with self.subTest(change=new):
                self.generate(bound.replace(old, new), "--web", refusal="sdui-demo.example/api/screen?section=")

    def test_shared_post_endpoint(self):
        source = '''type Note = { search: string }
api desk:
  url "https://notes.example/read"
  method "POST"
  header "Content-Type" "application/json"
  body json
  source lookup(key: string) -> Note:
    pointer "/data"
component Desk:
  resource note = desk.lookup("abc") else empty()
  view:
    text note.search testId="value"
'''
        header = self.generate(source, "--web")
        self.assertNotIn(b"#define EX_SHOP", header)
        extra = '''type Options = { id: string }
type Overview = { collections: number, products: number }
type Row = { collection: string }
'''
        declarations = "".join(
            f'  source {op}(a: string, b: string, params: Options) -> {result}:\n    pointer "/data"\n'
            for op, result in (("counts", "Overview"), ("labels", "Row"), ("find", "Note"))
        )
        unrelated = extra + source.replace("component Desk:", declarations + "component Desk:")
        self.assertNotIn(b"#define EX_SHOP", self.generate(unrelated, "--web"))
        for url in ("http://notes.example", "https://user@notes.example", "https://notes.example/{key}"):
            self.generate(source.replace("https://notes.example/read", url), "--web", refusal="HTTPS")
        self.run_app(header, r'''
int main(void) {
    ex_init();
    if (ex_request_count() != 1 || strcmp(ex_request_url(0), "https://notes.example/read") ||
        strcmp(ex_request_method(0), "POST") || strcmp(ex_request_body(0), "{\"key\":\"abc\"}")) return 1;
    const char *data = "{\"data\":{\"search\":\"Page 2\"}}";
    return !ex_respond(0, ex_request_token(0), data, strlen(data)) ||
           strcmp(ex_text(find("value")), "Page 2");
}
''')

    def test_catalog_requires_distinct_operations(self):
        api = '''type Item = { title: string }
type Rows = { nodes: Item[] }
type Shelf = { products: Rows }
type Mixed = { collections: Rows, products: Rows, collection: Shelf, search: Rows }
type Index = { collections: Rows, products: Rows }
type Section = { collection: Shelf }
type Results = { search: Rows }
type Filters = { key: string }
type Browse = { after: string?, first: number, handle: string, sortKey: string, reverse: bool }
type Find = { first: number, after: string?, query: string }
api desk:
  url "https://notes.example/read"
  method "POST"
  header "Content-Type" "application/json"
  body json
'''
        def read(method, variables, result, pointer="/data"):
            return (f"  source {method}(a: string, b: string, input: {variables}) -> {result}:\n"
                    f'    pointer "{pointer}"\n')

        index = read("index", "Filters", "Index")
        browse = read("browse", "Browse", "Section")
        find = read("find", "Find", "Results")
        for operations in (read("combined", "Filters", "Mixed"), index + browse,
                           index + browse + read("find", "Filters", "Results"),
                           index + read("browse", "Find", "Section") + find,
                           index + browse + read("find", "Find", "Results", "/pages")):
            with self.subTest(operations=operations):
                source = api + operations + 'component Desk:\n  view:\n    text "Directory"\n'
                self.assertNotIn(b"#define EX_SHOP", self.generate(source, "--web"))

        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        original = (shop / "app.contract").read_text()
        before, methods = original.split("  source ", 1)
        first, second, third, rest = methods.split("  source ", 3)
        changed = before + "  source " + "  source ".join((third, first, second, rest))
        for old, new in (("home", "front"), ("collection", "shelf"), ("search", "results")):
            changed = changed.replace("source " + old + "(", "source " + new + "(")
            changed = changed.replace("shopApi." + old + "(", "shopApi." + new + "(")
        expected = self.generate(original, "--web")
        self.assertIn(b"#define EX_SHOP 1", expected)
        self.assertTrue(self.generate(changed, "--web") == expected)

    def test_named_callback_argument(self):
        source = (c23.parent / "web/tests/routes/widgets.contract").read_text()
        named = self.generate(source, "--web")
        anonymous = self.generate(source.replace("pick: action(value: string)", "pick: action(string)"), "--web")
        self.assertEqual(named, anonymous)
        self.assertIn(b'aria-colindex', named)

    def test_function_list_types(self):
        source = '''type Row = { id: number }
fn sizes(nums: number[], flags: bool[], rows: Row[]) -> number = nums.length + flags.length + rows.length
fn series(n: number) -> number[]:
  if n > 0:
    range(n)
  else:
    []
fn forward(n: number) -> number[] = n > 0 ? range(n) : []
fn reverse(n: number) -> number[] = n <= 0 ? [] : range(n)
component App:
  view:
    column:
      text (sizes([], [], []) + sizes(series(3), [true], [Row(id=1)]) + series(0).length).toString() testId="total"
      text (forward(4).length + reverse(3).length + forward(0).length + reverse(0).length).toString() testId="ranges"
'''
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    return strcmp(ex_text(find("total")), "5") || strcmp(ex_text(find("ranges")), "7");
}
''')
        typed = 'fn asText(v: string[]) -> string[] = v\n' + source.replace("sizes([],", "sizes(asText([]),")
        self.generate(typed, refusal="type mismatch")
        self.generate(source.replace("[] : range(n)", "[false] : range(n)"), refusal="type mismatch")

    def test_function_let_shadowing(self):
        source = '''fn wrap(val: string, upper: bool, ) -> string:
  let val = val + "!"
  let val = upper ? val.toUpperCase() : val
  val
component App:
  state word = "go"
  view:
    text wrap(word, word == "go", ) testId="label"
'''
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    return strcmp(ex_text(find("label")), "GO!");
}
''')
        self.generate(source.replace("let val =", "let some =", 1), refusal="syntax-expected-name")

    def test_function_argument_order(self):
        fn = 'fn pair(a: string, b: string?) -> string = a + (b ?? "tail")\n'
        self.generate(fn + 'component App:\n  view:\n    text pair("a", none)\n')
        for args, error in [('', 'type-arity'), ('"a",', 'type-arity'), ('"a", none, "b"', 'type-arity'),
                            ('a="a", b=none', 'type-named-argument'), ('"a", b=none', 'type-named-argument')]:
            with self.subTest(args=args):
                view = f'component App:\n  view:\n    text pair({args})\n'
                self.generate(fn + view, refusal=error)

    def test_pan_release_payload(self):
        source = (c23.parent / "host/linux/trials/gtk/hold.contract").read_text()
        hold = 'gesture="long-press(duration=0.35); pan; sequence(0, 1)" longpress=lift'
        self.generate(source, "--web")
        # contract/lower/src/dataset_tests.rs allows bound arguments and
        # directional clauses. A layout pan supplies no travel or index.
        bound = source.replace("place(vx:", "place(id: number, vx:").replace(
            "panrelease=place", "panrelease=place(7)")
        pans = 'gesture="pan(x, cross-slop=30); pan(y, slop=30, cross-slop=12)"'
        self.generate(bound.replace(hold, pans), "--web")
        move = "  action move(x: number, y: number):\n    speed = x - y\n"
        source = source.replace("  action reset:", move + "  action reset:")
        for value in ("", 'gesture="tap(taps=2)"', 'gesture=(holds == 0 ? "pan(x)" : "pan(y)")',
                      'gesture="pan" pan=move'):
            with self.subTest(value=value):
                self.generate(source.replace(hold, value), "--web", refusal="panrelease with a PanEvent")

    def test_mode_pins(self):
        fixture = c23.parent / "web/tests/fixtures/mode-viewport"
        app = (fixture / "app.contract").read_text()
        self.generate(app, "--web", refusal="forma-mode")
        (self.root / "app.forma").write_bytes((fixture / "app.forma").read_bytes())
        self.generate(app, "--web")
        for value in ("wrong=roomy", "density=wrong", "density=roomy, density=compact", "density:roomy"):
            with self.subTest(value=value):
                self.generate(app.replace("density=compact", value), "--web", refusal="forma-mode")
        self.generate(app.replace("density=compact", ""), "--web")
        self.generate(app.replace('on ? ', '"ok" == "ok" ? '), "--web")
        self.generate(app.replace("density=compact", r"density=\u0063ompact"), "--web")

    def test_writing_suggestions(self):
        def view(node):
            return f'component App:\n  view:\n    {node}\n'

        source = view('input writingsuggestions=false aria-label="Name"')
        self.generate(source, "--web")
        for target in ("linux", "android"):
            self.generate(source, "--check", target, refusal="writingsuggestions")
        self.generate(source.replace("false", '"maybe"'), "--web", refusal="lower-attr-value")
        for node in ('text "Name"', 'input type="checkbox"', 'input type="date"', 'input type="range"'):
            with self.subTest(node=node):
                self.generate(view(node + " writingsuggestions=true"), "--web", refusal="lower-attr-tag")

    def test_length_aliases(self):
        fixture = c23.parent / "engine/core-products/fixtures/length-alias"
        app = (fixture / "app.contract").read_text()
        design = (fixture / "app.forma").read_text()
        theme = self.root / "app.forma"
        (self.root / "app.json").write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
        self.generate(app, "--web", refusal="forma-unknown-token")
        self.generate(app.replace("corner.card", "radius.xl"), "--web", refusal="forma-unknown-token")

        # Read the same resolved value as the Web style projection.
        probe = self.root / "probe.c"
        probe.write_text('''#include "exact.h"
#include <stdio.h>
#include <string.h>
int main(void) {
    ex_init();
    for (int j=0;j<ex_style_count(0);++j) {
        const char *value=ex_style_value(0,j);
        for (int k=0;k<ex_token_count();++k)
            if (!strcmp(value,ex_token_name(k))) value=ex_token_value(0,k,0);
        if (!strcmp(ex_style_key(0,j),"border-radius") || !strcmp(ex_style_key(0,j),"padding-left"))
            puts(value);
    }
}
''')
        cc = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))

        def check(text, expected):
            (self.root / "app.h").write_bytes(self.generate(text, "--web"))
            exe = self.root / "probe"
            subprocess.run([*cc, "-I", self.root, "-I", c23, c23 / "exact.c", probe,
                            "-o", exe, "-lm"], check=True)
            self.assertEqual(subprocess.check_output([exe], text=True).splitlines(), expected)

        card = app.replace("column ", 'column padding-left="card.inset" ')
        check(card.replace("card.inset", "space.xs").replace("corner.card", "radius.lg"), ["4px", "12px"])
        theme.write_text(design)
        check(app, ["12px"])
        conditional = app.replace("  view:", "  state on = true\n  view:")
        self.generate(conditional.replace('"corner.card"', '(on ? "corner.card" : "missing.card")'),
                      "--web", refusal="forma-unknown-token")
        theme.write_text(design + "  card.inset: length = space.xs\n  radius.lg: length = 18px\n")
        check(card, ["4px", "18px"])
        for value, error in [("radius.xl", "forma-unknown-token"), ("corner.card", "forma-cycle")]:
            theme.write_text(design.replace("radius.lg", value))
            self.generate(app, "--web", refusal=error)
        theme.write_text(design.replace(": length = radius.lg", " = #123456"))
        self.generate(app, "--web", refusal="forma-kind")

    def test_action_snapshot(self):
        app = (c23.parent / "web/tests/fixtures/repeated-write-snapshot.contract").read_text()
        self.generate(app, "--web", refusal="analyze-read-after-assign")
        def action(text):
            return app.replace("n = 2\n    n = n + n", text)
        for body in ("n = n + 2", "n = n\n    n = n + n", "let old = n\n    n = 2\n    n = old",
                     "if n > 0:\n      n = 2\n    else:\n      n = n + 1"):
            with self.subTest(body=body):
                self.generate(action(body), "--web")
        for body in ("n = 2\n    let old = n", "n = 1\n    if n > 0:\n      n = 2",
                     "n = 1\n    if true:\n      n = n + 2"):
            with self.subTest(body=body):
                self.generate(action(body), "--web", refusal="analyze-read-after-assign")
        derived = action("n = 1\n    seen = twice").replace(
            "  action blow:", "  state seen = 0\n  derive twice = n + n\n  action blow:")
        self.generate(derived, "--web", refusal="analyze-read-after-assign")
        self.generate(derived.replace("n = 1\n    seen = twice", "seen = twice\n    n = 1"), "--web")
        self.generate(derived.replace("n = 1\n    seen = twice", "let old = twice\n    n = 1\n    seen = old"), "--web")

    def test_password_address(self):
        source = (c23.parent / "web/tests/routes/visit-resource.contract").read_text()
        alias = source.replace("  derive argument", "  derive alias = draft\n  derive argument")
        fixed = source.replace("read(argument)", 'read("fixed")')
        for label, text in (
            ("derived", source),
            ("direct", source.replace("read(argument)", "read(draft)")),
            ("bound", source.replace("value=draft input=edit", "bind=draft")),
            ("order", source.replace('type="password" value=draft', 'value=draft type="password"')),
            ("escaped", source.replace("{id}", r"\u007bid\u007d")),
            ("aliases", alias.replace("value=draft", "value=alias")),
            ("one-time code", source.replace('type="password"', 'autocomplete="one-time-code"')),
            ("card", source.replace('type="password"', 'autocomplete="cc-number"')),
            ("payment", source.replace('type="password"', 'autocomplete="section-a billing CC-CSC"')),
            ("image", fixed.replace('      input type=', '      image argument alt="Cover"\n      input type=')),
            ("route", fixed.replace('  view:', '  action next:\n    nav = push(nav, path("item", draft))\n  view:')),
            ("toggle", source.replace('type="password"', 'type=(draft == "" ? "password" : "text")')),
            ("link", fixed.replace('      input type=',
                                   '      link href=argument:\n        text "Open"\n      input type=')),
        ):
            with self.subTest(label=label):
                self.generate(text, "--web", refusal="web.credential-in-address")
        self.generate(source.replace('type="password"', 'type="text"'), "--web")
        self.generate(source.replace('type="password"', 'autocomplete="username webauthn"'), "--web")
        self.generate(fixed, "--web")
        self.generate(alias.replace('derive alias = draft', 'derive alias = "hello"')
                      .replace("read(argument)", "read(alias)"), "--web")

    def test_cached_import(self):
        (self.root / "labels.contract").write_text('fn label() -> string = "A"\n')
        self.generate('use label from "./labels.contract"\n'
                      'use absent from "./labels.contract"\n'
                      'component App:\n  view:\n    text "test"\n', refusal="missing local export 'absent'")

    def test_local_names(self):
        for side in ("left", "right"):
            (self.root / (side + ".contract")).write_text(
                'type Label = { value: string }\n'
                f'fn title() -> string = "{side}"\n'
                'component Card:\n  view:\n    text display()\n'
                'fn display() -> string = title()\n')
        header = self.generate('use { Card as Left, Label as LeftLabel } from "./left.contract"\n'
                               'use Card as Right, title as rightTitle from "./right.contract"\n'
                               'component App:\n  derive label = LeftLabel(value=rightTitle())\n'
                               '  view:\n    column:\n      Left()\n      Right()\n      text label.value\n')
        (self.root / "app.h").write_bytes(header)
        command = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
        exe = self.root / "run"
        subprocess.run([*command, "-I", self.root, c23 / "exact.c", c23 / "headless.c", "-o", exe, "-lm"], check=True)
        self.assertEqual(subprocess.check_output([exe], text=True).splitlines()[1:],
                         ["  text [] left", "  text [] right", "  text [] right"])

    def test_private_names(self):
        (self.root / "labels.contract").write_text('fn title() -> string = "Private"\nfn label() -> string = title()\n')
        self.generate('use label from "./labels.contract"\ncomponent App:\n  view:\n    text title()\n',
                      refusal="unknown function 'title'")

    def test_styles(self):
        (self.root / "style.contract").write_text('style Accent:\n  padding=13\n')
        (self.root / "second.contract").write_text('style Accent:\n  padding=7\n')
        header = self.generate('use Accent as Mark from "./style.contract"\n'
                               'use Accent as Small from "./second.contract"\n'
                               'style Big = Mark with:\n  gap=5\n'
                               'component App:\n  view:\n    column class=Big:\n'
                               '      column class=Small:\n        text "Hello"\n')
        self.assertIn(b".padding=13,.gap=5", header)
        self.assertIn(b".padding=7,.gap=0", header)

    def test_nested_imports(self):
        child = self.root / "parts"
        child.mkdir()
        (self.root / "common.contract").write_text('fn title() -> string = "ok"\n')
        (child / "header.contract").write_text(
            'use title from "../common.contract"\ncomponent Header:\n  view:\n    text title()\n')
        self.generate('use Header from "./parts/header.contract"\n'
                      'use title from "./common.contract"\ncomponent App:\n  view:\n    Header()\n')
        self.generate('use Header from "../other.contract"\n', refusal="outside the app")
        (child / "header.contract").write_text('use Other from "./loop.contract"\n')
        (child / "loop.contract").write_text('use Header from "./header.contract"\n')
        self.generate('use Header from "./parts/header.contract"\n', refusal="circular local import")

    def test_bounded_catalogue(self):
        app = (c23.parent / "web/tests/workloads/inbox.contract").read_text()
        large = self.generate(app.replace("range(127)", "range(2000)"), "--web")
        self.assertIn(b"#define EX_STRING_ROWS 2000", large)
        self.assertIn(b"#define EX_NUMBER_CAP 2000", large)
        self.generate(app.replace("number[2000]", "number[2049]"), "--web",
                      refusal="unsupported number list capacity")
        self.generate(app.replace("range(127)", "range(2049)"), "--web", refusal="string map size")
        small = self.generate('component App:\n  view:\n    text "List"\n', "--web")
        self.assertNotIn(b"EX_STRING_ROWS", small)
        self.assertNotIn(b"EX_NUMBER_CAP", small)

    def test_platform_interface(self):
        source = ('use Label as Caption from "./panel.contract" by platform\n'
                  'component App:\n  view:\n    Caption()\n')
        shared = self.root / "panel.contract"
        target = self.root / "panel.linux.contract"
        label = 'component Label:\n  view:\n    text "Shared"\n'
        target.write_text(label.replace("Shared", "Selected"))
        shared.write_text('use Help from "./unused.contract"\n' + label)
        header = self.generate(source, "--target", "linux")
        self.assertIn(b'"Selected"', codecs.escape_decode(header)[0])
        shared.write_text(label.replace("Label", "Other"))
        self.generate(source, "--target", "linux", refusal="contract-use-interface")
        shared.write_text(label)
        target.write_text(label.replace("Label", "Other"))
        self.generate(source, "--target", "linux", refusal="missing local export 'Label'")
        target.write_text('fn Label() -> string = "Other"\n')
        self.generate(source.replace("Caption()", 'text "Main"'), "--target", "linux",
                      refusal="contract-use-interface")
        target.unlink()
        (self.root / "panel.android.contract").write_text(label.replace("Shared", "Android"))
        shared.write_text('component Unused:\n  view:\n    iframe src="/unused"\n' + label)
        header = self.generate(source, "--target", "linux")
        self.assertIn(b'"Shared"', codecs.escape_decode(header)[0])

    def test_platform_signatures(self):
        shared = self.root / "ui.contract"
        selected = self.root / "ui.macos.contract"
        for name, wanted, actual, view in (
            ("label", 'fn label(v: string) -> string = v', 'fn label(v: number) -> string = "picked"', 'text label(2)'),
            ("label", 'fn label(v: string) -> string = v', 'fn label(v: string) -> number = 3', 'text "Unused"'),
            ("Note", 'type Note = { id: string }', 'type Note = { id: number }', 'text "Unused"'),
            ("Note", 'type Note = { ok: bool = false }', 'type Note = { ok: bool }', 'text "Unused"'),
            ("Tone", 'enum Tone = "soft" | "loud"', 'enum Tone = "soft" | "bold"', 'text "Unused"'),
            ("Gap", 'enum Gap = Fixed(size: number) | Free', 'enum Gap = Fixed(size: string) | Free', 'text "Unused"'),
            ("Tile", 'style Tile:\n  padding=4', 'style Tile(high: bool):\n  padding=8', 'text "Unused"'),
            ("Label", 'component Label:\n  props:\n    cap: string\n  view:\n    text cap',
             'component Label:\n  view:\n    text "picked"', 'Label()'),
        ):
            with self.subTest(shared=wanted):
                shared.write_text(wanted + '\n')
                selected.write_text(actual + '\n')
                source = f'use {name} from "./ui.contract" by platform\ncomponent App:\n  view:\n    {view}\n'
                self.generate(source, "--target", "macos", refusal="contract-use-interface")

    def test_platform_component_contract(self):
        app = 'use Panel as Card from "./ui.contract" by platform\ncomponent App:\n  view:\n    text "Unused"\n'
        shared = ('component Panel:\n  props:\n    pick: action(string)\n    label: string = "shared"\n'
                  '  slot\n  view:\n    text label\n')
        (self.root / "ui.contract").write_text(shared)
        selected = self.root / "ui.ios.contract"
        for old, new in (("action(string)", "action"), ("action(string)", "action(number)"),
                         (' = "shared"', ''), ('  slot\n', ''), ('  slot', '    flag: bool\n  slot')):
            with self.subTest(change=new):
                selected.write_text(shared.replace(old, new))
                self.generate(app, "--check", "ios", refusal="contract-use-interface")
        selected.write_text('component Panel(label: string = "selected", flag: bool = false, '
                            'pick: action(value: string)):\n  slot\n  view:\n    text label\n')
        self.generate(app, "--check", "ios")

    def test_matching_platform_signatures(self):
        shared = ('use Gone from "./not-selected.contract"\n'
                  'enum Gap = Fixed(size: number) | Free\n'
                  'type Item = { id: Id<Item>, label: string? }\n'
                  'fn label(v: string) -> string = "shared"\n'
                  'component Row(pick: action(string?)):\n  view:\n    text "Shared"\n')
        selected = ('enum Gap =\n  | Fixed(size: number,)\n  | Free\n'
                    'type Item = {\n  id: Id<Item, string>,\n  label: option<string>,\n}\n'
                    'fn label(v: string) -> string:\n  "selected"\n'
                    'component Row:\n  props:\n    pick: action(text: option<string>)\n'
                    '  view:\n    text "Selected"\n')
        (self.root / "ui.contract").write_text(shared)
        target = self.root / "ui.macos.contract"
        target.write_text(selected)
        source = ('use Row, Item, Gap, label as caption from "./ui.contract" by platform\n'
                  'component App:\n  view:\n    text caption("demo")\n')
        header = self.generate(source, "--target", "macos")
        self.assertIn(b'"selected"', codecs.escape_decode(header)[0])
        target.write_text(selected.replace("Id<Item, string>", "Id<Item, number>"))
        self.generate(source, "--target", "macos", refusal="contract-use-interface")

    def test_platform_frame_keeps_shared_siblings(self):
        source = ('use Panel as Guest, Label as Caption from "./ui.contract" by platform\n'
                  'component App:\n  view:\n    column:\n      Caption()\n')
        (self.root / "ui.contract").write_text(
            'component Panel:\n  view:\n    iframe src="/page"\n'
            'component Label:\n  view:\n    text "Shared"\n')
        (self.root / "ui.android.contract").write_text(
            'component Panel:\n  view:\n    text "Local guest"\n'
            'component Label:\n  view:\n    text "Mobile"\n')
        for target in ("linux", "windows"):
            with self.subTest(target=target):
                for extra in ("", "      Guest()\n"):
                    header = codecs.escape_decode(self.generate(source + extra, "--target", target))[0]
                    self.assertIn(b'"Shared"', header)
                    self.assertEqual(bool(extra), b'"Local guest"' in header)
                (self.root / f"ui.{target}.contract").write_text(
                    'component Panel:\n  view:\n    text "Native guest"\n'
                    'component Label:\n  view:\n    text "Native label"\n')
                header = codecs.escape_decode(self.generate(source, "--target", target))[0]
                self.assertIn(b'"Native label"', header)

    def test_local_filename_and_platform_suffix(self):
        folder = self.root / "ui.v2"
        folder.mkdir()
        for suffix, label in (("", "Shared"), (".macos", "Selected")):
            (folder / f"cartão novo.v1{suffix}.contract").write_text(
                f'component Label:\n  view:\n    text "{label}"\n')
        source = ('use Label as Caption from "./ui.v2/cartão novo.v1.contract" by platform\n'
                  'component App:\n  view:\n    Caption()\n')
        self.assertIn(b'"Shared"', codecs.escape_decode(self.generate(source))[0])
        self.assertIn(b'"Selected"', codecs.escape_decode(self.generate(source, "--target", "macos"))[0])
        for invalid in ("ui.v2/./", "ui.v2//", "../"):
            self.generate(source.replace("ui.v2/", invalid), refusal="invalid import name")

    def test_private_row_events(self):
        routes = c23.parent / "web/tests/routes"
        for source, name in (("private-change-value-row", "value"), ("private-scroll-key-row", "key")):
            with self.subTest(source=source):
                clean = (routes / (source + ".contract")).read_text()
                mark = "carried = " + name
                indent = " " * (4 if name == "value" else 8)
                leak = clean.replace(mark, mark + "\n" + indent +
                    'nav = push(nav, path("detail") + `?q=${' + name + '}`)')
                self.generate(leak, "--web", refusal="web.credential-in-address")
                self.generate(leak.replace('type="password"', 'type="text"'), "--web")
                self.generate(clean, "--web")

    def test_transitive_aliases(self):
        (self.root / "schema.contract").write_text(
            'type Note = { text: string }\n'
            'fn title(note: Note) -> string = note.text\n'
            'fn suffix(note: Note) -> string = note.text + "!"\n')
        parts = self.root / "parts"
        parts.mkdir()
        for side, name in (("left", "title"), ("right", "suffix")):
            (parts / f"{side}.contract").write_text(
                f'use Note as Data, {name} as label from "../schema.contract"\n')
        (self.root / "panel.contract").write_text(
            'use Data as Item, label as first from "./parts/left.contract"\n'
            'use label as last from "./parts/right.contract"\n')
        imports = 'use Item, first as start, last as finish from "./panel.contract"\n'
        direct = 'use Note as Item, title as start, suffix as finish from "./schema.contract"\n'
        app = ('component App:\n  view:\n    column:\n'
               '      text start(Item(text="left"))\n      text finish(Item(text="right"))\n')
        for flags in ((), ("--web",)):
            self.assertEqual(self.generate(direct + app, *flags), self.generate(imports + app, *flags))
        self.generate(imports + app.replace("start(", "label("), refusal="unknown function 'label'")
        self.generate(imports.replace("first as start", "label as start") + app,
                      refusal="[contract-use-unknown] missing local export 'label'")

    def test_imported_entry_type(self):
        storage = self.root / "storage.contract"
        storage.write_text('type Card = { score: number }\n')
        source = ('use Card as Entry from "./storage.contract"\n'
                  'component Counter:\n  state record: Entry = Entry(score=1) persist\n'
                  '  view:\n    text `${record.score}`\n')
        routed = source.replace("component Counter:", 'routes nav:\n  home "/" render=build\ncomponent Counter:')
        routed = routed.replace('text `${record.score}`',
                                'Tile(value=record)\ncomponent Tile:\n  props:\n    value: Entry\n'
                                '  view:\n    text `${value.score}`')
        for flags in (("--web",), ("--target", "linux"), ("--target", "android")):
            for text in (source, routed):
                with self.subTest(flags=flags, routed=text==routed):
                    direct = text.replace("Card as Entry", "Card").replace("Entry", "Card")
                    self.assertEqual(self.generate(direct, *flags), self.generate(text, *flags))

    def test_private_entry_type_and_stack(self):
        source = ('use title from "./storage.contract"\nroutes nav:\n  home "/" render=build\n'
                  'component App:\n  view:\n    column:\n      text title()\n'
                  '      for visit in stack(nav) key=visit.id:\n        Card(entry=visit)\n'
                  'component Card:\n  props:\n    entry: Entry\n  view:\n    text entry.name\n')
        storage = self.root / "storage.contract"
        library = 'type Item = { score: number }\nfn title() -> string = "Notes"\n'
        storage.write_text(library)
        self.generate(source, "--web")
        storage.write_text(library.replace("Item", "Entry"))
        self.generate(source, "--web", refusal="contract-use-missing")

    def test_transitive_component_and_style(self):
        (self.root / "tile.contract").write_text(
            'style Pad:\n  padding=7\ncomponent Tile:\n  view:\n    text "Body"\n')
        (self.root / "panel.contract").write_text(
            'use Tile as Body, Pad as Frame from "./tile.contract"\n')
        app = ('component App:\n  view:\n    column class=Inset:\n      Content()\n')
        direct = 'use Tile as Content, Pad as Inset from "./tile.contract"\n'
        indirect = 'use Body as Content, Frame as Inset from "./panel.contract"\n'
        self.assertEqual(self.generate(direct + app), self.generate(indirect + app))

    def test_transitive_parent_paths_and_cycles(self):
        parts = self.root / "parts"
        (parts / "mirror").mkdir(parents=True)
        (self.root / "schema.contract").write_text('type Note = { text: string }\n')
        left = parts / "left.contract"
        left.write_text('use Note as Data from "./mirror/../../schema.contract"\n'
                        'fn title(value: Data) -> string = value.text\n')
        app = ('use Note from "./schema.contract"\nuse title from "./parts/left.contract"\n'
               'component App:\n  view:\n    text title(Note(text="same type"))\n')
        self.generate(app, "--web")
        left.write_text('use right from "./right.contract"\n')
        (parts / "right.contract").write_text('use title from "./mirror/../left.contract"\n')
        self.generate(app, "--web", refusal="[contract-use-cycle] circular local import: "
                      "app.contract -> parts/left.contract -> parts/right.contract -> parts/left.contract")
        left.write_text('use App from "./mirror/../../app.contract"\n')
        self.generate(app, refusal="app.contract -> parts/left.contract -> app.contract")
        left.write_text('use Note from "./missing/../schema.contract"\n')
        self.generate(app, refusal="contract-use-unreadable")

    def test_platform(self):
        app = 'use Label from "./labels.contract" by platform\ncomponent App:\n  view:\n    Label()\n'
        for suffix in ("", ".web", ".android", ".windows", ".linux", ".ios", ".macos"):
            (self.root / ("labels" + suffix + ".contract")).write_text(
                f'component Label:\n  view:\n    text "host{suffix}"\n')
        def header(text, *flags):
            return codecs.escape_decode(self.generate(text, *flags))[0]

        self.assertIn(b'"host"', header(app))
        self.assertIn(b'"host.web"', header(app, "--web"))
        for host in ("android", "windows", "linux", "ios", "macos"):
            self.assertIn(f'"host.{host}"'.encode(), header(app, "--target", host))
        self.assertIn(b'"host"', header(app.replace(" by platform", ""), "--web"))
        (self.root / "labels.web.contract").unlink()
        self.assertIn(b'"host"', header(app, "--web"))

    def test_dialog_copy_targets(self):
        fixture = c23.parent / "web/tests/fixtures/dialog-conditional-copy.contract"
        source = fixture.read_text()
        second = '      if second:\n        Pane(prefix="shared", side="second")\n'
        self.assertIn(second, source)
        message = ('web.static-required] browser Command showModal target "{}" '
                   'is shared by more than one dialog copy. Give each copy a distinct id.')
        variants = (
            (source, "shared-confirmation"),
            (source.replace('if second:', 'else:'), "shared-confirmation"),
            (source.replace('`${prefix}-confirmation`', '"confirm"'), "confirm"),
            (source.replace('prefix="shared"', r'prefix="sh\u0061red"', 1), "shared-confirmation"),
        )
        for text, name in variants:
            with self.subTest(name=name):
                self.assertEqual(self.generate(text, "--web", refusal=message.format(name)), b"")
        self.generate(source.replace(second, ""), "--web")
        self.generate(source.replace('prefix="shared"', 'prefix="other"', 1), "--web")
        self.generate(source.replace(' press=confirm', ''), "--web")
        self.generate(source.replace('    showModal(`${prefix}-confirmation`)\n', ''), "--web")
        row = '      for i in [1, 2] key=i:\n        Pane(prefix="shared", side=`item-${i}`)\n'
        self.generate(source.replace(second, "").replace(
            '      if first:\n        Pane(prefix="shared", side="first")\n', row), "--web")
        self.generate(source, "--target", "linux")
        (self.root / "app.json").write_text('{"web_mounted_references":true}')
        self.generate(source, "--web")

    def test_web_link_projection_and_passive_documents(self):
        products = c23.parent / "engine/core-link/tests/fixtures/products"
        source = (products / "link.contract").read_text()
        for text in (source, source.replace(' role="link"', '')):
            self.generate(text, "--web", refusal="A link handler needs anchor projection")
        self.generate(source.replace('view href="/article" role="link"',
                                     'link href="https://example.com/article"'), "--web")
        self.generate(source, "--target", "linux")

        panel = (products / "panel.contract").read_text()
        self.generate(panel, "--web", refusal="Authored notfound route needs build-time rendering")
        self.generate(panel.replace("  notfound", "  notfound render=build"), "--web")
        self.generate(panel + '            button "Cart" press=cart\n', "--web")
        self.generate(panel, "--target", "linux")

    def test_web_passive_route_state(self):
        source = (c23.parent / "web/tests/fixtures/covered-gates.contract").read_text()
        refusal = "web.static-required: Routed state needs visit-owned history and retirement lowering"
        self.generate(source, "--target", "web", refusal=refusal)
        self.generate(source.replace("count", "total"), "--web", refusal=refusal)
        # A declared action has no handler until a reachable view binds it.
        gate = ('                if count == 0:\n'
                '                  for id in [0] key=id:\n'
                '                    button press=increment:\n'
                '                      text `${id}`\n')
        self.generate(source + gate, "--web")
        pages = source.replace('"/"', '"/" render=build').replace('"/other"', '"/other" render=build')
        pages = pages.replace("  notfound", "  notfound render=build")
        self.generate(pages, "--web", refusal=refusal)
        depth = pages.replace("      for tab", '      text `${depth(nav)}`\n      for tab')
        self.generate(depth, "--web", refusal=refusal)
        self.generate(pages.replace('  tab other "/other" render=build\n', ''), "--web")
        menu = pages.replace('column testId="rows"', 'column contextmenu=increment testId="rows"')
        self.generate(menu, "--web")
        stateless = pages.split("  state")[0] + "  view:" + pages.split("  view:")[1]
        self.generate(stateless.replace('`${count}`', '"fixed"'), "--web")
        for row in ('link "Other" href="/other"', 'text `${depth(nav)} ${stack(nav).length}`'):
            self.generate(pages.replace('      for tab', '      ' + row + '\n      for tab'), "--web")
        saved = pages.replace("  state count", "  state previous = nav\n  state count")
        self.generate(saved.replace("top(nav)", "top(previous)"), "--web")
        self.generate(source, "--target", "linux")

    def test_web_focus_requires_element(self):
        source = (c23.parent / "web/tests/fixtures/active/active.contract").read_text()
        diagnostic = "app.contract:3: [web.static-required] browser Command focus needs one element id"
        self.generate(source, "--target", "web", refusal=diagnostic)
        self.generate(source.replace("  view:", "  action next:\n    tap()\n  view:")
                      .replace("press=tap", "press=next"), "--web", refusal=diagnostic)

        # A Web command is lowered only when reachable from a handler.
        self.generate(source.replace(" press=tap", ""), "--web")
        self.generate(source.replace("  view:", "  action skipped:\n    tap()\n  view:")
                      .replace(" press=tap", ""), "--web")
        self.generate(source.replace("focus()", 'focus("go")').replace("press=tap", 'id="go" press=tap'), "--web")
        self.generate(source.replace("focus()", "blur()"), "--web")
        self.assertIn(b"request_focus(NULL);", self.generate(source, "--target", "linux"))

        callback = source.replace('button "Go" press=tap', 'Trigger(event=tap)') + (
            "\ncomponent Trigger(event: action()):\n  action invoke:\n    event()\n"
            '  view:\n    button "Go" press=invoke\n')
        self.generate(callback, "--web", refusal=diagnostic)
        self.generate(callback.replace(" press=invoke", ""), "--web")

        (self.root / "active.contract").write_text(source)
        imported = 'use Active from "./active.contract"\ncomponent App:\n  view:\n    Active()\n'
        self.generate(imported, "--web", refusal=diagnostic.replace("app.contract", "active.contract"))
        self.generate(imported.replace("Active()", 'text "Idle"'), "--web")

    def test_page_failure_details(self):
        source = (c23.parent / "engine/core-engine/tests/timeouts/app.contract").read_text()
        for target in ("item", "saved", '"feed"', "", "item, item"):
            with self.subTest(target=target):
                self.generate(source.replace("failure(item)", f"failureMore({target})"), "--web",
                              refusal="type-resource-pages-status")
        self.generate(source.replace("failure(item)", "failureMore(item)"), "--web",
                      refusal="requires a paginated resource")
        self.generate(source.replace("failure(item)", "failureMore(missing)"), "--web",
                      refusal="unknown resource 'missing'")
        source = source.replace("feeding = true", "feeding = !feeding")
        issue = ('match failureMore(feed) { case some(e) => e.code + "|" + e.message + "|" + e.reason, '
                 'case none => "" }')
        source = source.replace("  action loadMore:",
                                f"  derive problem = {issue}\n  action reload:\n    refresh feed\n  action loadMore:")
        source = source.replace('      button "More"', '''      text problem testId="tail-error"
      button "Reload" press=reload testId="reload"
      button "More"''')
        self.run_app(self.generate(source, "--web"), '#define CHECK_PAGE_FAILURES\n#include "tests/http-pages.c"\n')

    def test_optional_request_arguments(self):
        source = (c23.parent / "web/tests/request-values.contract").read_text()
        def argument(value):
            return source.replace("draft, 24, draft.absent", "draft, 24, " + value)
        for value in ("draft.absent", "draft.present", "none", 'some("yes")'):
            with self.subTest(value=value):
                self.generate(argument(value), "--web")
        self.generate(source.replace("after: string?", "after: option<string>"), "--web")
        self.generate(source.replace(", draft.absent)", ")"), "--web", refusal="argument 4 is missing")
        for value in ('"raw"', "some(24)", "draft"):
            with self.subTest(value=value):
                self.generate(argument(value), "--web", refusal="type mismatch")
        for value in ("{unknown}", "{after}", "{payload}", "{secret:key}", "{alpha", "{alpha}}", "{}"):
            with self.subTest(header=value):
                self.generate(source.replace('"{alpha}"', '"' + value + '"'), "--web", refusal="header")
        self.generate(source.replace("{alpha}?n=", "{after}?n="), "--web", refusal="scalar URL")
        private = source.replace("  state draft", '  state key = ""\n  state draft').replace(
            'read("a/b ?", draft', 'read(key, draft').replace(
            '      text answer.title', '      input type="password" bind=key aria-label="Secret"\n      text answer.title')
        self.generate(private.replace("read/{alpha}", "read/{zeta}"), "--web", refusal="web.credential-in-address")

    def test_web_link_atoms(self):
        app = (c23.parent / "web/tests/fixtures/atom-press.contract").read_text()
        self.generate(app, "--web")
        self.generate(app.replace(" atompress=open", ""), "--web")
        for variant, why in (
            (app.replace('atoms="person"', 'atoms="ghost"'), "unknown atom"),
            (app.replace('atoms="person"', 'atoms="person person"'), "duplicate atom link"),
            (app.replace('link="ref:"', 'link="bad link:"'), "expected a link scheme"),
            (app.replace('link="ref:"', 'link="ref:" role="bad"'),
             "expected atom role"),
            (app.replace(' atoms="person"', ''), "atompress needs atoms"),
            (app.replace(' markup="markdown"', ''), "link atoms need Markdown"),
            (app.replace("event: AtomEvent", "event: string").replace("event.href", "event"), "AtomEvent"),
        ):
            with self.subTest(refusal=why):
                self.generate(variant, "--web", refusal=why)

    def test_inactive_product_arms(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        source = source.replace("  resource productRaw", '  state draft = ""\n  resource productRaw')
        source += '''
component RetryField(value: string, edit: action(string), title: string, hint: string = ""):
  bind value = edit
  view:
    input value=value input=edit aria-label=title placeholder=hint
'''
        start = source.index("        Failed(_):", source.index("match productRaw:"))
        end = source.index("\ncomponent SearchRoute", start)
        arms = '''        Failed(reason):
          column:
            text(reason.message)
            ErrorState(retry=retryProduct)
            RetryField(bind=draft, title="Code")
        Pending:
          match productRaw:
            Ok(_):
              text("Ready")
            _:
              Skeleton(width=200, height=10, radius=2)
'''
        app = source[:start] + arms + source[end:]
        self.assertTrue(self.generate(app) == self.generate(source))
        self.generate(app.replace("Ok(_)", "Ok(case)", 1), refusal="reserved")
        for before, after, why in (
            ("Failed(reason)", "Failed(if)", "reserved"),
            ("ErrorState(", "NeverDeclared(", "unknown component"),
            ("Skeleton(", "MissingSkeleton(", "unknown component"),
            ("retry=retryProduct", "", "missing prop 'retry'"),
            ("height=10,", "", "missing prop 'height'"),
            ("radius=2", "depth=2", "unknown prop 'depth'"),
            ("radius=2", "radius=2, radius=3", "duplicate argument"),
            ("radius=2", "radius=", "missing value for prop"),
            ("width=200", "bind=draft", "has no binding"),
            (', title="Code"', "", "missing prop 'title'"),
        ):
            with self.subTest(edit=after):
                self.generate(source[:start] + arms.replace(before, after) + source[end:], refusal=why)

    def test_guarded_routes(self):
        for source in ("host/linux/tests/desktop/guarded.contract",
                       "android/hybrid/tests/fixtures/multi-window/app.contract"):
            sync = (c23.parent / source).read_text()
            self.generate(sync, "--web")
            self.generate(sync.replace("window=reuse", "window=single"), "--web")
            self.generate(sync.replace("window=reuse", "window=invalid"), "--web", refusal="expected 'new'")
        app = (c23.parent / "web/tests/fixtures/turn-blur-guard.contract").read_text()
        self.generate(app, "--web")
        for change, why in (
            (app.replace("redirect login", "redirect missing"), "guard redirect"),
            (app.replace("redirect login", "redirect detail"), "guard redirect"),
            (app.replace("when allowed", "when unknown"), "boolean guard"),
            (app.replace("when allowed", "when auth"), "boolean guard"),
            (app.replace("() as shape", "() when true as shape"), "static guard source"),
            (app.replace("when allowed", "when blocked"), "guard must depend"),
            (app.replace(" pending=Waiting", ""), "pending component"),
        ):
            with self.subTest(refusal=why):
                self.generate(change, "--web", refusal=why)
