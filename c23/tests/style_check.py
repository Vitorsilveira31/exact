"""Compare style and literal gesture diagnostics with the upstream compiler."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from rejections import fixtures


def cases(host):
    yield '''style Calm:
  opacity = 0.5
  when env.reducedMotion:
    opacity = 1
component App:
  view:
    text "Title" style=[Calm]
''', None
    for code, source in fixtures():
        if code == 'lower-gesture-handler':
            yield source, code
            yield source.replace('swipe(right, knee=64)', 'tap(taps=2)'), code
            yield source.replace('right', 'up'), 'lower-gesture-spec'
            if host != 'web':
                yield source.replace('right', 'both'), None
                yield source.replace('right', 'negative').replace('64', '25%'), None
            if host == 'android':
                yield source.replace('swipe(right, knee=64)', 'swipe(left); swipe(right)'), None
        if code == 'lower-gesture-spec':
            yield source, code
            for args in ('translate, -2, -2, 4', 'height, -20, 3', '0, inf', '0, 5, resistance=2'):
                yield source.replace('translate, 300, 100', args), code
            for spec in ('height-drag(detents=35 20)', 'pan(x); tap; sequence(0, 2)',
                         'tap; pan; exclusive(0, 1); simultaneous(1, 0)',
                         'tap; pan; sequence(0, 1); require-failure(0, 1)',
                         'tap(taps=3); pan(x); sequence(0,1,gap=0)'):
                yield source.replace('detents(translate, 300, 100)', spec), code
            if host != 'web':
                yield source.replace('translate, 300, 100', '0, 20, resistance=0.3, scroll=handoff'), None
            if host == 'android':
                yield source.replace('detents(translate, 300, 100)', 'long-press; pan; sequence(0, 1)'), None
        # On native hosts these sources stop earlier at an unsupported
        # viewport member or intersection handler.
        if code in {'lower-scheme-color', 'lower-intersect-margin'} and host == 'web':
            yield source, code
            if code == 'lower-intersect-margin':
                yield source.replace('two px', '8px 1% -2.5px 3px'), None
                yield source.replace('two px', '0px 1px 2px 3px 4px'), code
        if code == 'forma-motion-name':
            yield source.replace('150ms', 'ease-in-out'), code
        if code == 'lower-style-prop':
            yield source.replace('on ? Empty : Material', 'on ? Material : Empty'), code
        if code in {'lower-css-user-select', 'lower-font-family-generic', 'lower-font-family-list',
                    'lower-hatch-value', 'lower-hatch-word', 'lower-platform-color-literal',
                    'forma-kind', 'forma-unknown-token', 'forma-motion-name',
                    'lower-style-prop'} or 'transform-origin=' in source:
            yield source, code

    rows = [
        ('user-select=(b ? "auto" : "contain")', 'lower-css-user-select'),
        ('font-family=(b ? "serif" : "EMOJI, sans-serif")', 'lower-font-family-generic'),
        ('font-family="Inter,, serif"', 'lower-font-family-list'),
        ('font-family="Inter 12"', 'lower-font-family-list'),
        ('font-family="Inter, inherit"', 'lower-font-family-wide'),
        ('hatch="route-2"', 'lower-hatch-word'),
        ('hatch=`avatar`', 'lower-hatch-value'),
        ('transform-origin="top 12px"', 'lower-attr-value'),
        ('transform-origin="center center 3px"', 'lower-attr-value'),
        ('color=(b ? "#123" : "var(--missing, #123)")', 'forma-unknown-token'),
        ('background-color="radius.sm"', 'forma-kind'),
        ('color=`-exact-platform-color(ios systemBlueColor, #aaa)`', 'lower-platform-color-literal'),
        ('font-family="\'Family, Name\', \'math\', monospace"', None),
        ('font-family="Inter, serif"', None),
        ('color=(b ? "#fff" : "#123") opacity=0.5', None),
    ]
    if host == 'web':
        rows += [('transform-origin="top left"', None), ('transform-origin="20px bottom 0px"', None),
                 ('user-select="none"', None),
                 ('color="-exact-platform-color(ios systemBlueColor, #aaa)"', None)]
    for row, code in rows:
        yield f'component App:\n  state b = true\n  view:\n    text "x" {row}\n', code


def test(compiler, rust, app):
    app.with_suffix('.json').write_text('{"app":{"name":"Styles","id":"dev.exact.styles"}}')
    for host in ('web', 'linux', 'android'):
        for source, code in cases(host):
            app.write_text(source)
            if rust:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(bool(code)), (host, source, ref)
                if code:
                    assert code.encode() in ref.stdout + ref.stderr, (host, source, ref)
            for mode in ('--check', '--target'):
                result = subprocess.run([compiler, mode, host, app],
                                        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
                assert result.returncode == int(bool(code)), (source, result)
                if code:
                    assert code.encode() in result.stderr, (source, result)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler, args.rust, Path(tmp) / 'app.contract')
