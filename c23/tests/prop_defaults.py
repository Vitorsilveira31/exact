"""Run using python3 tests/prop_defaults.py build/contract from c23/."""

import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest


compiler = Path(sys.argv.pop(1)).resolve()
root = Path(__file__).resolve().parents[1]
fixture = root / "tests/prop-defaults.contract"


class Defaults(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.folder = Path(directory.name)

    def test_interactions(self):
        cc = shlex.split(os.getenv("HOSTCC", "cc"))
        flags = shlex.split(os.getenv("CFLAGS", "-std=c23 -Wall -Wextra"))
        for mode in ([], ["--web"]):
            with self.subTest(mode=mode):
                header = subprocess.check_output([compiler, *mode, fixture])
                (self.folder / "app.h").write_bytes(header)
                app = self.folder / "check"
                subprocess.run([*cc, *flags, "-DEX_TEST", "-I", self.folder, "exact.c",
                                "headless.c", "-o", app, "-lm"], cwd=root, check=True)
                subprocess.run([app], check=True)

    def test_refusals(self):
        path = self.folder / "app.contract"
        for call, prop, reason in [
            ('Item()', 'enabled: bool = true', "'label'"),
            ('Item(label="a", label="b")', 'enabled: bool = true', "duplicate argument"),
            ('Item(label="a")', 'label: string = "b"', "duplicate name 'label'"),
            ('Item(label="a", enabled=0)', 'enabled: bool = true', "type mismatch"),
            ('Item(label="a", enabled=false)', 'enabled: bool = 0', "type mismatch"),
            ('text "unused"', 'enabled: bool = 0', "type mismatch"),
            ('Item(label="a")', 'enabled: bool = label == "a"', "unknown name 'label'"),
            ('Item(label="a")', 'enabled: bool = local == "outer"', "unknown name 'local'"),
            ('Item(label="a")', 'pick: action = missing', "expected 'noop'"),
        ]:
            for declaration in (
                f'Item(label: string, {prop}):',
                f'Item:\n  props:\n    label: string\n    {prop}',
            ):
                with self.subTest(call=call, declaration=declaration):
                    path.write_text(f'''component App:
  state local = "outer"
  view:
    column:
      text local
      {call}

component {declaration}
  view:
    text label
''')
                    result = subprocess.run([compiler, path], text=True, capture_output=True)
                    self.assertEqual(result.returncode, 1, result.stderr)
                    self.assertIn(reason, result.stderr)


if __name__ == "__main__":
    unittest.main()
