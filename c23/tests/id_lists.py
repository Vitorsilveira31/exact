"""Compare ID list typing with the upstream Contract compiler.

Run from c23 with python3 -B tests/id_lists.py build/contract [--rust /path/to/exact] [--syntax].
"""

import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

from id_types import IT, ROOT, replace, upstream_examples


# Keep fns.rs's numeric key and the function that widens it at a call boundary.
BASE = 'type Note = { id: Id<Note> }\n' + upstream_examples()[0]
STRING = 'Id<Item>[]'
NUMBER = 'Id<Item,number>[]'
TEXT = 'parseId<Item>("041")'
NUM = 'parseId<Item,number>(41)'
OTHER = 'parseId<Note>("41")'
VALUES = [(STRING, TEXT), (NUMBER, NUM), ('Id<Note>[]', OTHER), ('string[]', '"41"'), ('number[]', '41')]


def source(ty, items, expr=None, *, update=None, extra='', declaration='', key=None, persist=False):
    line = '  state ids' + (': ' + ty if ty else '') + ' = ' + items + (' persist' if persist else '')
    app = replace(BASE, '  state label', line + '\n  state label')
    if declaration:
        app = replace(app, 'component App:', declaration + '\ncomponent App:')
    if extra:
        app = replace(app, '  action run:', extra + '\n  action run:')
    if expr:
        app = replace(app, 'forward(key)', expr)
    if update:
        app = replace(app, 'label = forward(key)', update)
    if key:
        loop = f'column:\n      for x in ids key={key}:\n        text formatId(x)'
        app = replace(app, 'text label', loop)
    return app


def moved_cases():
    # Reuse the actual record declaration shared by the Android module tests.
    path = ROOT / 'modules/android-runtime/tests/notes/modules/clock/module.contract'
    moved = next(line for line in path.read_text().splitlines() if line.startswith('type Moved ='))
    decks = (IT / 'llp1259.rs').read_text().split('const DECKS: &str = r#"', 1)[1]
    app = replace(BASE, 'component App:', decks.split('component App:', 1)[0] + moved + '\ncomponent App:')
    app = replace(app, 'forward(key)', 'formatId(moved.rest.at(0) ?? moved.card)')
    for item, rule in [
        ('', None), ('parseId<Card>("1")', None), ('parseId<Card,number>(1)', None),
        ('parseId<Deck>("2")', 'type-argument'), ('"1"', 'type-argument'),
    ]:
        record = f'Moved(card=parseId<Card>("1"), deck=parseId<Deck>("2"), last=none, rest=[{item}])'
        yield 'Moved.rest ' + item, replace(app, '  state label', f'  state moved: Moved = {record}\n  state label'), rule


def literal_cases(ty, item):
    initial = f'[{item}]'
    shape = f'type Box = {{ items: {ty} }}'
    fn = f'fn printList(items: {ty}) -> string = items.length.toString()'
    for contents, inferred in [
        ('', None), (NUM, NUMBER), (TEXT, STRING), (NUM + ', ' + TEXT, STRING),
        (OTHER, 'Id<Note>[]'), ('"41"', 'string[]'), ('41', 'number[]'),
    ]:
        literal = f'[{contents}]'
        same = inferred in (None, STRING, NUMBER)
        fits = same and (ty == STRING or inferred != STRING)
        suffix = f' {ty} from {literal}'
        yield 'initial' + suffix, source(ty, literal, 'ids.length.toString()'), None if fits else 'type-state-initializer'
        assign = source(ty, initial, update='ids = ' + literal)
        yield 'assign' + suffix, assign, None if fits else 'type-assign'
        call = source(ty, initial, f'printList({literal})', declaration=fn)
        yield 'argument' + suffix, call, None if fits else 'type-argument'
        field = source(ty, initial, f'Box(items={literal}).items.length.toString()', declaration=shape)
        yield 'constructor' + suffix, field, None if fits else 'type-argument'
        compare = source(ty, initial, f'(ids == {literal} ? "yes" : "no")')
        yield 'equality' + suffix, compare, None if same else 'type-operand'
    for other, value in VALUES:
        suffix = f' {ty} with {other}'
        same = other in (STRING, NUMBER)
        fits = same and (ty == STRING or other == NUMBER)
        state = f'  state others: {other} = [{value}]'
        assign = source(ty, initial, update='ids = others', extra=state)
        yield 'state' + suffix, assign, None if fits else 'type-assign'
        call = source(ty, initial, 'printList(others)', declaration=fn, extra=state)
        yield 'function' + suffix, call, None if fits else 'type-argument'
        # Action arguments permit either carrier of the same entity.
        action = state + f'\n  action pick(items: {ty}):\n    label = items.length.toString()'
        invoke = source(ty, initial, update='pick(others)', extra=action)
        yield 'action' + suffix, invoke, None if same else 'type-argument'
        compare = source(ty, initial, '(ids != others ? "yes" : "no")', extra=state)
        yield 'list comparison' + suffix, compare, None if same else 'type-operand'
        result = f'fn copied(items: {ty}) -> {other} = items'
        call = source(ty, initial, 'copied(ids).length.toString()', declaration=result)
        returns = same and (other == STRING or ty == NUMBER)
        yield 'return' + suffix, call, None if returns else 'type-fn-return'
        fallback = source(ty, initial, f'formatId(ids.at(0) ?? {value})')
        yield 'at fallback' + suffix, fallback, None if same else 'type-branches'
        compare = source(ty, initial, f'(ids.at(0) == some({value}) ? "yes" : "no")')
        yield 'optional comparison' + suffix, compare, None if same else 'type-operand'


def methods(ty, item):
    initial = f'[{item}]'
    for expr, rule in [
        ('(ids.isEmpty() ? "yes" : "no")', None),
        ('ids.slice(0,1).length.toString()', None),
        ('ids.concat(ids).length.toString()', None),
        ('ids.map(x => x).length.toString()', None),
        ('ids.map(x => formatId(x)).join(",")', None),
        ('ids.join(",")', 'type-argument'),
        ('sortBy(ids, x => x).length.toString()', 'type-id-op'),
        ('sortBy(ids, x => formatId(x)).length.toString()', None),
    ]:
        yield ty + ' ' + expr, source(ty, initial, expr), rule
    for other, value in VALUES:
        same = other in (STRING, NUMBER)
        # append, prepend and concat join the two element types. A mixed
        # result is string-carried and cannot be written back to numeric IDs.
        for op in [f'append({value})', f'prepend({value})', f'concat([{value}])']:
            call = 'ids.' + op
            count = source(ty, initial, call + '.length.toString()')
            yield ty + ' ' + call, count, None if same else 'type-argument'
            if same:
                update = source(ty, initial, update='ids = ' + call)
                valid = ty == STRING or other == NUMBER
                yield ty + ' assign ' + call, update, None if valid else 'type-assign'
                # A length read alone would not check the resulting carrier.
                use = source(ty, initial, f'forward({call}.at(0) ?? key)')
                numeric = ty == NUMBER and other == NUMBER
                yield ty + ' numeric ' + call, use, None if numeric else 'type-argument'
        state = f'  state others: {other} = [{value}]'
        concat = source(ty, initial, 'ids.concat(others).length.toString()', extra=state)
        yield ty + ' concat ' + other, concat, None if same else 'type-argument'

        # These methods require the exact element type, including its carrier.
        for expr in [
            f'ids.toggle({value}).length.toString()',
            f'(ids.includes({value}) ? "yes" : "no")',
            f'ids.indexOf({value}).toString()',
        ]:
            yield ty + ' ' + expr, source(ty, initial, expr), None if other == ty else 'type-argument'

        predicate = f'x => x == {value}'
        rule = None if same else 'type-id-mismatch' if other == 'Id<Note>[]' else 'type-id-raw'
        for expr in [
            f'ids.filter({predicate}).length.toString()',
            f'ids.map({predicate}).length.toString()',
            f'(ids.some({predicate}) ? "yes" : "no")',
            f'(ids.every({predicate}) ? "yes" : "no")',
            f'formatId(ids.find({predicate}) ?? {item})',
        ]:
            yield ty + ' ' + expr, source(ty, initial, expr), rule
    for method in ['prepend', 'toggle']:
        call = f'ids.{method}({item},8)'
        yield ty + ' ' + call, source(ty, initial, update='ids = ' + call), None


def empty_cases():
    for op in ['[key]', f'[{TEXT}]', f'[key, {TEXT}]', 'ids.append(key)', 'ids.prepend(key,4)',
               'ids.concat([key])', 'true ? [key] : []']:
        yield 'late ' + op, source('', '[]', update='ids = ' + op, key='x'), None
    for op in ['keys', 'keys.map(x => x)', 'keys.filter(x => true)']:
        app = source('', '[]', update='ids = ' + op, extra='  state keys: Id<Item,number>[] = []',
                     key='formatId(x)', persist=True)
        yield 'late ' + op, app, None
    for op in [None, 'ids = []', 'ids = ids.slice(0,1)', 'label = ids.append(key).length.toString()']:
        yield 'no type ' + str(op), source('', '[]', update=op), 'type-cannot-infer'
    for value in [TEXT, OTHER]:
        update = 'ids = [key]\n    ids = [' + value + ']'
        yield 'late mismatch ' + value, source('', '[]', update=update), 'type-assign'
    for op in ['[].concat(ids)', 'ids.concat([])', '[].append(key)', '[].prepend(key,4)', '[].toggle(key)']:
        app = source(NUMBER, '[]', 'forward(' + op + '.at(0) ?? key)')
        yield 'literal ' + op, app, 'type-argument' if 'toggle' in op else None
    for rhs in ['[key]', '[key,key]', 'ids.append(key)', 'ids.toggle(key,2)']:
        app = source('Id<Item,number>[1]', '[]', update='ids = ' + rhs)
        yield 'bounded write ' + rhs, app, 'type-assign' if rhs == '[key,key]' else None


def earlier_reads():
    for expr, rule in [('ids.join(",")', 'type-argument'), ('ids.at(0) ?? "raw"', 'type-branches'),
                       ('formatId(ids.at(0) ?? parseId<Item>("none"))', None)]:
        for write in ['[' + TEXT + ']', '[key]', 'ids.append(key)']:
            app = source('', '[]', update='ids = ' + write, extra='  derive before = ' + expr)
            yield 'early ' + expr + write, app, rule
    yield 'open right', source('', '[]', update='ids = [key].concat(ids)'), None
    for ty, rule in [('', None), (NUMBER, 'type-state-initializer')]:
        yield 'nested empty ' + ty, source(ty, '["x", [].length.toString()]'), rule
    for ty, item in [(NUMBER, NUM), (STRING, TEXT)]:
        for expr in ['true ? [] : []', '[].concat([])']:
            yield 'compound empty ' + ty + expr, source(ty, '[]', update='ids = '+expr), None
        yield 'empty optional ' + ty, source(ty+'?', 'some([])', '(ids ?? []).length.toString()'), None
        yield 'empty assignment ' + ty, source(ty+'?', 'none', update='ids = some([])'), None
        yield 'empty comparison ' + ty, source(ty+'?', 'none', '(ids == some([]) ? "a" : "b")'), None
        projected = '[1,2].map(x => ' + item + ')'
        yield 'numeric map ' + ty, source(ty, '[]', update='ids = '+projected), None
        yield 'flat ' + ty, source(ty, '[]', 'ids.flat().length.toString()'), 'type-argument'


def cases():
    yield from earlier_reads()
    yield from moved_cases()
    yield from empty_cases()
    for items, rule in [
        (NUM + ', ' + TEXT, None), (TEXT + ', ' + NUM, None),
        (TEXT + ', ' + OTHER, 'type-list-item'), (NUM + ', 41', 'type-list-item'),
    ]:
        yield 'inferred ' + items, source('', f'[{items}]', 'ids.length.toString()'), rule
    for ty, item in [(STRING, TEXT), (NUMBER, NUM)]:
        initial = f'[{item}]'
        expr = 'ids.length.toString()'
        for declared, values in [(ty, initial), (ty, '[]'), ('', initial)]:
            yield 'persist ' + declared + values, source(declared, values, expr, persist=True), None
        box = source(ty, initial, f'formatId(box.items.at(0) ?? {item})',
                     declaration=f'type Box = {{ items: {ty} }}',
                     extra=f'  state box: Box = Box(items={initial}) persist')
        yield 'persist field ' + ty, box, None
        yield 'bounded ' + ty, source(ty.replace('[]', '[8]'), initial, expr), None
        too_many = source(ty.replace('[]', '[1]'), f'[{item}, {item}]', expr)
        yield 'over capacity ' + ty, too_many, 'type-state-initializer'
        optional = source(ty + '?', 'none', f'(ids ?? {initial}).length.toString()')
        yield 'optional ' + ty, optional, None
        for key, rule in [('x', None), ('formatId(x)', None), ('x.toString()', 'type-argument')]:
            yield ty + ' loop key ' + key, source(ty, initial, key=key), rule
        yield from literal_cases(ty, item)
        yield from methods(ty, item)


def check(compiler, rust, work, syntax):
    (work / 'app.json').write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')
    cc = shlex.split(os.getenv('HOSTCC', 'clang')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
    compile_model = [*cc, '-I', work, '-fsyntax-only', ROOT / 'c23/exact.c']
    failures = []
    seen = set()
    accepted = compiled = 0
    for name, app, rule in cases():
        if app in seen:
            raise AssertionError('Duplicate list test ' + name)
        seen.add(app)
        (work / 'app.contract').write_text(app)
        if rust:
            result = subprocess.run([rust, 'check', 'app.contract'], cwd=work, text=True, capture_output=True)
            log = result.stdout + result.stderr
            if result.returncode != int(bool(rule)) or (rule and f'[{rule}]' not in log):
                raise AssertionError(f'Rust changed for {name} (expected {rule or "pass"})\n{log}')
        if not rule:
            accepted += 1
        failed = {}
        headers = set()
        for target in ['web', 'linux', 'android']:
            result = subprocess.run([compiler, '--target', target, 'app.contract'],
                                    cwd=work, text=True, capture_output=True)
            if result.returncode == 0 and result.stdout:
                if not rule:
                    # Compile every distinct projection of this positive case.
                    if syntax and result.stdout not in headers:
                        headers.add(result.stdout)
                        (work / 'app.h').write_text(result.stdout)
                        built = subprocess.run(compile_model, text=True, capture_output=True)
                        if built.returncode:
                            failures.append(f'{name}: {target} generated invalid C\n{built.stderr}')
                        else:
                            compiled += 1
                    continue
                reason = 'accepted'
            elif result.returncode == 1 and 'app.contract:' in result.stderr:
                reason = result.stderr.strip().splitlines()[0]
                # Unsupported syntax is not evidence for a type refusal.
                detail = reason.split(':', 2)[-1].strip()
                if rule and detail.startswith(('type-', 'type mismatch', 'cannot pass Id<')):
                    continue
            else:
                raise AssertionError(f'Unexpected {target} exit for {name}: {result.returncode}\n{result.stderr}')
            failed.setdefault(reason, []).append(target)
        for reason, targets in failed.items():
            failures.append(f'{name}: {",".join(targets)} {reason} (Rust {rule or "accepted"})')
    count = f', {compiled} generated models syntax checked' if syntax else ''
    print(f'ID list checks on Web, Linux and Android: {accepted} positive and {len(seen)-accepted} negative cases{count}')
    if failures:
        raise SystemExit('\n'.join(failures) + f'\n{len(failures)} mismatches')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    parser.add_argument('--syntax', action='store_true', help='compile each distinct generated model with HOSTCC')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        check(args.compiler.resolve(), args.rust and args.rust.resolve(), Path(tmp), args.syntax)
