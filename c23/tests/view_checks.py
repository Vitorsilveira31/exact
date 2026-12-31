"""Pair invalid upstream Contracts with nearby valid expressions and views."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from nested_targets import accepts
from rejections import fixtures


def cases():
    # Exercise the same component through both mounted and unmounted uses.
    for code, source in fixtures():
        if code == 'type-cannot-infer' and 'state x = none' in source:
            yield source, code
            yield source.replace('state x =', 'state x: string? ='), ''
        if code == 'type-class-limit':
            yield source, code
            yield source.replace('on ? A : ', '', 1), ''
        if code == 'syntax-method-shadowed':
            yield source, code
            yield source.replace('fn trim(', 'fn clean('), ''
        if code == 'type-unknown-prop' and 'Empty(extra=true)' in source:
            yield source, code
            yield source.replace('extra=true', ''), ''
            helper, caller = source.split('component App:')
            yield 'component App:' + caller + helper.replace('Empty:', 'Empty(extra: bool):'), ''
        if code == 'syntax-legacy-boolean-op' and 'not true' in source:
            yield source, code
            yield source.replace('not true', '!true'), ''
        if code == 'syntax-legacy-else-if':
            yield source.replace('else if', 'elif'), 'lower-root-region'
            before, condition = source.split('  view:\n')
            wrapped = before + '  view:\n    column:\n' + ''.join('  ' + line for line in condition.splitlines(True))
            yield wrapped, code
            yield wrapped.replace('else if', 'elif'), ''
        if code == 'syntax-slot-name-taken':
            yield source, code
            yield source.replace('tone = "dark"', 'mode = "dark"'), ''
            nested = source.replace('tone = "light"', 'mode = "light"').replace(
                '      text "Item"', '      Group():\n        text "Item"')
            yield nested, ''
            yield nested.replace('      Group():', '      Other():') + (
                'component Other:\n  slot:\n    tone = "dark"\n  view:\n    children\n'), code
        if 'text missing' in source and 'if false:' in source:
            yield source, 'unknown name'
            yield source.replace('text missing', 'text "hidden"'), ''
        if code == 'syntax-missing-provide' and 'Label()' in source:
            yield source, 'missing provider'
            yield source.replace('  view\n', '  provide\n    theme = "day"\n  view\n', 1), ''
        if code == 'lower-unknown-tag' and 'widget "a"' in source:
            yield source, 'unsupported tag'
            yield source.replace('widget "a"', 'text "a"'), ''
        if code == 'lower-button-context' and 'Item()' in source:
            yield source, {'linux': 'automatic menus', 'default': code}
            yield source.replace('view:\n          Item()', 'view role="group":\n          Item()'), {'linux': 'automatic menus'}
        if code == 'lower-option-value' and 'Listening' in source:
            yield source, code
            yield source.replace('option:', 'option value="audio":'), ''
        if code == 'lower-a11y-merge-conflict':
            yield source, code
            yield source.replace(', aria-label="Custom"', ''), ''

    for node, diagnostic in (
        ('scroll:\n      text "one"', 'lower-scroll-unbounded'),
        ('scroll height=90:\n      text "one"', ''),
        ('column height=120:\n      scroll:\n        text "one"', ''),
        ('column:\n      scroll max-height=150:\n        text "one"', ''),
        ('scroll overflow-x="scroll" overflow-y="hidden" scroll-start="end":\n      view width=800 height=50',
         {'linux': 'ScrollStart'}),
        ('table:\n      tr:\n        td:\n          text "one"', ''),
        ('table:\n      tr:\n        view', 'lower-table-content'),
        ('dl:\n      dt:\n        text "Name"\n      dd:\n        text "Ada"', ''),
        ('dl:\n      row:\n        text "Ada"', 'lower-dl-content'),
        ('box role="unrecognized BuTtOn"', 'lower-control-unnamed'),
        ('box role="unrecognized BuTtOn" aria-label="Save"', ''),
        ('box role="button":\n      text "Save"', ''),
        ('box role="unrecognized bogus"', 'lower-unknown-role'),
        ('button:\n      :active:\n        scale=0.75\n      text "one"', {'linux': 'PressScale'}),
        ('button:\n      :active:\n        scale=-1\n      text "one"', 'lower-attr-value'),
        ('button:\n      :active:\n        opacity=0.5\n      text "one"', {'linux': 'PressOpacityTo'}),
        ('button:\n      :active:\n        rotate="10deg"\n      text "one"', 'lower-state-row'),
    ):
        yield 'component App:\n  view:\n    ' + node + '\n', diagnostic


def test(compiler, rust, app):
    app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.view","name":"Views"}}')
    count = 0
    for source, expected in cases():
        app.write_text(source)
        for host in ('web', 'linux', 'android'):
            diagnostic = expected.get(host, expected.get('default', '')) if isinstance(expected, dict) else expected
            if rust:
                ok = accepts([rust, 'check', host], app, rust=True)
                assert ok == (not diagnostic), (host, source, diagnostic, 'Rust', ok)
            result = subprocess.run([compiler, '--check', host, app], capture_output=True)
            assert not result.stdout and result.returncode == int(bool(diagnostic)), (host, source, result.stderr)
            assert diagnostic.encode() in result.stderr, (host, source, result.stderr)
            if not diagnostic:
                assert accepts([compiler, '--target', host], app), (host, source)
            count += 1
    print(f'{count} component and view checks passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as temp:
        test(args.compiler, args.rust, Path(temp) / 'app.contract')
