"""Compare Android host restrictions, keeping the C23 extension path usable."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory


apps = Path(__file__).resolve().parents[2] / 'apps'
manifest = {'app': {'id': 'dev.exact.check', 'name': 'Check'}}


def media(attrs, kind='audio'):
    return f"""component Player:
  state active = false
  state at = 0
  action toggle:
    active = !active
  action moved(t: number):
    at = t
  action failed(message: string):
    active = false
  action show(value: bool):
    active = value
  view:
    {kind} "https://example.org/media" {attrs}
"""


def picker(attrs='', *, label=False, nested=False):
    prefix = '    '
    source = """component Setting:
  state frequency = "weekly"
  view:
"""
    if label:
        source += '    label:\n      text "Frequency"\n'
        prefix += '  '
        if nested:
            source += '      row:\n'
            prefix += '  '
    return source + f"""{prefix}select bind=frequency {attrs}:
{prefix}  option "Daily" value="daily"
{prefix}  option "Weekly" value="weekly"
"""


def logo(expr):
    return f"""component Logo:
  state active = false
  state name = "assets/unused.svg"
  state source: string? = none
  view:
    image {expr} alt="" width=48 height=48
"""


def test(work, compiler, rust):
    app = work / 'app.contract'
    (work / 'assets').mkdir()
    for name in ['hero.svg', 'logo.SVG']:
        shutil.copyfile(apps / 'web-fixture/assets/hero.svg', work / 'assets' / name)
    shutil.copyfile(apps / 'apple-images/assets/sample.png', work / 'assets/logo.png')
    cases = refusals = 0

    def check(source, diagnostic='', *, meta=manifest, imported=False):
        nonlocal cases, refusals
        if imported:
            (work / 'logo.contract').write_text(source)
            source = 'use Logo from "./logo.contract"\ncomponent Reader:\n  view:\n    Logo()\n'
        app.write_text(source)
        app.with_suffix('.json').write_text(json.dumps(meta))
        expected = int(bool(diagnostic))
        if rust:
            ref = subprocess.run([rust, 'check', 'android', app], capture_output=True)
            assert ref.returncode == expected, (source, ref.stdout, ref.stderr)
        checked = subprocess.run([compiler, '--check', 'android', app], capture_output=True)
        assert checked.returncode == expected and not checked.stdout, (source, checked.stderr)
        if diagnostic:
            assert diagnostic.encode() in checked.stderr, (source, checked.stderr)
            if imported:
                assert b'logo.contract:' in checked.stderr, checked.stderr
        normal = subprocess.run([compiler, '--target', 'android', app], capture_output=True)
        assert not normal.returncode and b'#define ' in normal.stdout, (source, normal.stderr)
        cases += 1
        refusals += expected

    # engine/core-plan/src/native_tables/media.rs and android/hybrid/tests/audio.rs.
    for attr in ['', 'controls=false', 'paused=active muted=active', 'play=toggle pause=toggle',
                 'autoplay=true loop=true playbackRate=1.5 volume=0.5',
                 'timeupdate=moved durationchange=moved ended=toggle error=failed',
                 'aria-label="Track" id="track" testId="song"', 'width=120 background-color="red"']:
        check(media(attr))
    for attr in ['controls=true', 'controls=active', 'currentTime=at', 'preload="metadata"',
                 'aria-hidden=true', 'aria-describedby="title"', 'title="Title"', 'disabled=false']:
        check(media(attr), 'node.Audio')
    check(media('controls=true currentTime=at', 'video'))
    for kind in ['audio', 'video']:
        for attr in ['fullscreenchange=show', 'loadedmetadata=toggle', 'ratechange=toggle']:
            check(media(attr, kind), 'handlers.event.' + attr.split('=')[0])

    # A wrapping label differs from a picker's own accessible name.
    for attrs in ['aria-label="Frequency"', 'aria-label=frequency', 'aria-labelledby="name"', 'aria-hidden=true']:
        check(picker(attrs))
    for attrs in ['', 'aria-label=""', 'aria-label="  "', 'aria-labelledby=""']:
        check(picker(attrs), 'lower-control-unnamed')
    check(picker(label=True), 'labeled `select`')
    check(picker(label=True, nested=True), 'labeled `select`')
    check(picker('aria-label="Frequency"', label=True), 'labeled `select`')
    for tag in ['text', 'search', 'checkbox', 'range', 'radio', 'file', 'date', 'time', 'datetime-local']:
        check(f'component Field:\n  view:\n    label:\n      text "Field"\n      input type="{tag}"\n',
              '' if tag in ('text', 'search', 'checkbox', 'range') else f'labeled `{tag}`')

    # contract/cli/tests/preflight/regressions.rs checks only possible
    # image values. A condition, an unreferenced component or a URL can
    # also contain an SVG path, without naming a bundled SVG image.
    for expr in ['"assets/hero.svg"', '"assets/logo.SVG"',
                 '(active ? "./assets/one.SVG" : "assets/two.svg")',
                 '(active ? "assets/logo.png" : (active ? "assets/hero.svg" : "/other.svg"))',
                 '(match source { case some(value) => value, case none => "assets/hero.svg" })']:
        check(logo(expr), 'android-svg-image', imported=True)
    check(logo('"assets/hero.svg"'), 'android-svg-image')
    for expr in ['"assets/logo.png"', '"/image.svg"', 'name', '"https://example.org/image.svg"',
                 '(active ? "/second.svg" : "/first.svg")',
                 '(name == "assets/hero.svg" ? "assets/logo.png" : "https://example.org/logo.svg")']:
        check(logo(expr), imported=True)
    check('''component Logo:
  view:
    svg width=16 height=16 viewBox="0 0 16 16":
      path d="M0 0 L8 8" stroke="#112233"
component Unused:
  view:
    image "assets/hero.svg"
''', imported=True)

    plain = 'component App:\n  view:\n    text "Hello"\n'
    check(plain, meta={**manifest, 'surfaces': {}})
    for surfaces in [{'meter': 'meter_view::Meter'}, [], None, 'surface']:
        check(plain, '/surfaces', meta={**manifest, 'surfaces': surfaces})
    print(f'Android checks passed {cases} cases ({cases-refusals} accepted, {refusals} refused)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, help='also run the Exact 3 Rust CLI')
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(Path(tmp), args.compiler.resolve(), args.rust.resolve() if args.rust else None)
