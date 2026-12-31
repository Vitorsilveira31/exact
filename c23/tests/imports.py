"""A changed import must affect exactly the file that declares it."""

from pathlib import Path
import codecs
import importlib.util
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import unittest

compiler = Path(sys.argv.pop(1)).resolve()
c23 = Path(__file__).resolve().parents[1]

# A runner can load this file by path without adding its directory to sys.path.
spec = importlib.util.spec_from_file_location("import_language", Path(__file__).resolve().with_name("import_language.py"))
language = importlib.util.module_from_spec(spec)
spec.loader.exec_module(language)


def syntax_names(file, array):
    source = (c23.parent / "contract/syntax/src" / file).read_text()
    words = source.split(f"const {array}:", 1)[1].split("];", 1)[0]
    return re.findall(r'"(\w+)"', words)


class Imports(language.ImportLanguage, unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.entry = self.root / "app.contract"

    def generate(self, text, *flags, refusal=None):
        self.entry.write_text(text)
        result = subprocess.run([compiler, *flags, self.entry], capture_output=True)
        if refusal:
            self.assertEqual(result.returncode, 1)
            self.assertIn(refusal, result.stderr.decode())
        else:
            self.assertEqual(result.returncode, 0, result.stderr.decode())
        return result.stdout

    def duo_example(self):
        (self.root / "app.json").write_text('{"rust":{"module":{"package":"guide-data"}}}')
        return '''type Reader = { id: number }
type Story = { id: number }
type Book = { blocks: Story[] }
type Metrics = { width: number }
type Flags = { arrangementAvailable: bool }
component App:
  resource reports = keyboardRows() as shape Reader[]
  resource index = items() as shape Story[]
  resource notes = feed() as shape Story[]
  resource pictures = imageRows() as shape Story[]
  resource book = document() as shape Book
'''

    def test_guide_literal(self):
        source = 'use guide-list from "local/guide-list"\n' + self.duo_example() + '''  state external = "untrusted"
  derive content = ["first line", "second line"].join("\\n")
  view:
    guide-list(page=content)
'''
        self.assertIn(b"#define EX_GUIDE_PAGE_0 0", self.generate(source, "--web"))
        dynamic = source.replace("page=content", "page=external")
        self.assertNotIn(b"EX_GUIDE_PAGE_", self.generate(dynamic, "--web"))
        self.assertNotIn(b"EX_GUIDE_PAGE_", self.generate(source, "--target", "android"))

    def test_duo_projections(self):
        values = [45, -8, 0, *range(22, 38)]
        parts = [f"part {i}" for i in values]
        source = self.duo_example() + '''  resource hardware = exactViewport() as shape Flags
  derive custom = Flags(arrangementAvailable=true)
  view:
    column:
      text `${hardware.arrangementAvailable} ${custom.arrangementAvailable}`
      Preview()
      for report in reports key=report.id:
        text `id ${report.id}`

component Preview:
  derive scores = VALUES
  derive title = [
    PARTS
  ].join(" | ")
  view:
    column:
      text title
      for score in scores key=score:
        text `score ${score}`
'''.replace("VALUES", str(values)).replace("PARTS", ",\n    ".join(f"`{s}`" for s in parts))
        header = self.generate(source, "--web")
        renamed = source.replace("scores", "rows").replace("title", "guest").replace("Reader", "Entries")
        self.assertEqual(header, self.generate(renamed, "--web"))
        (self.root / "app.h").write_bytes(header)
        probe = self.root / "probe.c"
        probe.write_text('''#include "exact.h"
#include <stdio.h>
int main(void) {
    ex_init();
    for (int i=0; i<ex_count(); ++i)
        if (ex_visible(i) && *ex_text(i)) puts(ex_text(i));
}
''')
        cc = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
        exe = self.root / "probe"
        subprocess.run([*cc, "-I", self.root, "-I", c23, c23 / "exact.c", probe, "-o", exe, "-lm"], check=True)
        expected = ["false true", " | ".join(parts), *(f"score {v}" for v in values), *(f"id {i}" for i in range(40))]
        self.assertEqual(subprocess.check_output([exe], text=True).splitlines(), expected)
        self.generate(source.replace("Flags(arrangementAvailable=true)", "Metrics(width=20)"),
                      "--web", refusal="unknown member Metrics.arrangementAvailable")

    def test_duo_resources(self):
        source = self.duo_example() + ('  resource size = exactViewport() as shape Metrics\n'
                                       '  view:\n    text `${size.width}`\n')
        self.generate(source, "--web")
        declared = 'source measure(key: string) -> Metrics:\n  url "https://demo.example/{key}"\n'
        custom = source.replace("component App:", declared + "component App:")
        custom = custom.replace("exactViewport() as shape Metrics", 'measure("x") as shape Metrics else empty()')
        self.generate(custom, "--web")
        for call in ('exactViewport("x")', 'items("x")', 'exactNativeChain()', 'exactGeometry()'):
            with self.subTest(call=call):
                self.generate(source.replace("exactViewport()", call), "--web", refusal="argument")
        for call in ("items()", "keyboardRows()", "document()", 'exactGeometry("x")'):
            with self.subTest(call=call):
                self.generate(source.replace("exactViewport()", call), "--web", refusal="shape")
        self.generate(source.replace("width: number", "width: string"), "--web", refusal="shape")
        self.generate(source.replace("as shape Reader[]", "as shape Reader[39]"), "--web", refusal="40 rows")
        probe = self.duo_example().replace("component App:", "type Probe = { frame: Metrics? }\ncomponent App:")
        probe += '''  state key = "custom"
  resource rect = exactGeometry(key) as shape Probe
  view:
    text (match rect.frame { case some(f) => `${f.width}`, case none => "None" })
'''
        self.assertIn(b"duo_geometry(", self.generate(probe, "--web"))
        self.generate(probe.replace("width: number", "width: string"), "--web", refusal="shape")

    def test_duo_page_visits(self):
        source = '''routes nav:
  tab main "/":
    next "/next"
  tab other "/other"
''' + self.duo_example() + '''  action pushPage:
    nav = push(nav, path("next"))
  action popPage:
    nav = back(nav)
  action switchPage(key: string):
    nav = select(nav, key)
  view:
    column:
      button "Open" press=pushPage testId="push"
      button "Return" press=popPage testId="pop"
      button "Leave" press=switchPage("other") testId="other"
      button "Home" press=switchPage("main") testId="main"
      for tab in nav.tabs key=tab.name:
        for visit, i in tab.stack key=visit.id:
          ArrangementScreen()

component ArrangementScreen:
  state open = true
  action toggle:
    open = !open
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      if open:
        Pane()

component Pane:
  state n = 0
  action advance:
    let target = "profile-counter"
    let rect = frame(target)
    n = n + rect.x
  view:
    button `${n}` id="profile-counter" press=advance testId="counter"
'''
        header = self.generate(source, "--web")
        renamed = source.replace("ArrangementScreen", "Body").replace("Pane", "Inspector")
        self.assertEqual(header, self.generate(renamed, "--web"))
        self.run_app(header, r'''
#include <assert.h>
static void tap(const char *id) { assert(ex_press(find(id))); }
static void count(const char *n) { assert(!strcmp(ex_text(find("counter")),n)); }
int main(void) {
    ex_init();
    int counter = find("counter");
    ex_duo_frame(counter,3,0,20,20);
    ex_duo_frame(counter,1,0,20,20);
    tap("counter"); count("1");
    tap("other"); count("0"); tap("counter"); tap("counter");
    tap("main"); count("1");
    tap("push"); count("0"); tap("counter");
    tap("pop"); count("1"); tap("push"); count("0");
    tap("pop"); tap("toggle"); tap("toggle"); count("0");
}
''')

    def test_duo_navigation_action(self):
        source = '''routes space:
  tab archive "/":
    story "/story"
    alias "/alias"
  tab desk "/desk":
    reader "/desk/read"
''' + self.duo_example() + '''  state requested = "-"
  state saved = space
  action remember:
    saved = space
  action restore:
    space = saved
  action navigate(location: string):
    let opened = open(space, location)
    requested = location
    space = opened.tab == space.tab ? go(space, path("story")) : opened
  view:
    main navigationKey=`${top(space).id}` navigate=navigate:
      text requested testId="seen"
      button "Save" press=remember testId="save"
      button "Restore" press=restore testId="restore"
'''
        header = self.generate(source, "--web")
        renamed = source.replace("navigate(", "follow(").replace("=navigate", "=follow")
        renamed = renamed.replace("location", "address").replace("opened", "candidate")
        self.assertEqual(header, self.generate(renamed, "--web"))
        self.generate(source.replace('path("story")', 'path("missing")'), "--web", refusal="declared route")
        self.run_app(header, r'''
#include <assert.h>
int main(void) {
    ex_init();
    assert(ex_go("/alias"));
    assert(!strcmp(ex_text(find("seen")), "/alias"));
    assert(!strcmp(ex_location(), "/story"));
    assert(ex_go("/desk/read#here"));
    assert(!strcmp(ex_location(), "/desk/read#here"));
    assert(ex_press(find("save")));
    assert(ex_back() && !strcmp(ex_location(), "/desk"));
    assert(ex_go("/alias#last"));
    assert(!strcmp(ex_location(), "/alias#last"));
    assert(ex_press(find("restore")));
    assert(!strcmp(ex_location(), "/desk/read#here"));
    assert(ex_go("/story#after") && !strcmp(ex_location(), "/story#after"));
}
''')

    def test_platform_frame_acknowledgement(self):
        root = c23.parent / "apps/caltrain"
        for child in root.iterdir():
            if child.name not in ("app.contract", "deck"):
                (self.root / child.name).symlink_to(child)
        source = (root / "app.contract").read_text()
        bundle = self.root / "deck"
        bundle.mkdir()
        data = bundle / "deck.json"
        message = 'Painel "A" disponível'
        data.write_text(json.dumps({"message": message}))
        for flags in (("--web",), ("--target", "linux")):
            with self.subTest(flags=flags):
                self.run_app(self.generate(source, *flags), r'''
#include <assert.h>
int main(int argc, char **argv) {
    assert(argc == 2);
    ex_init();
    assert(ex_press(find("open-deck")));
    int frame = find("deck-frame");
    if (frame >= 0) {
        assert(ex_message(frame, "deck-ready"));
        assert(!strcmp(ex_text(find("deck-loaded")), "false"));
        assert(ex_message(frame, argv[1]));
    } else assert(ex_train_load());
    assert(!strcmp(ex_text(find("deck-loaded")), "true"));
    assert(!strcmp(ex_text(find("deck-message")), argv[1]));
}
''', message)
        data.write_text('{"message": 42}')
        self.generate(source, "--web", refusal="invalid bundled frame message")

    def test_renamed_platform_frame(self):
        root = c23.parent / "apps/caltrain"
        for child in root.iterdir():
            if child.name != "app.contract":
                (self.root / child.name).symlink_to(child)
        original = (root / "app.contract").read_text()
        renamed = original.replace('use Deck from "./deck.contract"', 'use Panel as Notice from "./info.v2.contract"')
        renamed = renamed.replace('Deck(loaded=', 'Notice(loaded=')
        for host in ("", ".android", ".ios", ".macos"):
            shared = (root / f"deck{host}.contract").read_text()
            (self.root / f"info.v2{host}.contract").write_text(shared.replace("component Deck:", "component Panel:"))
        for flags in ((), ("--target", "linux"), ("--target", "windows"), ("--web",),
                      ("--target", "android"), ("--target", "ios"), ("--target", "macos")):
            with self.subTest(flags=flags):
                self.assertTrue(self.generate(renamed, *flags) == self.generate(original, *flags))
        (self.root / "info.v2.linux.contract").write_text('component Other:\n  view:\n    text "Different"\n')
        self.generate(renamed, "--target", "linux", refusal="missing local export 'Panel'")

    def test_functions_shadow_standard_calls(self):
        (self.root / "labels.contract").write_text('fn label(value: string) -> string = value\n')
        source = ('use label as frame from "./labels.contract"\n'
                  'fn escapeHtml(value: string) -> string = frame(value)\n'
                  'fn sum(value: string) -> string = escapeHtml(value)\n'
                  'component App:\n  view:\n    text sum("<custom>")\n')
        expected = 'component App:\n  view:\n    text "<custom>"\n'
        for flags in ((), ("--web",)):
            with self.subTest(flags=flags):
                self.assertEqual(self.generate(expected, *flags), self.generate(source, *flags))

    def test_format_id_keeps_its_spelling(self):
        names = self.root / "names.contract"
        label = 'fn friendly(s: string) -> string = "typed"\n'
        names.write_text(label)
        view = 'component App:\n  view:\n    text formatId("x")\n'
        alias = 'use friendly as formatId from "./names.contract"\n'
        self.generate(alias + view, refusal="formatId expects an ID")
        typed = 'type Key = { id: Id<Key> }\n' + view.replace('"x"', 'parseId<Key>("x")')
        self.assertEqual(self.generate(typed), self.generate(alias + typed))
        declared = label.replace("friendly", "formatId")
        names.write_text(declared)
        expected = self.generate(view.replace('formatId("x")', '"typed"'))
        self.assertEqual(expected, self.generate(declared + view))
        self.assertEqual(expected, self.generate('use formatId from "./names.contract"\n' + view))

    def test_imported_method_receiver(self):
        names = self.root / "names.contract"
        names.write_text('fn trim(s: string) -> string = "custom"\n'
                         'fn joinText(a: string, b: string) -> string = a + b\n'
                         'fn label(s: string) -> string = s\n')
        view = 'component App:\n  state s = "abc"\n  view:\n    text '
        source = ('use trim from "./names.contract"\n'
                  'use joinText as slice from "./names.contract"\n'
                  'use label as length from "./names.contract"\n'
                  + view + 's.trim().slice("!").length\n')
        expected = view + '"custom" + "!"\n'
        self.assertEqual(self.generate(expected), self.generate(source))
        self.generate(source.replace("s.trim()", "trim(s)"), refusal="syntax-method-form")
        self.generate(names.read_text() + view + "s.trim()\n", refusal="syntax-method-shadowed")

    def test_imported_method_names(self):
        methods = syntax_names("idioms.rs", "METHODS") + ["length"]
        (self.root / "names.contract").write_text("".join(f"fn {m}(s: string) -> string = s\n" for m in methods))
        imports = "".join(f'use {m} from "./names.contract"\n' for m in methods)
        view = 'component App:\n  state s = "abc"\n  view:\n    text s'
        chain = "".join(f".{m}()" for m in methods[:-1]) + ".length"
        self.assertEqual(self.generate(view + "\n"), self.generate(imports + view + chain + "\n"))

    def test_collection_methods_keep_their_own_syntax(self):
        source = ('fn every(s: string) -> string = s\n'
                  'fn append(s: string) -> string = s\n'
                  'component App:\n  state xs = ["a"]\n  view:\n'
                  '    text (xs.append("a").every(x => x == "a") ? every("yes") : append("no"))\n')
        self.generate(source, "--check", "macos")

    def test_reserved_function_names(self):
        (self.root / "names.contract").write_text('fn label(s: string) -> string = s\n')
        view = 'component App:\n  view:\n    text "ok"\n'
        words = syntax_names("parser/names.rs", "RESERVED")
        declarations = [f"fn {word}(s: string) -> string = s" for word in words]
        declarations.extend(['fn label(if: string) -> string = "ok"', 'use label as none from "./names.contract"'])
        for declaration in declarations:
            with self.subTest(declaration=declaration):
                self.generate(declaration + "\n" + view, refusal="syntax-expected-name")
        self.generate('fn someone(state: string) -> string = state\n' + view.replace('"ok"', 'someone("ok")'))

    def test_status_calls_take_precedence(self):
        for status in syntax_names("scope.rs", "STATUS_CALLS"):
            with self.subTest(status=status):
                source = (f'fn {status}(s: string) -> string = s\n'
                          f'component App:\n  state x = "ok"\n  view:\n    text {status}(x)\n')
                self.generate(source, refusal="unknown mutation" if status == "failure" else "unknown resource")

    def test_shop_cart_actions(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in (self.entry.name, "shapes.contract"):
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        shapes = (shop / "shapes.contract").read_text()
        declarations = self.root / "shapes.contract"
        declarations.write_text(shapes.replace("merchandiseId: string,", "merchandiseId: string,\n  discount: number,"))
        self.generate(source.replace("quantity=1", "quantity=1, discount=12"), refusal="cart line")
        for old, new in (
            ("cart: APICart?,", "cart: APICart?,\n  shipping: string,"),
            ("type LineProduct = {", "type LineProduct = {\n  sku: string,"),
            ("type Merchandise = {\n  id: string,", "type Merchandise = {"),
            ("field: string[]?,", "field: number,"),
        ):
            with self.subTest(change=new):
                declarations.write_text(shapes.replace(old, new))
                self.generate(source, refusal="cart reply")
        declarations.write_text(shapes)
        self.generate(source.replace("source updateLines(operationName:", "source updateLines(client:"),
                      refusal="cart parameter")
        source = source.replace("updateLines(operationName: string, query: string, variables: UpdateVariables)",
                                "updateLines(variables: UpdateVariables, query: string, operationName: string)")
        source = source.replace('updateLines("CartLinesUpdate", cartLinesUpdateDocument(), ', 'updateLines(')
        source = source.replace("quantity=quantity)]))",
                                'quantity=quantity)]), cartLinesUpdateDocument(), query == "" ? "CartLinesUpdate" : query)')
        for old, new in (("created", "started"), ("afterCreate", "createdReply"),
                         ("afterAdd", "addedReply"), ("afterUpdate", "updatedReply"),
                         ("replaceCart", "receiveBasket"), ("updateLines", "reviseLines")):
            source = source.replace(old, new)
        source = source.replace("    add\n", "    add = addItem\n").replace("action add(", "action addItem(")
        source = source.replace("    setQuantity\n", "    setQuantity = adjust\n")
        source = source.replace("action setQuantity(", "action adjust(")
        source = source.replace("cart =", "basket =").replace("cart.id", "basket.id")
        source = source.replace("cart.totalQuantity", "basket.totalQuantity").replace("    cart\n", "    cart = basket\n")
        source = source.replace("quantity=1", "quantity=2")
        source = source.replace("quantity=quantity", "quantity=quantity > 6 ? -1 : quantity + 1")
        source = source.replace('explain("The quantity could not be updated.")', 'explain("Try a smaller amount.")')
        source = source.replace('nav = select(nav, "cart")', 'nav = select(nav, "search")')
        self.generate(source.replace("shopApi.addLines(", "shopApi.unknown("), refusal="unknown catalog write")
        self.generate(source.replace("quantity=2", 'quantity="2"'), refusal="expected number")
        self.generate(source.replace("/data/cartLinesAdd", "/data/other"), refusal="unsupported cart response")
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_ready()) return 1;
    for (int i = 0; i < 2; ++i) {
        if (!ex_go("/product/hearthline-jacket") || !ex_press(find("add-to-cart"))) return 2;
        if (strcmp(ex_location(), "/search") || !ex_press(find("tab-cart"))) return 3;
        if (strcmp(ex_text(find("qty-0")), i ? "4" : "2")) return 4;
    }
    if (!ex_press(find("qty-inc-0")) || !ex_press(find("tab-cart"))) return 5;
    if (strcmp(ex_text(find("qty-0")), "6") || !ex_press(find("qty-inc-0"))) return 6;
    if (ex_dialog() < 0 || strcmp(ex_text(find("qty-0")), "6")) return 7;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_text(i), "Try a smaller amount.")) return 0;
    return 8;
}
''')

    def test_shop_page_cursor(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("app.contract", "helpers.contract", "shapes.contract"):
                (self.root / child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        helpers = (shop / "helpers.contract").read_text()
        (self.root / "helpers.contract").write_text(helpers)
        cursor = "page.search.pageInfo.endCursor"
        rule = f"next page => page.search.pageInfo.hasNextPage ? {cursor} : none"
        self.assertIn(rule, source)
        shapes = (shop / "shapes.contract").read_text()
        schema = self.root / "shapes.contract"
        schema.write_text(shapes.replace("type PageInfo = {", "type PageInfo = {\n  extra: string?,"))
        self.generate(source.replace(rule, "next page => page.search.pageInfo.extra"), refusal="pageInfo.extra")
        schema.write_text(shapes)
        normal = self.generate(source)
        aliased = source.replace("collectionCursor,", "collectionCursor as advance,")
        aliased = aliased.replace("next page => collectionHasNext(page) ? collectionCursor(page)",
                                  "next row => collectionHasNext(row) ? advance(row)")
        self.assertTrue(self.generate(aliased) == normal)
        for expr, error in (("", "cursor expression"), ("false", "catalog cursor"),
                            ("some(1)", "catalog cursor"), (f"true ? {cursor} : false", "type mismatch"),
                            (f"true ? {cursor} : some(1)", "type mismatch"),
                            (f"false ? some(1) : {cursor}", "type mismatch"),
                            (f"cart.totalQuantity > 0 ? {cursor} : none", "scalar capture"),
                            ("other.search.pageInfo.endCursor", "unknown name")):
            with self.subTest(expr=expr):
                self.generate(source.replace(rule, "next page => " + expr), refusal=error)
        self.assertTrue(self.generate(source.replace(rule, "next page => none")) != normal)

        body = "case some(c) => c.products.pageInfo.endCursor,"
        for expr, error in (("some(1)", "type mismatch"), ("none", None)):
            changed = helpers.replace(body, f"case some(c) => {expr},")
            (self.root / "helpers.contract").write_text(changed)
            self.generate(aliased.replace(rule, "next page => true ? none : none"), refusal=error)

        helpers = helpers.replace("  d.collection?.products?.pageInfo?.hasNextPage ?? false",
                                  "  let allowed = d.collection?.products?.pageInfo?.hasNextPage ?? false\n"
                                  "  allowed && false")
        helpers += ("\nfn advanceSearch(d: SearchData, enabled: bool) -> string?:\n"
                    "  let page = d.search\n"
                    "  enabled && page.totalCount > 24 && page.nodes.length == 24 ? page.pageInfo.endCursor : none\n")
        (self.root / "helpers.contract").write_text(helpers)
        source = aliased.replace("collectionHasNext,", "collectionHasNext, advanceSearch,")
        source = source.replace(rule, 'next (row, prior) => submitted == "bad" ? some("fixed") : '
                                      'submitted == "Jac" && prior != none ? prior : '
                                      'submitted == "Jacke" ? row.search.pageInfo.endCursor : '
                                      'advanceSearch(row, submitted != "Jack" && query != "" && prior == none)')
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_ready() || !ex_press(find("collection-chip-0"))) return 1;
    int grid = find("product-grid");
    if (ex_list_count(grid) != 12 || ex_shop_more(grid)) return 2;
    if (!ex_press(find("tab-search"))) return 3;
    int field = find("search-input");
    if (!ex_input(field, "Jack") || !ex_timer_fire(0)) return 4;
    int list = find("search-results");
    if (ex_list_count(list) != 24 || ex_shop_more(list)) return 5;
    if (!ex_input(field, "Jacket") || !ex_timer_fire(0)) return 6;
    if (!ex_shop_more(list) || ex_list_count(list) != 48 || ex_shop_more(list)) return 7;
    // Editing the draft changes a capture before the timer updates the submitted query.
    if (!ex_input(field, "Jac") || ex_list_count(list) != 24 || !ex_timer_fire(0)) return 8;
    if (ex_shop_more(list) || !ex_ready() || ex_list_count(list) != 24) return 9;
    if (!ex_input(field, "Jacke") || !ex_timer_fire(0)) return 10;
    for (int i = 0; i < 3; ++i) if (!ex_shop_more(list)) return 11;
    if (ex_shop_more(list) || ex_list_count(list) != 81) return 12;
    if (!ex_input(field, "bad") || ex_timer_fire(0) || !ex_ready()) return 13;
}
''')

    def test_shop_function_bodies(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("app.contract", "product.contract"):
                (self.root / child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        product = (shop / "product.contract").read_text()
        detail = self.root / "product.contract"
        detail.write_text(product)
        original = self.generate(source)
        changed = source.replace('cs.find(c => c.handle == handle)?.title ?? ""', '"New title"')
        self.assertTrue(original != self.generate(changed))
        detail.write_text(product.replace('v.options.find(o => o.name == name)?.value ?? ""', '"New finish"'))
        self.assertTrue(original != self.generate(source))

    def test_derived_record_lengths(self):
        source = '''type Item = { id: string }
component App:
  derive first = [Item(id="one")]
  derive rest = [Item(id="two"), Item(id="three")]
  view:
    column:
      for item in first key=item.id:
        text(item.id, testId=item.id)
      for item in rest key=item.id:
        text(item.id, testId=item.id)
'''
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    return ex_count() != 4 || find("one") < 0 || find("two") < 0 || find("three") < 0;
}
''')

    def test_product_lists(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("data", "app.contract", "product.contract"):
                (self.root / child.name).symlink_to(child)
        product = (shop / "product.contract").read_text().replace('testId="product-carousel"', 'testId="photos"')
        (self.root / "product.contract").write_text(product)
        shutil.copytree(shop / "data", self.root / "data")
        path = self.root / "data/product-hearthline.json"
        reply = json.loads(path.read_text())
        reply["data"]["productRecommendations"] = []
        detail = reply["data"]["product"]
        detail["images"]["nodes"] = [{"url": f"https://shop.example/{i}.jpg"} for i in range(10)]
        detail["options"] = [{"name": "Finish", "optionValues": [{"name": str(i)} for i in range(100)]},
                             {"name": "Size", "optionValues": [{"name": "Large"}]}]
        detail["options"] += [{"name": f"Extra{i}", "optionValues": [{"name": "A"}]} for i in range(8)]
        variant = detail["variants"]["nodes"][0]
        detail["variants"]["nodes"] = [
            dict(variant, id=f"choice-{i}", selectedOptions=[{"name": "Finish", "value": str(i)},
                                                            {"name": "Size", "value": "Large"}])
            for i in range(21)
        ]
        path.write_text(json.dumps(reply))
        source = (shop / "app.contract").read_text()
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_ready() || !ex_go("/product/hearthline-jacket")) return 1;
    int last = 0;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && strstr(ex_text(i), "https://shop.example/9.jpg")) ++last;
    int photos = find("photos");
    if (ex_shop_scroll(photos, 1e300, 1e-300) || !ex_ready()) return 8;
    if (last != 1 || !ex_shop_scroll(photos, 900, 100) || ex_shop_scroll(photos, 1000, 100)) return 2;
    if (ex_shop_scroll(find("product-title"), 0, 100) || find("option-Size-Large") < 0) return 3;
    if (find("option-Finish-99") < 0 || find("option-Extra7-A") < 0) return 7;
    for (int i = 0; i < 21; ++i) {
        char option[32];
        snprintf(option, sizeof option, "option-Finish-%d", i);
        if (i && !ex_go("/product/hearthline-jacket")) return 4;
        if (!ex_press(find(option)) || !ex_press(find("add-to-cart"))) return 5;
    }
    if (find("cart-line-20") < 0 || find("cart-line-21") >= 0 || !ex_press(find("qty-inc-20"))) return 6;
    return strcmp(ex_text(find("qty-20")), "2") || strcmp(ex_text(find("qty-0")), "1");
}
''')
        for fields, why in (
            ({"images": {"nodes": [{}] * 11}}, "at most 10 images"),
            ({"options": [{}] * 11}, "at most 10 options"),
            ({"options": [{"optionValues": [{}] * 101}]}, "at most 100 option values"),
            ({"variants": {"nodes": [{"id": str(i)} for i in range(100)]}}, "catalog exceeds 100 variants"),
        ):
            with self.subTest(refusal=why):
                path.write_text(json.dumps({"data": {"product": {"id": "new", "handle": "new", **fields}}}))
                self.generate(source, refusal=why)

    def test_renamed_worker_package(self):
        for app in ("caltrain", "duo-lab"):
            with self.subTest(app=app), tempfile.TemporaryDirectory() as directory:
                self.entry = Path(directory) / "app.contract"
                original = c23.parent / "apps" / app
                for child in original.iterdir():
                    if child.name not in ("app.contract", "app.json"):
                        self.entry.with_name(child.name).symlink_to(child)
                entry = original / "app.contract"
                expected = subprocess.check_output([compiler, "--web", entry])
                config = json.loads(entry.with_suffix(".json").read_text())
                config["rust"]["module"]["package"] = "other-data"
                self.entry.with_suffix(".json").write_text(json.dumps(config))
                changed = "// Data queries\n" + entry.read_text().replace("  resource ", "  resource   ")
                self.assertEqual(expected, self.generate(changed, "--web"))

    def test_unused_worker_package(self):
        hello = (c23.parent / "apps/hello/app.contract").read_text()
        sample = ('type Location = {\n  lat: number,\n}\ntype Item = {\n  id: string,\n}\n'
                  'component App:\n  resource location = defaultLocation() as shape Location\n'
                  '  resource items = items() as shape Item[]\n  view:\n    text "Hello"\n')
        manifest = self.root / "app.json"
        for source in (hello, sample):
            manifest.write_text("{}")
            expected = self.generate(source, "--target", "android")
            for app in ("caltrain", "duo-lab"):
                with self.subTest(app=app, providers=source == sample):
                    original = c23.parent / "apps" / app
                    manifest.write_bytes((original / "app.json").read_bytes())
                    lines = (original / "app.contract").read_text().splitlines()
                    comments = "".join("// " + row + "\n" for row in lines if row.startswith("  resource "))
                    self.assertEqual(expected, self.generate(comments + source, "--target", "android"))

    def test_unused_shop_packages(self):
        hello = (c23.parent / "apps/hello/app.contract").read_text()
        expected = self.generate(hello)
        (self.root / "app.json").write_text('{"packages":["local/item-code","local/item-entry"]}')
        imports = ('use normalize as normalizeItemCode from "local/item-code"\n'
                   'use item-entry from "local/item-entry"\n')
        for header in ("", imports):
            with self.subTest(imports=bool(header)):
                self.assertEqual(expected, self.generate(header + hello))

    def test_android_worker_named_like_local_provider(self):
        calls = {
            "wall": "12, 0, 64, 1", "balls": "0, 1, 2", "dragon": "0, 1, 2, 3",
            "masonry": "10, 2", "spread": "100, 1", "ascii": "2, true, 20", "magazine": "12",
            "cards": "3", "posts": "10", "photos": "", "sceneGeometry": '"scene", 0, 500',
            "screen": '"list", "track"', "settings": '"2", "0"', "echo": '"/a", true, false',
            "countLetters": '"abc"', "rustConstants": "", "coins": "1",
        }
        def desk(arguments):
            reads = "".join(f"  resource value{i} = {op}({args}) as shape string\n"
                            for i, (op, args) in enumerate(arguments.items()))
            labels = "".join(f"      text value{i}\n" for i in range(len(arguments)))
            return self.generate(f"component Desk:\n{reads}  view:\n    column:\n{labels}", "--target", "android")

        self.assertIn(f"#define EX_WORKER_READS {len(calls)}".encode(), desk(calls))
        (self.root / "app.h").write_bytes(desk(dict.fromkeys(calls, "")))
        cc = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
        host = self.root / "host"
        subprocess.run([*cc, "-I", self.root, "-I", c23, c23 / "exact.c", "-x", "c", "-", "-lm", "-o", host],
                       check=True, input=br'''#include "exact.h"
#include <stdio.h>
#include <string.h>
static int invoke(const char *op, const char *args, int mutation, char *reply, int capacity) {
    if (mutation || strcmp(args, "[]")) return -1;
    return snprintf(reply, capacity, "\"%s\"", op);
}
int main(void) {
    ex_set_worker(invoke);
    ex_init();
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && *ex_text(i)) puts(ex_text(i));
}
''')
        self.assertEqual(subprocess.check_output([host], text=True).splitlines(), list(calls))

    def test_provider_without_local_assets(self):
        source = ('type Picture = { id: string, n: number, asset: string, title: string, tone: string }\n'
                  'type Scale = { label: string, multiplier: number }\ncomponent Desk:\n'
                  '  resource listing = photos() as shape Picture[]\n'
                  '  resource factors = rustConstants() as shape Scale\n  view:\n    text factors.label\n')
        self.assertIn(b"#define EX_WORKER_READS 2", self.generate(source, "--target", "android"))

    def test_provider_record_layout(self):
        source = '''type Sprite = { id: string, x: number, y: number, r: number, color: string }
type Layout = { text: string, balls: Sprite[] }
type Preferences = { count: number, errors: number }
component Desk:
  resource measured = balls(0, 100, 200) as shape Layout
  resource prefs = settings("1", "2") as shape Preferences
  view:
    text measured.text
'''
        header = self.generate(source, "--target", "android")
        self.assertIn(b"reflow_balls(", header)
        self.assertIn(b"storm_settings(", header)
        self.assertNotIn(b"EX_WORKER_READS", header)
        (self.root / "app.h").write_bytes(header)
        cc = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
        subprocess.run([*cc, "-fsyntax-only", "-I", self.root, c23 / "exact.c"], check=True)
        for replaced in (source.replace("color: string", "color: number"),
                         source.replace("200)", "200) when false"),
                         source.replace("100, 200", "false, 200")):
            with self.subTest(source=replaced):
                header = self.generate(replaced, "--target", "android")
                self.assertIn(b'worker_read(0,"balls"', header)
                self.assertNotIn(b"EX_REFLOW", header)

    def test_local_read_named_like_catalog_operation(self):
        module = self.root / "modules/item-code"
        module.mkdir(parents=True)
        (module / "module.contract").write_text('module:\n  read normalize(value: string) -> string\n')
        (self.root / "app.json").write_text('{"packages":["local/item-code","local/item-entry"]}')
        source = ('use normalize as formatCode from "local/item-code"\n'
                  'component App:\n  resource title = formatCode(value="Body") as shape string\n'
                  '  view:\n    text title\n')
        header = self.generate(source, "--web")
        self.assertIn(b'#define EX_LOCAL_READS [["item-code","normalize",', header)
        self.assertNotIn(b"#define EX_SHOP ", header)

    def test_schedule_bindings(self):
        original = c23.parent / "apps/caltrain"
        for child in original.iterdir():
            if child.name != self.entry.name:
                (self.root / child.name).symlink_to(child)
        source = (original / self.entry.name).read_text()
        expected = self.generate(source, "--target", "android")
        wrappers = source.replace("component Sky:", "component Background:").replace(
            "Sky(on=", "Background(on=").replace("component Pane:", "component Side:").replace(
            "Pane(tv=", "Side(tv=")
        self.assertEqual(expected, self.generate(wrappers, "--target", "android"))
        for old, new in (("location", "originPoint"), ("selectedId", "chosenId"),
                         ("northBoard", "outbound"), ("southBoard", "inbound"),
                         ("nowMs", "instant"), ("query", "filterText"),
                         ("allStations", "stops"), ("Station", "Stop"), ("Departure", "Trip")):
            with self.subTest(binding=old):
                renamed = re.sub(rf"\b{old}\b", new, source)
                self.assertNotEqual(source, renamed)
                self.assertEqual(expected, self.generate(renamed, "--target", "android"))
        renamed = source.replace("resource station =", "resource stop =").replace(
            "station=station.name", "station=stop.name").replace("station=station,", "station=stop,")
        self.assertEqual(expected, self.generate(renamed, "--target", "android"))
        nearest = "  resource nearby = nearest(location, 3) as shape Station[]\n"
        reordered = source.replace(nearest, "").replace("  resource station =", nearest + "  resource station =")
        self.assertNotEqual(reordered, source)
        self.generate(reordered, "--target", "android")
        origin = "  resource location = defaultLocation() as shape Location\n"
        early = source.replace(origin, "").replace("  resource activities =", origin + "  resource activities =")
        self.generate(early, "--target", "android")
        extra = origin.replace("resource location", "resource anotherLocation")
        self.generate(source.replace(origin, origin + extra), "--target", "android")

        for old, new, error in (
            ("nearest(location, 3)", 'nearest(location, "3")', "number"),
            ("distance: number", "distance: string", "distance"),
            ('"north", nowMs', '"north", missingClock', "missingClock"),
        ):
            with self.subTest(change=new):
                self.generate(source.replace(old, new), "--target", "android", refusal=error)

    def test_schedule_arguments(self):
        (self.root / "app.json").write_text(
            '{"app":{"name":"Service","id":"dev.exact.service"},"rust":{"module":{"package":"schedule-test"}}}')
        source = '''type Point = { lat: number, lon: number }
type Stop = { id: string, name: string, zone: number, distance: number }
type Trip = { id: string, train: number, service: string, headsign: string, at: number }
component Another:
  resource point = defaultLocation() as shape Point
  resource selected = station("paloalto", point) as shape Stop
  resource other = board("sf", "north", 0) as shape Trip[]
  resource boardList = board("mv", "north", 0) as shape Trip[]
  resource closest = nearest(point, 5) as shape Stop[]
  resource stops = stations(point) as shape Stop[]
  resource hits = search("PaLo", point) as shape Stop[]
  view:
    scroll width="100%" height="100%":
      text selected.name
      text `sizes ${other.length} ${boardList.length} ${closest.length} ${stops.length} ${hits.length}`
      for trip in boardList key=trip.id:
        text trip.id
'''
        (self.root / "app.h").write_bytes(self.generate(source, "--target", "android"))
        command = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
        exe = self.root / "run"
        subprocess.run([*command, "-I", self.root, c23 / "exact.c", c23 / "headless.c", "-o", exe, "-lm"], check=True)
        shown = subprocess.check_output([exe], text=True)
        self.assertIn("Palo Alto", shown)
        self.assertIn("sizes 0 48 5 9 1", shown)
        self.assertEqual(shown.count("mv-north-"), 48)

    def test_examples(self):
        def linux_http(source):
            self.entry.write_text(source)
            result = subprocess.run([compiler, "--target", "linux", self.entry], capture_output=True,
                                    env={**os.environ, "SAMPLE_DATA": "0"})
            self.assertEqual(result.returncode, 0, result.stderr.decode())
            return result.stdout

        for app in ("shop", "caltrain", "form-check", "duo-lab"):
            with self.subTest(app=app), tempfile.TemporaryDirectory() as directory:
                self.entry = Path(directory) / "app.contract"
                original = c23.parent / "apps" / app
                for child in original.iterdir():
                    if child.name != self.entry.name:
                        self.entry.with_name(child.name).symlink_to(child)
                text = (original / "app.contract").read_text()
                expected = self.generate(text, "--web")
                edited = text.replace("use ", "use   ", 1).replace(" from ", "   from   ", 1)
                if app == "shop":
                    first, second, rest = edited.split("\n", 2)
                    edited = second + "\n" + first + "\n" + rest
                    http = linux_http(text)
                    self.assertIn(b"#define EX_HTTP_SOURCES", http)
                    for old in ("home", "collection", "search"):
                        with self.subTest(operation=old):
                            changed = text.replace("source " + old + "(", "source fetchRows(")
                            self.generate(changed, "--web", refusal="unknown catalog operation")
                            changed = changed.replace("shopApi." + old + "(", "shopApi.fetchRows(")
                            self.assertEqual(expected, self.generate(changed, "--web"))
                            self.assertEqual(http, linux_http(changed).replace(b"fetchRows", old.encode()))
                    self.generate(text.replace("resource searchPages", "resource collectionPages"),
                                  refusal="duplicate catalog resource")
                    for old, new in (("shopApi", "catalogApi"), ("collectionHandle", "categoryHandle")):
                        self.assertIn(old, text)
                        renamed = text.replace(old, new)
                        with self.subTest(rename=old, host="web"):
                            web = self.generate(renamed, "--web")
                            self.assertEqual(expected, web.replace(new.encode(), old.encode()))
                        with self.subTest(rename=old, host="linux"):
                            self.assertEqual(http, linux_http(renamed).replace(new.encode(), old.encode()))
                if app == "form-check":
                    edited = edited.replace("reference-page", "manual-pane")
                self.assertTrue(expected == self.generate("\ufeff// Header\n\n" + edited, "--web"))

    def test_schedule_action_props(self):
        original = c23.parent / "apps/caltrain"
        for child in original.iterdir():
            if child.suffix == ".contract":
                source = child.read_text().replace('testId="deck-card"', 'testId="panel-card"')
                source = source.replace("loaded:", "ready:").replace("load=loaded", "load=ready")
                (self.root / child.name).write_text(source)
            else:
                (self.root / child.name).symlink_to(child)
        source = self.entry.read_text().replace("Deck(loaded=", "Deck(ready=")
        source = source.replace("station-search", "filter-box").replace("dep-${d.id}", "trip-${d.id}")
        source = source.replace("recordDeckLoad", "announce").replace("recordDeckMessage", "receive")
        source = source.replace("id, over", "id, inside").replace("hoverOn = over", "hoverOn = inside")
        for action in ("focusSearch", "blurSearch", "searchKey", "hoverStation", "focusDeparture"):
            source = source.replace(f"action {action}", f"action handle_{action}")
            source = source.replace(f"{action}={action}", f"{action}=handle_{action}", 1)
        # A prop takes precedence over an unrelated action of the same name in the caller.
        source = source.replace("  action toggleSky:",
                                "  action focusSearch:\n    searchFocused = false\n  action toggleSky:")
        self.generate(source, "--web")
        self.run_app(self.generate(source, "--target", "linux"), r'''
#include <assert.h>
int main(void) {
    ex_init();
    assert(ex_train_focus(find("trip-mv-north-131"),1));
    assert(ex_press(find("change-station")));
    int box=find("filter-box");
    assert(ex_train_focus(box,1) && ex_shortcut(box,"P",0));
    assert(!strcmp(ex_text(find("search-hint")),"searching · last key P"));
    assert(ex_train_focus(box,0) && find("search-hint")<0);
    assert(ex_event(find("station-mv"),EX_HOVER,"true") && find("station-hot-mv")>=0);
    assert(ex_press(find("station-mv")));
    for (int i=0;i<2;++i) {
        if (i) assert(ex_press(find("sky-toggle")));
        assert(ex_press(find("open-deck")) && find("panel-card")>=0);
        assert(ex_train_load() && !strcmp(ex_text(find("deck-message")),"deck-ready"));
        assert(ex_press(find("panel-card")) && !strcmp(ex_text(find("deck-message")),"deck-tapped"));
        assert(ex_press(find("deck-back")) && !ex_train_load());
    }
}
''')

    def test_component_names_do_not_select_hosts(self):
        assets = self.root / "assets"
        assets.mkdir()
        (assets / "square.ttf").symlink_to(c23.parent / "layout/corpus/data/flow-square.ttf")
        single = 'font "Square" = "assets/square.ttf"\n'
        weights = 'font "Square":\n  400 = "assets/square.ttf"\n  700 = "assets/square.ttf"\n'
        for count, font in ((1, single), (2, weights)):
            source = font + 'component App:\n  view:\n    text "Hello"\n'
            expected = self.generate(source, "--target", "linux")
            flags = [line for line in expected.splitlines() if line.startswith(b"#define ")]
            self.assertIn(f"#define EX_FACES {count}".encode(), flags)
            self.assertNotIn(b"#define EX_TYPE_TOUR 1", flags)
            self.assertNotIn(b"#define EX_SHEET 1", flags)
            for name in ("SheetApp", "TypeTour"):
                with self.subTest(faces=count, name=name):
                    renamed = source.replace("component App:", f"component {name}:")
                    self.assertEqual(self.generate(renamed, "--target", "linux"), expected)

    def test_sheet_bindings(self):
        source = (c23.parent / "apps/sheet/app.contract").read_text()
        expected = self.generate(source, "--target", "linux")
        self.assertEqual(expected.count(b"static SheetSmall "), 2)
        self.assertIn(b"sheet_order(", expected)
        changed = source
        for old, new in (("origin", "snapshot"), ("revisions", "changes"),
                         ("tableRows", "records"), ("readCell", "cellAt"),
                         ("Cell", "Value"), ("SheetRow", "DataRow"),
                         ("CellSelection", "RangeData"), ("Edit", "Change"),
                         ("displayed", "printValue"), ("textAt", "wordAt"),
                         ("selectionSummary", "report"), ("matchingCells", "findResults"),
                         ("jump", "advance"), ("filledAt", "hasValue")):
            # Preserve test IDs and quoted control labels.
            changed, count = re.subn(r'(?<![\w"`-])' + old + r"\b", new, changed)
            self.assertGreater(count, 0, old)
        for old, new in (("input", "document"), ("sheet", "calculation")):
            changed = changed.replace(f"resource {old} =", f"resource {new} =")
            changed = changed.replace(f"{old}.", f"{new}.").replace(f"({old})", f"({new})")
            changed = changed.replace(f"refresh {old}", f"refresh {new}")
        self.assertTrue(self.generate(changed, "--target", "linux") == expected)
        for original, changed in (("sortRows(tableRows.", "sortRows(retained."),
                                  ("rows.at(r)", "rows.at(c)"),
                                  ('Cell(address=""', 'Cell(address="missing"')):
            with self.subTest(changed=changed):
                self.assertTrue(self.generate(source.replace(original, changed), "--target", "linux") != expected)

    def test_sheet_function_bodies(self):
        source = (c23.parent / "apps/sheet/app.contract").read_text()
        for name, body in (("selectionSummary", '"alternate total"'),
                           ("matchingCells", "[1]"), ("jump", "start")):
            source, count = re.subn(rf"(fn {name}\(.*\n)(?:  .+\n)+", rf"\g<1>  {body}\n", source)
            self.assertEqual(count, 1, name)
        rows = [{"index": i, "cells": [{"address": f"A{i + 1}", "source": str(i)}]} for i in range(2)]
        reply = json.dumps({"columns": ["A"], "rows": rows, "start": 0, "firstFormula": 2})
        self.run_app(self.generate(source, "--target", "linux"), r'''
int main(int argc, char **argv) {
    ex_init();
    for (int i = 0; i < 2; ++i)
        if (argc != 3 || !ex_sheet_reply(i, ex_sheet_token(i), argv[i+1], (int)strlen(argv[i+1]))) return 1;
    if (!ex_shortcut(0, "ArrowDown", 2) || strcmp(ex_text(find("address")), "A1")) return 2;
    if (!ex_input(find("find"), "absent") || !ex_press(find("next-match")) ||
        strcmp(ex_text(find("address")), "A2")) return 3;
    if (!ex_input(find("find"), "A1:A2") || !ex_press(find("go-to")) ||
        strcmp(ex_text(find("selection-summary")), "alternate total")) return 4;
    return 0;
}
''', json.dumps({"text": "0\n1", "csv": False}), reply)

    def test_sheet_operation_collision(self):
        source = """type Table = { text: string, csv: bool }
type Point = { x: number }
fn displayed(message: string) -> string:
  message
component Grid:
  state origin = Point(x=3)
  state revisions: Point[] = []
  resource data = tableText() as shape Table
  resource copy = tableText() as shape Table
  resource total = calculate(data.text) as shape number
  action reload:
    refresh data
  view:
    button (displayed(total.toString())) press=reload
"""
        header = self.generate(source, "--target", "android")
        self.assertIn(b"sheet_refresh(0)", header)
        self.assertIn(b'worker_read(0,"calculate"', header)
        self.assertNotIn(b"SheetSmall", header)
        self.assertNotIn(b"sheet_display(", header)

    def test_renamed_sheet(self):
        source = (c23.parent / "apps/sheet/app.contract").read_text()
        renamed = source.replace("component SheetApp:", "component Ledger:")
        self.assertNotEqual(source, renamed)
        expected = self.generate(source, "--target", "linux")
        self.assertIn(b"#define EX_SHEET 1", expected)
        self.assertIn(b"SheetSmall", expected)
        self.assertEqual(self.generate(renamed, "--target", "linux"), expected)

    def test_checkout_requires_reporter_package(self):
        # A function name alone cannot opt an app into the sample transport.
        text = (c23.parent / "apps/sentry/app.contract").read_text()
        hello = (c23.parent / "apps/hello/app.contract").read_text()
        manifest = self.root / "app.json"
        for flags in ((), ("--web",), ("--target", "linux"), ("--target", "android")):
            with self.subTest(flags=flags):
                manifest.write_text('{"packages":["local/other"]}')
                self.generate(text, *flags, refusal="local/reporter")
                manifest.write_text('{"packages":["local/reporter"]}')
                self.assertIn(b"#define EX_SENTRY 1", self.generate(text, *flags))
                # A manifest entry without the resource must also stay inert.
                self.assertNotIn(b"EX_SENTRY", self.generate(hello, *flags))
        manifest.unlink()
        self.generate(text, refusal="local/reporter")
        self.assertNotIn(b"EX_SENTRY", self.generate(hello, "--web"))

    def test_web_uses_shared_deck(self):
        root = c23.parent / "apps/caltrain"
        for child in root.iterdir():
            if child.name not in ("app.contract", "deck.android.contract"):
                self.entry.with_name(child.name).symlink_to(child)
        text = (root / "app.contract").read_text()
        self.generate(text, "--web")
        self.generate(text, "--target", "ios")
        self.generate(text, "--target", "macos")

    def run_app(self, header, body, *args):
        (self.root / "app.h").write_bytes(header)
        probe = self.root / "host.c"
        probe.write_text('#define main run_script\n#include "headless.c"\n#undef main\n' + body)
        cc = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
        exe = self.root / "host"
        subprocess.run([*cc, "-I", self.root, "-I", c23, c23 / "exact.c", probe,
                        "-o", exe, "-lm"], check=True)
        subprocess.run([exe, *args], check=True)

    def test_shop_product_variants(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("data", self.entry.name):
                self.entry.with_name(child.name).symlink_to(child)
        data = self.root / "data"
        shutil.copytree(shop / "data", data)
        variants = []
        for size, finish, amount in (("S", "Red", "1"), ("M", "Red", "2"), ("M", "Blue", "3.5"),
                                     ("S", "Blue", "4.75"), ("S", "Green", "1275000.09")):
            variants.append({
                "id": f"sku-{finish}-{size}", "title": f"{size} {finish}",
                "availableForSale": finish != "Red",
                "selectedOptions": [{"name": "Size", "value": size}, {"name": "Finish", "value": finish}],
                "price": {"amount": amount, "currencyCode": "USD"}, "compareAtPrice": None,
            })
        product = {
            "id": "pack", "handle": "pack", "title": "Day pack", "description": "",
            "images": {"nodes": [{"url": f"/pack-{i}.jpg", "altText": str(i)} for i in range(5)]},
            "options": [{"name": name, "optionValues": [{"name": v} for v in values]}
                        for name, values in (("Size", ["S", "M"]), ("Finish", ["Red", "Blue", "Green"]))],
            "variants": {"nodes": variants},
        }
        (data / "product-pack.json").write_text(json.dumps({
            "data": {"product": product, "productRecommendations": []},
        }))
        product.update(id="sample", handle="sample", variants={"nodes": []}, options=[])
        (data / "sample.json").write_text(json.dumps({
            "data": {"product": product, "productRecommendations": []},
        }))
        source = (shop / "app.contract").read_text().replace("l.quantity + 1", "l.quantity + 100")
        source = source.replace("  mutation updated as",
                                "  mutation cleared as shape CartData queue\n  mutation updated as")
        source = source.replace("  action explain(", """
  action clearLine:
    send cleared = shopApi.updateLines("CartLinesUpdate", cartLinesUpdateDocument(), UpdateVariables(cartId=cart.id, lines=[UpdateLine(id="sku-Green-S", quantity=0)]))

  action explain(""")
        source = source.replace("        outlet", """        outlet
        button "Clear" testId="clear-line" press=clearLine
        text(`${updated?.cart?.totalQuantity ?? 0}`, testId="saved-count")
        text(cleared?.cart?.cost?.subtotalAmount?.currencyCode ?? "", testId="empty-currency")""", 1)
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_ready() || !ex_go("/product/pack") || find("product-title") < 0) return 1;
    if (strcmp(ex_text(find("product-price")), "$3.50") ||
        !ex_shop_scroll(find("product-carousel"), 1200, 300)) return 2;
    if (!ex_press(find("option-Size-S")) || strcmp(ex_text(find("option-label-Finish")), "Blue") ||
        strcmp(ex_text(find("product-price")), "$4.75")) return 3;
    if (!ex_press(find("option-Finish-Green")) || !ex_press(find("add-to-cart"))) return 4;
    if (strcmp(ex_text(find("cart-subtotal")), "$1275000.09") || !ex_press(find("qty-inc-0")) ||
        strcmp(ex_text(find("qty-0")), "101") ||
        strcmp(ex_text(find("cart-subtotal")), "$128775009.09")) return 5;
    if (!ex_go("/product/pack") || !ex_press(find("add-to-cart")) ||
        strcmp(ex_text(find("cart-subtotal")), "$128775012.59")) return 6;
    if (!ex_press(find("qty-dec-1")) || find("cart-line-1") >= 0 ||
        strcmp(ex_text(find("cart-subtotal")), "$128775009.09")) return 7;
    if (!ex_press(find("clear-line")) || strcmp(ex_text(find("saved-count")), "101")) return 8;
    if (strcmp(ex_text(find("empty-currency")), "USD")) return 9;
    if (!ex_go("/product/sample") || find("add-to-cart") < 0 || !ex_disabled(find("add-to-cart"))) return 10;
    return 0;
}
''')

    def test_item_input_without_catalog(self):
        (self.root / "app.json").write_text('{"packages":["local/item-code","local/item-entry"]}')
        source = '''use normalize as clean from "local/item-code"
use item-entry from "local/item-entry"
api updates:
  url "https://updates.example"
  source read() -> string:
    get "/status"
component Desk:
  state label = ""
  resource status = updates.read()
  mutation answer as shape string then show
  action submit(value: string):
    send answer = clean(value=value)
  action show:
    match answer:
      some(code):
        label = code
      none:
        label = "missing"
  view:
    column:
      item-entry(prompt="Reference", entered=submit, testId="field")
      text label testId="result"
'''
        header = self.generate(source, "--web")
        self.assertNotIn(b"#define EX_SHOP", header)
        self.run_app(header, r'''
int main(void) {
    ex_init();
    return !ex_ready() || !ex_input(find("field"), " ab-42 ") ||
           strcmp(ex_text(find("result")), "AB-42");
}
''')

    def test_catalog_without_item_input(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        source = re.sub(r'(?m)^use .* from "local/item-.*"\n', "", source)
        source = source.replace("send itemCode = normalizeItemCode(value=value)", "query = value")
        source = re.sub(r'item-entry\(.*\)', 'text "Search"', source)
        source = source.replace("shopApi", "inventory")
        source = source.replace("api inventory:", '''api updates:
  url "https://updates.example"
  source read() -> string:
    get "/status"
api inventory:''')
        source = source.replace("  resource searchPages", "  resource status = updates.read()\n  resource searchPages")
        self.run_app(self.generate(source, "--web"), r'''
int main(void) {
    ex_init();
    return !ex_ready() || find("collection-chip-0") < 0 || ex_request_count() != 1;
}
''')

    def test_shop_item_code(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        source = source.replace('state query = ""', 'state rawTerm = ""')
        source = source.replace("    query\n", "    query = rawTerm\n")
        source = source.replace("when query != submitted key=query:", "when rawTerm != submitted key=rawTerm:")
        source = source.replace("query = code", 'rawTerm = code + "!"')
        source = source.replace("query = v", "rawTerm = v")
        source = source.replace("submitted = query.trim()", "submitted = rawTerm.trim()")
        self.generate(source)
        for old, new in (("itemCode", "reply"), ("applyItemCode", "showCode"),
                         ("enterCode", "readCode"), ("normalizeItemCode", "formatCode")):
            source = source.replace(old, new)
        apple = ("\x1cA\x1f!", "B!", "\ufeffC\ufeff!", "D!")
        for host, expected in (("android", ("A!", "\x85B\x85!", "\ufeffC\ufeff!", "\u200bD\u200b!")),
                               ("linux", ("\x1cA\x1f!", "B!", "\ufeffC\ufeff!", "\u200bD\u200b!")),
                               ("web", ("\x1cA\x1f!", "\x85B\x85!", "C!", "\u200bD\u200b!")),
                               ("macos", apple), ("ios", apple)):
            with self.subTest(host=host):
                self.run_app(self.generate(source, "--target", host), r'''
int main(int argc, char **argv) {
    ex_init();
    if (!ex_ready() || !ex_press(find("tab-search"))) return 1;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || strcmp(ex_tag(i), "item-entry")) continue;
        int field = find("search-input");
        const char *values[] = {"\034a\037", "\u0085b\u0085", "\ufeffc\ufeff", "\u200bd\u200b"};
        if (argc != 5) return 6;
        for (int j = 0; j < 4; ++j) {
            if (!ex_input(i, values[j]) || strcmp(ex_text(field), argv[j+1])) return 2;
            if (!ex_input(field, "") || !ex_visible(i)) return 3;
        }
        if (!ex_input(i, "   ") || strcmp(ex_text(field), "!")) return 4;
        return 0;
    }
    return 5;
}
''', *expected)

    def test_empty_records_share_storage(self):
        source = ('type Empty = {\n}\nfn label(item: Empty) -> string:\n  "Ready"\n'
                  'component App:\n  view:\n    column:\n' + '      text label(Empty())\n' * 257)
        self.assertNotIn(b"static ObjectStorage objects[", self.generate(source))

    def test_find_every_in_action(self):
        source = '''type Marker = { value: number }
type Rule = { title: string, items: Marker[] }
component App:
  state choices: Rule[] = [Rule(title="A", items=[Marker(value=5), Marker(value=2)]), Rule(title="B", items=[Marker(value=8)])]
  state message = "Ready"
  action apply(low: number):
    let found = choices.find(row => row.items.every(item => item.value > low))
    message = found?.title ?? "Missing"
  view:
    column:
      button(message, press=apply(3), testId="find")
      button("Higher", press=apply(8), testId="higher")
'''
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_press(find("find")) || strcmp(ex_text(find("find")), "B")) return 1;
    return !ex_press(find("higher")) || strcmp(ex_text(find("find")), "Missing");
}
''')

    def test_shop_product_bindings(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("app.contract", "product.contract", "helpers.contract", "shapes.contract"):
                (self.root / child.name).symlink_to(child)

        def renamed(file):
            text = (shop / file).read_text()
            return text.replace("ProductVariables", "ItemKey").replace("ProductData", "ItemResponse").replace(
                "ProductDetail", "DisplayItem")

        source, product, helpers, shapes = map(renamed, ("app.contract", "product.contract", "helpers.contract", "shapes.contract"))
        shapes = shapes.replace("type ItemKey = {\n  handle:", "type ItemKey = {\n  slug:")
        for old, new in (("images", "photos"), ("variants", "styles"), ("initialVariant", "firstStyle")):
            shapes = shapes.replace("  " + old + ":", "  " + new + ":", 1)
            helpers = helpers.replace("      " + old + "=", "      " + new + "=")
            product = product.replace("detail." + old, "detail." + new)
        (self.root / "shapes.contract").write_text(shapes)
        (self.root / "helpers.contract").write_text(helpers.replace("title=p.title,", 'title=p.title + "!",'))
        source = source.replace("derive detail = productView(productRaw, handle)",
                                "derive raw = productRaw\n  derive detail = productView(raw, handle)")
        source = source.replace("source product(", "source item(").replace("shopApi.product(", "shopApi.item(")
        source = source.replace("productRaw", "answer").replace("retryProduct", "reloadItem")
        source = source.replace("operationName: string, query: string, variables: ItemKey",
                                "variables: ItemKey, operationName: string, query: string")
        source = source.replace('"Product", productDocument(), ItemKey(handle=handle)',
                                'ItemKey(slug="hearthline-jacket"), "Product", productDocument()')
        source = source.replace("busy=cartBusy, add=add", "busy=cartBusy, buy=add")
        product = product.replace("component ProductScreen",
            "type Teaser = { name: string, subtotal: string, values: string[], lines: string[] }\ncomponent ProductScreen")
        product = product.replace("  action choose", '  derive sample = Teaser(name="Tag", subtotal="", '
                                  'values=["x","y","z"], lines=["a","b","c","d","e","f"])\n  action choose')
        product = product.replace("      scroll(flex=1,", '''      for token, n in sample.values key=token:
        text(token, testId=`value-${n}`)
      for token, n in sample.lines key=token:
        text(token, testId=`line-${n}`)
      scroll(flex=1,''')
        product = product.replace("add: action", "buy: action").replace("add(selected.id)", "buy(selected.id)")
        product = product.replace('selected.id != ""', 'selected.title == "Slate"')
        product = product.replace("state page = 0", "state page = 2")
        product = product.replace("round(x / e.clientWidth)", "round(x * 3 / e.clientWidth)")
        product = product.replace("o.value == value :", 'o.value == "Slate" :')
        for old, new in (("ProductScreen", "ItemPanel"), ("detail", "itemInfo"), ("variantId", "currentId"),
                         ("selected", "choice"), ("choose", "pick"), ("paged", "scrolled"),
                         ("page", "slide"), ("addSelected", "putInBasket")):
            product = product.replace(old, new)
            if old in ("ProductScreen", "detail"):
                source = source.replace(old, new)
        (self.root / "product.contract").write_text(product)
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_go("/product/breakwater-jacket") || strcmp(ex_text(find("product-title")), "Hearthline Jacket!")) return 1;
    if (find("value-2") < 0 || find("line-5") < 0) return 6;
    int gallery = find("product-carousel");
    if (ex_shop_scroll(gallery, 250, 375) || !ex_shop_scroll(gallery, 125, 375)) return 2;
    ex_press(find("add-to-cart"));
    if (strcmp(ex_location(), "/product/breakwater-jacket")) return 3;
    if (!ex_press(find("option-Finish-Fern")) || strcmp(ex_text(find("option-label-Finish")), "Slate")) return 4;
    if (!ex_press(find("add-to-cart")) || strcmp(ex_location(), "/cart")) return 5;
    return strcmp(ex_text(find("cart-subtotal")), "$123.58") != 0;
}
''')
        self.generate(source.replace("refresh answer", "refresh unseen"), refusal="unknown resource")

    def test_catalog_projections_and_codes(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("data", "app.contract", "helpers.contract"):
                (self.root / child.name).symlink_to(child)
        data = self.root / "data"
        shutil.copytree(shop / "data", data)
        codes = data / "item-codes.json"
        codes.write_text('{"data":{"itemCodes":{"ARC-7":"breakwater-jacket"}}}')
        helpers = (shop / "helpers.contract").read_text()
        helpers = helpers.replace("title=c.title,", 'title=c.title + "!",')
        (self.root / "helpers.contract").write_text(helpers)
        source = (shop / "app.contract").read_text()
        source = source.replace("derive found =", "derive hits =").replace("found.loaded", "hits.loaded")
        source = source.replace("    found\n", "    found = hits\n")
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_ready() || !ex_press(find("tab-search"))) return 1;
    int field = find("search-input");
    if (!ex_input(field, "arc-7") || !ex_timer_fire(0)) return 2;
    int results = find("search-results");
    if (ex_list_count(results) != 1 || !ex_list_bind(results, 0)) return 3;
    for (int j = 0; j < ex_count(); ++j)
        if (ex_visible(j) && !strcmp(ex_text(j), "Breakwater Jacket!")) return 0;
    return 4;
}
''')
        codes.write_text('{"data":{"itemCodes":{"A":123}}}')
        self.generate(source, refusal="expected an item code and product handle")

    def test_shop_home_arguments(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        call = 'shopApi.home("Home", homeDocument(), NoVariables())'
        self.assertIn(call, source)
        for edit, error in ((call.replace('"Home"', "false"), "type mismatch"),
                            ("shopApi.home()", "argument 1 is missing"),
                            (call + " unexpected", "unexpected syntax")):
            with self.subTest(edit=edit):
                self.generate(source.replace(call, edit), "--target", "linux", refusal=error)
        inactive = source.replace(call, call + " when false")
        self.run_app(self.generate(inactive), r'''
int main(void) {
    ex_init();
    return !ex_ready() || find("collection-chip-0") >= 0 || ex_request_count();
}
''')

    def test_shop_product_match(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text().replace("productRaw", "answer")
        start = source.index("        Ok(_):", source.index("match answer:"))
        failed = source.index("        Failed(_):", start)
        pending = source.index("        Pending:", failed)
        end = source.index("\ncomponent SearchRoute", pending)
        good, error, wait = source[start:failed], source[failed:pending], source[pending:end]
        wildcard = '        _:\n          text("Other")\n'

        def arms(body):
            return source[:start] + body + source[end:]

        explicit = self.generate(arms(good.replace("Ok(_)", "Outcome.Ok(_)") + wildcard))
        fallback = self.generate(arms(error + good.replace("Ok(_)", "_")))
        self.assertTrue(explicit == fallback == self.generate(source))
        for body, why in ((good + error, "incomplete product match"),
                          (good + wait + wait, "duplicate match pattern"),
                          (error + error + wildcard, "duplicate match pattern"),
                          (wildcard + good, "unreachable arm after wildcard"),
                          (error.replace("Failed(_)", "Failed()") + wildcard, "expected a name"),
                          (wait.replace("Pending:", "Pending(v):") + wildcard, "expected ')'")):
            with self.subTest(body=body[:30]):
                self.generate(arms(body), refusal=why)

    def test_shop_catalog_files(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("data", self.entry.name):
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        data = self.root / "data"
        data.mkdir()
        for old, new in (("home", "front"), ("collection-1", "z"), ("collection-4", "a"),
                         ("product-hearthline", "item")):
            shutil.copyfile(shop / f"data/{old}.json", data / f"{new}.json")
        (data / "unrelated.json").write_text('{"data":{"search":{"nodes":[]}}}')
        header = self.generate(source)
        (data / "a.json").rename(data / "zz.json")
        self.assertEqual(header, self.generate(source))
        self.run_app(header, r'''
int main(void) {
    ex_init();
    if (!ex_ready() || !ex_press(find("collection-chip-0"))) return 1;
    int grid = find("product-grid");
    if (!ex_shop_more(grid) || ex_list_count(grid) != 18 || ex_shop_more(grid)) return 2;
    if (!ex_list_bind(grid, 0) || !ex_press(find("product-card-0")) || find("product-price") < 0)
        return 3;
    return !ex_go("/product/breakwater-jacket") || find("error-state") < 0;
}
''')
        detail = data / "item.json"
        shutil.copyfile(detail, data / "copy.json")
        self.generate(source, refusal="duplicate catalog product")
        duplicate = json.loads(detail.read_text())
        duplicate["data"]["product"].update(id="another", handle="another")
        (data / "copy.json").write_text(json.dumps(duplicate))
        self.generate(source, refusal="duplicate catalog variant id")
        detail.unlink()
        (data / "copy.json").unlink()
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    return !ex_ready() || !ex_go("/product/hearthline-jacket") || find("error-state") < 0;
}
''')

    def test_shop_catalog_size(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name not in ("data", "helpers.contract", self.entry.name):
                self.entry.with_name(child.name).symlink_to(child)
        helpers = (shop / "helpers.contract").read_text().replace("cardsPerRow", "columns")
        helpers = helpers.replace("fn columns() -> number:\n  2", "fn columns() -> number:\n  1 + 2")
        (self.root / "helpers.contract").write_text(helpers)
        data = self.root / "data"
        shutil.copytree(shop / "data", data)
        home = data / "home.json"
        reply = json.loads(home.read_text())
        featured = reply["data"]["products"]["nodes"]
        featured[0]["title"] = "Custom product exclusive"
        featured[1]["title"] = "Custom product already in grid"
        featured.reverse()
        home.write_text(json.dumps(reply))
        for page in range(1, 5):
            path = data / f"collection-{page}.json"
            reply = json.loads(path.read_text())
            items = reply["data"]["collection"]["products"]["nodes"]
            del items[-page:]
            items[-1]["title"] = f"Custom product {page}"
            # Each reply fits separately, but the 74 cards together exceed 64 KiB of text.
            for item in items:
                item["featuredImage"]["altText"] = "x" * 900
            path.write_text(json.dumps(reply))

        source = (shop / "app.contract").read_text()
        self.run_app(self.generate(source), r'''
int main(void) {
    ex_init();
    if (!ex_ready() || !ex_press(find("collection-chip-0"))) return 1;
    int grid = find("product-grid");
    if (ex_list_count(grid) != 8) return 2;
    if (!ex_list_bind(grid, 0) || find("product-card-2") < 0) return 4;
    if (!ex_shop_more(grid) || !ex_shop_more(grid) || !ex_shop_more(grid) || ex_shop_more(grid)) return 5;
    if (ex_list_count(grid) != 25 || !ex_list_bind(grid, 24) || find("product-card-73") < 0) return 6;
    if (!ex_press(find("tab-search")) || !ex_input(find("search-input"), "Custom product") ||
        !ex_timer_fire(0)) return 3;
    int list = find("search-results");
    return ex_list_count(list) != 5 || ex_shop_more(list);
}
''')

        (data / "collection-4.json").write_text('{"data":{"collection":{"products":{"nodes":{}}}}}')
        self.generate(source, refusal="collection-4.json")
        for path in data.glob("collection-*.json"):
            path.write_text(json.dumps({"data": {"collection": {"products": {"nodes": [{}] * 256}}}}))
        self.generate(source, refusal="catalog exceeds 1024 searchable products")

    def test_shop_pages(self):
        shop = c23.parent / "apps/shop"
        for child in shop.iterdir():
            if child.name != self.entry.name:
                self.entry.with_name(child.name).symlink_to(child)
        source = (shop / "app.contract").read_text()
        self.generate(source.replace("more searchPages", "more wrongPages"),
                      refusal="unknown resource")
        for old, new in (("searchPages", "matches"), ("moreSearch", "loadResults"),
                         ("retryCollection", "tryAgain"), ("moreCollection", "loadProducts")):
            source = source.replace(old, new)
        source = source.replace('testId="product-grid"', 'testId="products"')
        source = source.replace("handle=collectionHandle, first=24", "handle=collectionHandle, first=5")
        source = source.replace("limit 16\n    when collectionHandle", "limit 3\n    when collectionHandle")
        source = source.replace("query=submitted, first=24", "first=3 + 4, query=submitted")
        source = source.replace('limit 16\n    when submitted != ""',
                                'limit 2\n    when submitted != "" && submitted != "J"')
        self.run_app(self.generate(source), r'''
static int submit(const char *query) {
    return ex_input(find("search-input"), query) && ex_timer_fire(0);
}

#define CHECK(expr) do { if (!(expr)) { puts(#expr); return 1; } } while (0)
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_press(find("tab-search")));
    CHECK(submit("Jacket"));
    int list = find("search-results");
    CHECK(ex_list_count(list) == 7);
    CHECK(ex_shop_more(list) && ex_list_count(list) == 14);
    CHECK(!ex_shop_more(list) && ex_list_count(list) == 14);
    CHECK(submit("Jack") && ex_list_count(find("search-results")) == 7);
    CHECK(submit("J") && find("search-results") < 0);
    CHECK(submit("Jack") && ex_list_count(find("search-results")) == 7);
    CHECK(submit("") && find("search-results") < 0);

    // Five cards take three rows. The next page fills the last row first.
    CHECK(ex_press(find("tab-home")) && ex_press(find("collection-chip-0")));
    int grid = find("products");
    CHECK(ex_list_count(grid) == 3);
    CHECK(ex_shop_more(grid) && ex_list_count(grid) == 5);
    CHECK(ex_list_bind(grid, 0) && ex_press(find("product-card-0")));
    CHECK(find("product-price") >= 0 && ex_back());
    grid = find("products");
    CHECK(ex_list_count(grid) == 5);
    CHECK(ex_shop_more(grid) && ex_list_count(grid) == 8);
    CHECK(!ex_shop_more(grid) && ex_list_count(grid) == 8);
}
''')


if __name__ == "__main__":
    unittest.main()
