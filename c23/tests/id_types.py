"""Check nominal IDs and route parameters on every model target.

Run with --rust /path/to/exact to recheck the upstream type judgments.
"""

import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
IT = ROOT / 'contract/cli/tests/it'
NOTES = ROOT / 'apps/notes'


def replace(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f'Expected one occurrence of {old!r} in the upstream example')
    return source.replace(old, new)


def upstream_examples():
    # Read the original snippets, including each fixture's syntax variant.
    functions = (IT / 'fns.rs').read_text().split('fn forwarded_ids_still_convert_at_the_parameter_boundary()', 1)[1]
    forwarded = functions.split('let source = r#"', 1)[1].split('"#;', 1)[0]
    compose = (IT / 'compose.rs').read_text().split('fn nested_mixed_carrier_id_ternary_preserves_exact_coercion()', 1)[1]
    mixed = compose.split('let source = "\\\n', 1)[1].split('\n";', 1)[0].replace('\\"', '"')
    return forwarded, mixed


def select_cases():
    # LLP 1259 checks the same entity across a select's value, options and
    # handler. Keep the complete upstream example as well as its scalar part.
    decks = (IT / 'llp1259.rs').read_text().split('const DECKS: &str = r#"', 1)[1].split('"#;', 1)[0]
    yield 'DECKS original', decks, None
    scalar = decks[:decks.index('  state decks:')]
    scalar += decks[decks.index('  action choose'):decks.index('      for d in decks')]
    yield 'select plain strings', scalar.replace('parseId<Deck>(', '(').replace('Id<Deck>', 'string'), None
    bound = 'value=deck change=choose'
    for binding in [bound, 'bind=deck']:
        choice = replace(scalar, bound, binding)
        yield 'select ' + binding, choice, None
        for option, rule in [
            (' value=parseId<Deck,number>(2)', None),
            (' value=parseId<Card>("b")', 'type-id-mismatch'),
            (' value="b"', 'type-id-raw'),
            ('', 'type-id-raw'),
        ]:
            source = replace(choice, ' value=parseId<Deck>("b")', option)
            yield 'select ' + binding + ' option' + option, source, rule
    for old, new in [
        (bound, 'value=deck input=choose'),
        ('value=deck', 'value=parseId<Deck,number>(2)'),
        ('choose(value: Id<Deck>)', 'choose(value)'),
    ]:
        yield 'select ' + new, replace(scalar, old, new), None
        yield 'DECKS ' + new, replace(decks, old, new), None
    handler = 'choose(value: Id<Deck>):\n    deck = value'
    event = 'choose(value: Id<Deck>, event: InputEvent):\n    deck = parseId<Deck>(event.value)'
    yield 'select with input event', replace(scalar, handler, event), None
    yield 'DECKS with input event', replace(decks, handler, event), None
    yield 'DECKS numeric option', replace(decks, 'parseId<Deck>("b")', 'parseId<Deck,number>(2)'), None
    yield 'DECKS bind', replace(decks, bound, 'bind=deck'), None
    for binding in [bound, 'bind=deck']:
        choice = replace(decks, bound, binding)
        for old, new in [
            ('option d.name value=d.id', 'option d.name value=parseId<Card>("x")'),
            ('parseId<Deck>("m")', 'parseId<Card>("x")'),
            ('state spare: Id<Deck>?', 'state spare: Id<Card>?'),
        ]:
            yield 'DECKS ' + binding + ' ' + old, replace(choice, old, new), 'type-id-mismatch'
    # Isolate the payload from assignments in the handler body.
    for params in ['(value: Id<Card>)', '(value: string)', '(value: Id<Deck,number>)', '']:
        source = replace(scalar, handler, f'choose{params}:\n    deck = parseId<Deck>("x")')
        yield 'select handler choose' + params, source, 'type-handler-payload'
    plain = replace(scalar, 'value=deck', 'value=formatId(deck)')
    yield 'string select with ID handler', plain, 'type-handler-payload'
    plain = replace(plain, handler, 'choose(value: string):\n    deck = parseId<Deck>("x")')
    yield 'string select with ID option', plain, 'type-id-raw'

    # A child may provide the select while the parent supplies its options.
    picker = (IT / 'llp1259.rs').read_text().split('fn a_select_checks_ids_across_components()', 1)[1]
    source = picker.split('let source = r#"', 1)[1].split('"#;', 1)[0]
    yield 'Picker original', source, None
    wrong = replace(source, '    id: Id<Deck>\n', '    id: Id<Card>\n')
    wrong = replace(wrong, 'Choice(id=parseId<Deck>', 'Choice(id=parseId<Card>')
    yield 'Picker wrong entity in slot', wrong, 'type-id-mismatch'
    wrong = replace(source, 'value: Id<Deck>\n', 'value: string\n')
    wrong = replace(wrong, 'edit: action(Id<Deck>)', 'edit: action(string)')
    wrong = replace(wrong, 'select value=value', 'select value=parseId<Deck>(value)')
    wrong = replace(wrong, 'state deck = parseId<Deck>("a")', 'state deck = "a"')
    yield 'Picker string setter for ID', wrong, 'type-handler-payload'
    yield from late_select_cases()


def late_select_cases():
    # As in LLP 1259, the call that types init's parameter comes *after*
    # the select. The original example infers a shelf, the second an ID.
    suite = (IT / 'llp1259.rs').read_text().split('const LATE: &str = r#"', 1)[1]
    late, suite = suite.split('"#;', 1)
    value = suite.split('let value = r#"', 1)[1].split('"#;', 1)[0]
    bound = replace(late, 'value=d.id change=choose', 'bind=deck')
    bound = replace(bound, '  action choose(value):\n    deck = value\n', '')
    plain = bound.replace('parseId<Deck>("a")', '"a"').replace('Id<Deck>', 'string')
    yield 'late plain string binding', plain, None
    for name, source in [('shelf', late), ('binding', bound), ('ID', value)]:
        yield 'late ' + name, source, None
        wrong = replace(source, '"A" value=parseId<Deck>', '"A" value=parseId<Card>')
        yield 'late ' + name + ' wrong option entity', wrong, 'type-id-mismatch'
        if name == 'binding':
            continue
        for ty in ['string', 'Id<Card>']:
            typed = replace(source, 'choose(value)', f'choose(value: {ty})')
            typed = replace(typed, 'deck = value', 'deck = parseId<Deck>("b")')
            yield 'late ' + name + ' handler ' + ty, typed, 'type-handler-payload'

    # The first select's payload in turn fixes the second select's value.
    chain = replace(value, 'state picked = none', 'state picked = none\n  state next = none')
    chain = replace(chain, 'deck = value', 'next = some(value)')
    second = suite.split('let chain = value', 1)[1].split('r#"', 1)[1].split('"#', 1)[0]
    chain = replace(chain, '      button', second)
    for ty, rule in [('Id<Deck>', None), ('string', 'type-handler-payload')]:
        handler = f'  action last(value: {ty}):\n    picked = none\n  view:'
        yield 'late chain handler ' + ty, replace(chain, '  view:', handler), rule


def annotated_select(source):
    """Spell out the types inferred from the handler calls in LLP 1259."""
    param, ty = ('shelf', 'Shelf') if 'action init(shelf)' in source else ('id', 'Id<Deck>')
    source = replace(source, f'action init({param})', f'action init({param}: {ty})')
    source = replace(source, 'state picked = none', f'state picked: {ty}? = none')
    source = source.replace('action choose(value)', 'action choose(value: Id<Deck>)')
    return source.replace('state next = none', 'state next: Id<Deck>? = none')


def route_cases():
    # Use the original app(rows, prop, view) template in route_params.rs.
    source = (IT / 'route_params.rs').read_text().split('fn app(rows:', 1)[1]
    template = json.loads(source.split('format!(', 1)[1].split('\n    )', 1)[0].strip())

    def app(row, prop, view='text("item")'):
        return template.format(rows='  item ' + row + ' Item', prop=prop, view=view)

    # String IDs receive the original URL text. Numeric IDs require either
    # signed or unsigned integer parameters. ID props are never optional.
    kinds = ['', ': string', ': uint', ': int', ': bool', ': Sort']
    integers = [': uint', ': int']
    fits = {'string': kinds, 'Id<Note>': kinds, 'number': integers,
            'Id<Note, number>': integers, 'bool': [': bool'], 'Sort': [],
            'enum<"New","Old">': [], 'string?': [], 'number?': [], 'string[]': [], 'Note': []}
    for kind in kinds:
        for row in [f'"/item/:id{kind}"', f'"/item" ?id{kind}']:
            for prop, accepted in fits.items():
                rule = None if kind in accepted else 'route-param-type'
                yield f'route {row} to {prop}', app(row, 'id: ' + prop), rule
    for row, prop in [('"/item/:id: uint"', 'id: Id<Note>?'), ('"/item/:id: bool"', 'id: Id<Note, number>?')]:
        yield 'route optional ' + prop, app(row, prop), 'route-param-type'
    yield 'route empty bool default', app('"/item" ?id: bool = ""', 'id: Id<Note>'), None
    yield 'route IDs with leading zeroes', app(
        '"/item/:id" ?related: string = "007"', 'id: Id<Note>, related: Id<Note>',
        'text(`${formatId(id)}/${formatId(related)}`, testId="ids")'), None
    for row, prop in [
        ('"/item/:id"', 'id'), ('"/item" ?id: string = "007"', 'id'),
        ('"/item"', 'url'), ('"/item"', 'visitId'),
    ]:
        view = f'text({prop} == parseId<Note>("007") ? "found" : formatId({prop}))'
        yield f'route compare {prop} from {row}', app(row, prop + ': Id<Note>', view), None
    for prop in ['id: Id<Note>', 'id: Id<Note, number>']:
        for view in ['text(formatId(id))', 'text(id)', 'text("item", testId=id)']:
            rule = None if 'formatId' in view else 'lower-attr-type'
            yield f'route display {prop} in {view}', app('"/item/:id: uint"', prop, view), rule
    for query in ['string = "first"', 'uint = 3', 'int = -3', 'uint']:
        prop = 'id: Id<Note>' if query.startswith('string') else 'id: Id<Note, number>'
        view = 'link("Open", href=path("other", id))'
        yield 'route link ' + query, app('"/item" ?id: ' + query, prop, view), None
    for kind in ['string', 'uint', 'int', 'bool', 'Sort']:
        for query in [False, True]:
            dest = f'"/item" ?id: {kind}' if query else f'"/item/:id: {kind}"'
            for value, fits in [
                ('parseId<Note>("007")', ['string']),
                ('parseId<Note,number>(7)', ['string','uint','int']),
                ('false', ['bool']),
                ('"New"', ['string','Sort']),
            ]:
                call = f'path("item", {"id=" if query else ""}{value})'
                source = app(dest, 'id: Id<Note>', f'text({call})')
                yield f'{dest} with {call}', source, None if kind in fits else 'type-argument'
    for kind in ['uint = "zz"', 'uint = -3', 'uint = 1.5', 'bool = maybe', 'Sort = Nope',
                 'int = "-0"', 'uint = "01"', 'int = "9007199254740992"']:
        yield 'bad default ' + kind, app('"/item" ?id: ' + kind, 'id: Id<Note>'), 'route-param-type'
    yield 'bad empty default', app('"/item" ?id: uint = ""', 'id: Id<Note,number>'), 'route-param-type'


def persisted_cases(base):
    for declaration in [
        'key: Id<Item, number> = parseId<Item, number>(41)',
        'key = parseId<Item, number>(41)',
    ]:
        source = replace(base, 'key: Id<Item, number> = parseId<Item, number>(41)', declaration + ' persist')
        yield 'persist ' + declaration, source, None
    for declaration, rule in [
        ('selected: Id<Item> = parseId<Item>("041")', None),
        ('selected = parseId<Item>("041")', None),
        ('selected: Id<Item> = parseId<Item,number>(41)', None),
        ('selected: Id<Item>? = none', None),
        ('selected: Id<Item,number>? = some(parseId<Item,number>(41))', None),
        ('selected: Item = Item(id=parseId<Item,number>(41))', None),
        ('selected: Item[] = [Item(id=parseId<Item,number>(41))]', None),
        ('selected: Id<Item> = "41"', 'type-state-initializer'),
        ('selected: Id<Item,number> = "41"', 'type-state-initializer'),
        ('selected: Id<Item,number> = parseId<Item>("41")', 'type-state-initializer'),
        ('selected: Id<Item,number> = parseId<Note,number>(41)', 'type-state-initializer'),
        ('selected: Id<Item>? = some(parseId<Note>("41"))', 'type-state-initializer'),
        ('selected: Item = Item(id=41)', 'type-argument'),
        ('selected: Item[] = [Item(id=parseId<Note>("41"))]', 'type-argument'),
        ('selected: Item[] = [Item(id=parseId<Item>("41"))]', 'type-argument'),
    ]:
        source = replace(base, '  state label', '  state ' + declaration + ' persist\n  state label')
        yield 'persist ' + declaration, source, rule
    nested = replace(base, 'id: Id<Item, number> }',
                     'id: Id<Item, number>, value: Id<Item,number>? }\ntype Shelf = { item: Item }')
    nested = replace(nested, '  state label', '''  state optional: Id<Item,number>? = some(parseId<Item,number>(42)) persist
  state selected: Item = Item(id=parseId<Item,number>(43), value=none) persist
  state nested: Shelf = Shelf(item=Item(id=parseId<Item,number>(44), value=some(parseId<Item,number>(45)))) persist
  state items: Item[] = [Item(id=parseId<Item,number>(46), value=some(parseId<Item,number>(47)))] persist
  state label''')
    nested = replace(nested, '    text label', '''    column:
      text formatId(optional ?? key)
      text formatId(selected.id)
      text formatId(nested.item.id)
      for d in items key=d.id:
        text formatId(d.id)''')
    yield 'nested persistent IDs', nested, None


def cases():
    yield 'Id record and parseId function', '''type Id = { label: string }
fn parseId(item: Id) -> string = item.label
component App:
  state item = Id(label="Good")
  view:
    text parseId(item)
''', None
    yield 'parseId state in list and handler inference', '''component App:
  state parseId = "Good"
  state labels = []
  action add(value):
    labels = labels.append(parseId)
  view:
    button "Add" press=add(parseId)
''', None
    yield 'comparison after parseId', '''component App:
  state parseId = 4
  view:
    text (parseId <= 4 ? "Good" : "Bad")
''', None
    yield 'spaced ID arguments', '''type Item = { id: Id <Item> }
component App:
  state key: Id <Item> = parseId <Item>("Good")
  view:
    text formatId(key)
''', None
    forwarded, mixed = upstream_examples()
    yield 'forward ID into string parameter', forwarded, None
    yield 'nested mixed carrier conditional', mixed, None
    base = 'type Note = { id: Id<Note> }\n' + forwarded

    def expression(body):
        return replace(base, 'forward(key)', body)

    for body, rule in [
        ('formatId(key)', None),
        ('formatId(parseId<Item>("041"))', None),
        ('formatId("41")', 'type-argument'),
        ('formatId(41)', 'type-argument'),
        ('formatId(parseId<Item>(41))', 'type-id-parse'),
        ('formatId(parseId<Item,number>("41"))', 'type-id-parse'),
        ('formatId(parseId<Item>(key))', 'type-id-parse'),
        ('key', 'type-assign'),
        ('key.toString()', 'type-argument'),
        ('key.toUpperCase()', 'type-argument'),
        ('key.toFixed(2)', 'type-argument'),
        ('(key + 1).toString()', 'type-id-op'),
        ('(key - key).toString()', 'type-id-op'),
        ('"x" + key', 'type-id-op'),
        ('(key < key ? "less" : "more")', 'type-id-op'),
        ('`${key}`', 'type-template-part'),
    ]:
        yield body, expression(body), rule
    for target in ['text key', 'text label testId=key']:
        yield target, replace(base, 'text label', target), 'lower-attr-type'

    for result, rule in [
        ('id', None),
        ('parseId<Item>("41")', None),
        ('parseId<Note>("41")', 'type-fn-return'),
        ('"41"', 'type-fn-return'),
    ]:
        source = replace(expression('formatId(forward(key))'), '-> string = print(id)', '-> Id<Item> = ' + result)
        yield 'return Id<Item> from ' + result, source, rule
    yield 'return ID as raw string', replace(base, '-> string = print(id)', '-> string = id'), 'type-fn-return'

    # Each expression stands in the same position in a known valid example.
    # The two booleans denote a matching entity and a numeric carrier.
    values = [
        ('key', True, True),
        ('parseId<Item>("41")', True, False),
        ('parseId<Note>("41")', False, False),
        ('parseId<Note,number>(41)', False, True),
        ('"41"', False, False),
        ('41', False, True),
    ]
    optional = replace(base, '  state label', '  state available: Id<Item,number>? = none\n  state label')
    row = replace(base, 'id: Id<Item, number> }', 'id: Id<Item, number>, other: Id<Item,number>? }')
    row = replace(row, '  action run:', '  derive row = Item(id=key, other=some(key))\n  action run:')
    for value, same, numeric in values:
        compare = None if same else 'type-id-mismatch' if value.startswith('parseId') else 'type-id-raw'
        for predicate in ['key == ' + value, value + ' != key']:
            yield predicate, expression('(' + predicate + ' ? "yes" : "no")'), compare
        for site, fragment, source in [
            ('conditional', 'true ? key : ', base),
            ('state fallback', 'available ?? ', optional),
            ('field fallback', 'row.other ?? ', row),
        ]:
            body = replace(source, 'forward(key)', 'formatId(' + fragment + value + ')')
            yield site + ' with ' + value, body, None if same else 'type-branches'
        if value != 'key':
            initial = replace(base, 'parseId<Item, number>(41)', value)
            yield 'numeric initializer ' + value, initial, None if same and numeric else 'type-state-initializer'
            initial = replace(base, '  state label', '  state other: Id<Item> = ' + value + '\n  state label')
            yield 'string initializer ' + value, initial, None if same else 'type-state-initializer'
        for carrier in ['number', 'string']:
            site = f'Id<Item, {carrier}>'
            suffix = f' {site} from {value}'
            allowed = same and (numeric or carrier == 'string')
            fn = 'forward' if carrier == 'number' else 'print'
            yield 'function' + suffix, expression(f'{fn}({value})'), None if allowed else 'type-argument'
            shape = replace(base, 'id: Id<Item, number> }', f'id: {site} }}')
            constructor = replace(shape, 'forward(key)', f'formatId(Item(id={value}).id)')
            yield 'record' + suffix, constructor, None if allowed else 'type-argument'
            state = replace(base, '  state label', f'  state selected: {site} = parseId<Item,number>(7)\n  state label')
            update = replace(state, 'label = forward(key)', 'selected = ' + value)
            yield 'state' + suffix, update, None if allowed else 'type-assign'
            maybe = replace(state, ' = parseId<Item,number>(7)', '? = none')
            update = replace(maybe, 'label = forward(key)', f'selected = some({value})')
            yield 'optional state' + suffix, update, None if allowed else 'type-assign'
            shape = replace(shape, f'id: {site} }}', f'id: {site}? }}')
            constructor = replace(shape, 'forward(key)', f'formatId(Item(id=some({value})).id ?? key)')
            yield 'optional field' + suffix, constructor, None if allowed else 'type-argument'
            # Rust allows either carrier of the same entity for action arguments.
            handler = replace(base, 'action run:', f'action run(value: {site}):')
            handler = replace(handler, 'forward(key)', 'formatId(value)')
            handler = replace(handler, 'text label', f'button "Pick" press=run({value})')
            yield 'press' + suffix, handler, None if same else 'type-argument'
            action = replace(base, '  action run:', f'  action pick(value: {site}):\n    label = formatId(value)\n  action run:')
            action = replace(action, 'label = forward(key)', f'pick({value})')
            yield 'action' + suffix, action, None if same else 'type-argument'
            declaration = f'''source save(id: {site}) -> Item:
  url "https://requests.example/write"
  method "POST"
  body json
'''
            source = replace(base, 'component App:', declaration + 'component App:')
            write = replace(source, '  action run:', '  mutation saved as shape Item\n  action run:')
            write = replace(write, 'label = forward(key)', f'send saved = save({value})')
            yield 'send' + suffix, write, None if allowed else 'type-source-declared'
            read = replace(source, '  action run:', f'  resource result = save({value}) as shape Item else empty()\n  action run:')
            read = replace(read, 'forward(key)', 'formatId(result.id)')
            yield 'read' + suffix, read, None if allowed else 'type-source-declared'

    # A source result declaration is exact even if a parameter would widen.
    for result in ['Id<Item,number>', 'Id<Item>', 'Id<Note>', 'string']:
        source = replace(base, 'component App:', '''source load() -> Id<Item,number>:
  url "https://requests.example/load"
component App:''')
        source = replace(source, '  action run:', f'  resource result = load() as shape {result} else empty()\n  action run:')
        source = replace(source, 'forward(key)', 'result' if result == 'string' else 'formatId(result)')
        yield 'result shape ' + result, source, None if result == 'Id<Item,number>' else 'type-source-declared'

    for argument in ['true ? key : parseId<Item>("41")', 'some(key) ?? parseId<Item>("41")']:
        yield 'widened ' + argument, expression(f'forward({argument})'), 'type-argument'

    yield from select_cases()
    yield from route_cases()
    yield from persisted_cases(base)
    for carrier, value in [('number', 'parseId<Item,number>(41)'), ('string', 'parseId<Item>("041")')]:
        shape = replace(base, 'id: Id<Item, number> }', f'id: Id<Item,{carrier}> }}')
        rows = replace(shape, '  state label', f'  state selected: Item[] = [Item(id={value})]\n  state label')
        for key in ['d.id', 'formatId(d.id)', 'd']:
            loop = f'column:\n      for d in selected key={key}:\n        text formatId(d.id)'
            yield f'{carrier} key {key}', replace(rows, 'text label', loop), 'type-each-key' if key == 'd' else None

    notes = (NOTES / 'app.contract').read_text()
    yield 'Notes original', notes, None
    for old, new, rule in [
        ('loadedTitle = detail.id == openId', 'loadedTitle = detail.id == "1"', 'type-id-raw'),
        ('parseId<Note, string>(top(nav).params.id)', 'parseId<Task>(top(nav).params.id)', 'type-id-mismatch'),
        ('open(n.id)', 'open("1")', 'type-argument'),
        ('send saved = rename(openId, title)', 'send saved = rename(detail.id, title)', None),
        ('send saved = rename(openId, title)', 'send saved = rename(openId, detail.id)', 'type-source-declared'),
        ('send saved = rename(openId, title)', 'send saved = rename(parseId<Task>("41"), title)', 'type-source-declared'),
    ]:
        yield 'Notes ' + new, replace(notes, old, new), rule


def check(args, directory):
    notes = directory / 'notes'
    (notes / 'data').mkdir(parents=True)
    for file in ['app.json', 'app.forma', 'data/notes.json']:
        shutil.copyfile(NOTES / file, notes / file)
    accepted = refused = 0
    failures = []
    for name, source, rule in cases():
        work = notes if name.startswith('Notes ') else directory
        (work / 'app.contract').write_text(source)
        explicit = name.startswith('late ') and not rule
        if explicit:
            (work / 'explicit.contract').write_text(annotated_select(source))
        if args.rust:
            proc = subprocess.run([args.rust, 'check', 'app.contract'], cwd=work, text=True, capture_output=True)
            if proc.returncode != int(bool(rule)) or (rule and f'[{rule}]' not in proc.stdout + proc.stderr):
                raise AssertionError(f'Rust changed for {name} (expected {rule or "pass"})\n{proc.stdout}{proc.stderr}')
            if explicit:
                subprocess.run([args.rust, 'check', 'explicit.contract'], cwd=work, check=True, stdout=subprocess.DEVNULL)
        failed = []
        for target in ['web', 'linux', 'android']:
            proc = subprocess.run([args.compiler, '--target', target, 'app.contract'], cwd=work,
                                  text=True, capture_output=True)
            if proc.returncode == 0 and proc.stdout:
                actual = 'accepted'
                if explicit:
                    typed = subprocess.check_output([args.compiler, '--target', target, 'explicit.contract'],
                                                    cwd=work, text=True)
                    if typed != proc.stdout:
                        raise AssertionError(f'{target} {name}: inferred and explicit types generated different C')
            elif proc.returncode == 1 and 'app.contract:' in proc.stderr:
                # A parser failure or an unsupported feature does not count
                # as evidence that a bad ID was refused for a type reason.
                detail = proc.stderr.split(':', 2)[-1]
                # A premature string inference can reject an option at the
                # handler, or reject the handler at an unrelated option.
                if rule in ('type-id-mismatch', 'type-handler-payload'):
                    type_error = detail.strip().split(':', 1)[0] == rule
                else:
                    type_error = re.search(r'\b(?:type|Id|IDs?|interpolate)\b', detail)
                actual = 'refused' if type_error else 'unrelated refusal'
            else:
                raise AssertionError(f'Unexpected {target} compiler exit for {name}: {proc.returncode}\n{proc.stderr}')
            if actual != ('refused' if rule else 'accepted'):
                failed.append(target)
                reason = proc.stderr.strip() or 'accepted'
        if failed:
            failures.append(f'{name}: {",".join(failed)} {reason} (Rust {rule or "accepted"})')
        if rule:
            refused += 1
        else:
            accepted += 1
    print(f'ID and route checks on Web, Linux and Android: {accepted} positive and {refused} negative cases')
    if failures:
        raise SystemExit('\n'.join(failures) + f'\n{len(failures)} mismatches')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    args.compiler = args.compiler.resolve()
    if args.rust:
        args.rust = args.rust.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        check(args, Path(tmp))
