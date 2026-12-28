"""A changed import must affect exactly the file that declares it."""

from pathlib import Path
import codecs
import os
import shlex
import subprocess
import sys
import tempfile
import unittest

compiler = Path(sys.argv.pop(1)).resolve()
c23 = Path(__file__).resolve().parents[1]


class Imports(unittest.TestCase):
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

    def test_named_callback_argument(self):
        source = (c23.parent / "web/tests/routes/widgets.contract").read_text()
        named = self.generate(source, "--web")
        anonymous = self.generate(source.replace("pick: action(value: string)", "pick: action(string)"), "--web")
        self.assertEqual(named, anonymous)
        self.assertIn(b'aria-colindex', named)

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

    def test_examples(self):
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
                if app == "form-check":
                    edited = edited.replace("reference-page", "manual-pane")
                self.assertTrue(expected == self.generate("\ufeff// Header\n\n" + edited, "--web"))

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

    def test_web_uses_shared_deck(self):
        root = c23.parent / "apps/caltrain"
        for child in root.iterdir():
            if child.name not in ("app.contract", "deck.android.contract"):
                self.entry.with_name(child.name).symlink_to(child)
        text = (root / "app.contract").read_text()
        self.generate(text, "--web")
        self.generate(text, "--target", "ios")
        self.generate(text, "--target", "macos")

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


if __name__ == "__main__":
    unittest.main()
