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
        manifest = self.root / "app.json"
        for flags in ((), ("--web",), ("--target", "linux"), ("--target", "android")):
            with self.subTest(flags=flags):
                manifest.write_text('{"packages":["local/other"]}')
                self.generate(text, *flags, refusal="local/reporter")
                manifest.write_text('{"packages":["local/reporter"]}')
                self.assertIn(b"#define EX_SENTRY 1", self.generate(text, *flags))
        manifest.unlink()
        self.generate(text, refusal="local/reporter")
        hello = (c23.parent / "apps/hello/app.contract").read_text()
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


if __name__ == "__main__":
    unittest.main()
