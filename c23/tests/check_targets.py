"""Differential host checks. Keep code generation available for C23 extensions."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from rejections import fixtures


manifest = {'app': {'id': 'dev.exact.check', 'name': 'Check'}}
corpus = Path(__file__).resolve().parents[2] / 'contract/corpus'
location = json.loads((Path(__file__).resolve().parents[2] /
                       'apps/web-fixture/package-call/app.json').read_text())
alert = """component Confirm:
  view:
    column:
      dialog id="ask" role="alertdialog" aria-label="Confirm":
        text "Continue?"
        button "OK" commandfor="ask" command="close" -exact-return-presses="default"
"""
permission = """use geolocationPermission, GeolocationPermission from "@exact/location"

component Permission:
  mutation choice as shape GeolocationPermission
  action read:
    send choice = geolocationPermission()
  view:
    button "Read" press=read
"""


def view(node):
    return 'component Example:\n  view:\n    ' + node + '\n'


def link(url):
    return view(f'link href="{url}":\n      text "Click"')


def web_corpus(check):
    grouped = (corpus / 'grouped-touch.contract').read_text()
    check('web', grouped, 'symbol:sf/chevron.right')
    for symbol in ('sf/chevron.forward', 'chevron.right'):
        check('web', grouped.replace('sf/chevron.right', symbol))
    flag = view('image "symbol:sf/flag.checkered" alt="Finish"')
    check('web', flag, 'portable web glyph')
    check('ios', flag)
    choice = ('component Badge:\n  state name = "a"\n  view:\n    column:\n'
              '      image (name == "symbol:sf/chevron.right" ? "symbol:add" : "symbol:back") alt="Badge"\n')
    check('web', choice)
    check('web', choice.replace('symbol:add', 'symbol:sf/chevron.right'), 'portable web glyph')
    check('web', choice + '      image "symbol:sf/chevron.right" alt="More"\n', 'portable web glyph')

    inline = (corpus / 'inline-image.contract').read_text()
    check('web', inline, 'vertical-align')
    check('web', inline.replace('app:/', '/'), 'vertical-align')
    dot = view('text:\n      image "app:/dot.png" alt="Dot"')
    check('web', dot, 'imageSource scheme')
    check('web', dot.replace('app:/', '/'))

    shared = (corpus / 'shared-elements.contract').read_text()
    check('web', shared, 'sharedElement')
    check('web', shared.replace('sharedElement="photo-1"', ''))
    child = view('Child()') + 'component Child:\n  view:\n    '
    check('web', child + 'box sharedElement="photo"\n', 'sharedElement')
    check('web', child + 'text "sharedElement app:/dot.png"\n')

    swipe = (corpus / 'precedence.contract').read_text()
    for event in ('swiperight', 'swipeleft', 'dblclick', 'longpress', 'detentrelease'):
        action = 'moved' if event == 'detentrelease' else 'reply'
        check('web', swipe.replace('swiperight=reply', f'{event}={action}'), event)
    check('web', swipe.replace('swiperight=reply', 'swiperight=reply gesture="swipe(right)"'))

    lazy = (corpus / 'lazy-derive.contract').read_text()
    check('web', lazy, 'Authored notfound route')
    check('web', lazy.replace('notfound', 'notfound render=build'))
    check('web', lazy.replace('ready = true', 'nav = back(nav)\n    ready = true'))


def http(method='GET', header='', *, query=False, write=False, unused=False,
         url='https://catalog.example/data'):
    param = 'query' if query else 'value'
    source = f"""type Answer = {{
  title: string,
}}

source fetch({param}: string) -> Answer:
  url "{url}"
"""
    if header:
        source += f'  header "{header}" "application/json"\n'
    if method != 'GET':
        source += f'  method "{method}"\n  body json\n'
    if unused:
        return source + '\n' + view('text "Not fetched"')
    if write:
        return source + """
component Write:
  mutation saved as shape Answer
  action save:
    send saved = fetch("test")
  view:
    button "Save" press=save
"""
    return source + """
component Read:
  resource row = fetch("test") as shape Answer else empty()
  view:
    text row.title
"""


def layout_reads(check):
    # Reuse the invalid programs from the Contract type checker, including
    # a pure function. Inlining the function into an action cannot grant it
    # permission to inspect the layout.
    def rejected(code):
        return (source for name, source in fixtures() if name == code)

    invalid = [s for s in rejected('type-geometry-outside-action') if 'frame(' in s or 'measure(' in s]
    action, = rejected('type-measure-literal-id')
    assert len(invalid) == 3 and 'measure(target).height' in action
    invalid.append('fn roomOf(id: string) -> number = frame(id).height\n'
                   + action.replace('measure(target).height', 'roomOf(target)'))
    for host in ('web', 'linux', 'android'):
        for source in invalid:
            check(host, source, 'requires an action', builds=False)
        for arg in ['target', '"bo" + "x"', '`box`']:
            check(host, action.replace('measure(target)', f'measure({arg})'),
                  'measure requires a literal', builds=False)
        for read in ['frame(target)', 'measure("box")', 'measure(( "box" ))']:
            check(host, action.replace('measure(target)', read))


def record_names(check):
    record = 'type Entry = {\n  title: string,\n}\n'
    helper = 'fn display(title: string) -> string = title\n'
    app = view('text "Home"')
    for host in ('web', 'linux', 'android'):
        check(host, record + helper + app)
        check(host, helper.replace('display', 'Entry') + record + app, 'type-fn-shape-name', builds=False)
        check(host, helper.replace('display', 'DOMRect') + app, 'type-fn-shape-name', builds=False)
        check(host, record.replace('Entry', 'Failure') + app, 'type-duplicate-shape', builds=False)
        check(host, record + 'routes nav:\n  home "/" render=build\n' + app, 'type-shape-reserved', builds=False)
        check(host, helper.replace('title: string', 'title: string, title: number') + app,
              'syntax-duplicate-declaration', builds=False)


def routes_and_motion(check):
    routes = """routes nav:
  tab home "/":
    newPerson "/people/new"
    person "/people/:person":
      edit "/people/:person/edit"
  notfound render=build
component App:
  state target = "/unknown"
  action visit:
    nav = open(nav, DEST)
  action leave:
    nav = back(nav)
  view:
    column:
      text top(nav).url
      button "Visit" press=visit
      button "Back" press=leave
"""
    motion = """component App:
  state doing = true
  view:
    text "a" animation=VALUE
keyframes pulse:
  from opacity=0
  to opacity=1
"""
    for host in ('web', 'linux', 'android'):
        for dest in ['"/people/new?ok#now"', '"/people/42/edit"', 'path("person", "3")', 'target']:
            check(host, routes.replace('DEST', dest))
        for dest in ['"/unknown"', '"/people/42/"']:
            check(host, routes.replace('DEST', dest), 'route-no-match', builds=False)
        check(host, routes.replace('DEST', '`/people/${target}`'), 'route-template', builds=False)
        check(host, routes.replace('DEST', 'target').replace('/people/:person/edit', '/people/:person/:person'),
              'route-pattern', builds=False)
        check(host, motion.replace('VALUE', '"2s ease infinite pulse, pulse 1s cubic-bezier(0.4, 0.2, 0, 1) both"'))
        check(host, motion.replace('VALUE', '(doing ? "pulse 1s" : "missing 2s")'),
              'lower-animation-name', builds=False)
        check(host, motion.replace('animation=VALUE', '-exact-exit-animation="1s ease paused pulse"'),
              'lower-exit-endless', builds=False)
        for timing in ('step-start', 'step-end', 'steps(4, end)'):
            check(host, motion.replace('VALUE', f'"pulse 1s {timing}"'),
                  'value.style.animation' if host == 'android' else '')
        check(host, motion.replace('animation=VALUE', '-exact-exit-animation="pulse 1s step-end"'),
              'value.style.exit_animation' if host == 'android' else '')


def native_corpus(check):
    def fixture(name):
        return (corpus / (name + '.contract')).read_text()

    for host in ('linux', 'android'):
        check(host, fixture('focus-bubble'), 'non-field control')
        check(host, fixture('scroll'), 'style.scroll_behavior')
        check(host, fixture('motion-feel'), 'computed `transition`')
        check(host, view('column transition="opacity 120ms"'))
        # A form with both a field and a submit button can observe its fields.
        form = ('component Form:\n  state count = 0\n  action entered(e: FocusEvent):\n'
                '    count = count + 1\n  view:\n    column focusin=entered:\n'
                '      input aria-label="Name"\n      button "Save"\n')
        check(host, form)
        check(host, form.replace('      input aria-label="Name"\n', ''), 'non-field control')
    check('linux', fixture('grouped-touch'), 'symbol:sf/chevron.right')
    check('linux', view('image "symbol:sf/chevron.forward" alt="More"'))
    check('linux', fixture('viewport'), 'AccessibilityOrientation')
    check('linux', fixture('precedence'), 'handlers.event.pan')
    for name in ('motion', 'presence', 'shared-elements'):
        check('linux', fixture(name), 'style.layout_transition')


def test(compiler, rust, work):
    app = work / 'app.contract'
    total = refused = 0

    def check(host, source, diagnostic='', *, meta=manifest, builds=True):
        nonlocal total, refused
        app.write_text(source)
        app.with_suffix('.json').write_text(json.dumps(meta))
        status = int(bool(diagnostic))
        if rust:
            ref = subprocess.run([rust, 'check', host, app], capture_output=True)
            assert ref.returncode == status, (host, source, ref.stdout, ref.stderr)
        result = subprocess.run([compiler, '--check', host, app], capture_output=True)
        assert result.returncode == status, (host, source, result.stderr)
        assert not result.stdout, (host, source, result.stdout[:128])
        if diagnostic:
            assert diagnostic.encode() in result.stderr, (host, source, result.stderr)
        normal = subprocess.run([compiler, '--target', host, app], capture_output=True)
        assert normal.returncode == int(not builds), (host, source, normal.stderr)
        if builds:
            assert b'#define ' in normal.stdout
        total += 1
        refused += status
        return normal.stdout

    record_names(check)
    routes_and_motion(check)
    layout_reads(check)
    web_corpus(check)
    native_corpus(check)
    page = view('text "Window"')
    for key, value in [('width', 300), ('height', 200), ('minWidth', 0), ('minHeight', -1)]:
        config = {**manifest, 'host': {'macos': {'window': {key: value}}}}
        check('macos', page, 'host.macos.window', meta=config, builds=False)
    window = {'width': 400.5, 'height': 700, 'minWidth': 300, 'minHeight': 420}
    config = {**manifest, 'host': {'macos': {'window': window}}}
    assert b'#define EX_MAC_WINDOW 400.5,700,300,420' in check('macos', page, meta=config)
    assert b'#define EX_MAC_WINDOW 900,640,320,240' in check('macos', page)
    assert b'EX_MAC_WINDOW' not in check('ios', page, meta=config)
    icons = view('column:\n      button aria-label="Add":\n        image "symbol:add"\n'
                 '      image "symbol:sf/flag.checkered" alt="Finish"')
    for host in ('macos', 'ios'):
        header = check(host, icons)
        for name in ('plus', 'flag.checkered'):
            encoded = ''.join(f'\\{ord(c):03o}' for c in name).encode()
            assert b'asset=(const unsigned char *)"' + encoded + b'"' in header, (host, name)
    for host in ('web', 'linux', 'android', 'windows', 'ios', 'macos'):
        check(host, alert, '' if host in ('ios', 'macos') else '-exact-return-presses')
        check(host, alert.replace(' -exact-return-presses="default"', ''))
        for value in ('none', 'descendants'):
            check(host, view(f'column -exact-return-presses="{value}":\n      text "OK"'),
                  '-exact-return-presses' if host in ('web', 'linux', 'windows') else '')

    shadow = view('column box-shadow="0px 2px 4px light-dark(#555555, #aaaaaa)":\n      text "Card"')
    for host in ('web', 'android', 'linux'):
        linux = host == 'linux'
        check(host, shadow, 'BoxShadow' if linux else '')
        check(host, link('#jump'), 'Linux links' if linux else '')
        check(host, permission, 'geolocationPermission' if linux else '', meta=location)
        check(host, http(header='Accept'), 'custom headers' if linux else '')
        check(host, http('POST', 'X-Client'), 'read-only GraphQL' if linux else '')
        check(host, http('POST', query=True))
    check('linux', view('text "Declared"'), '@exact/location', meta=location)
    check('linux', view('text "Literal #jump, box-shadow, geolocationPermission"'))
    check('web', link('/returns'), 'Unreachable link')
    sibling = {**manifest, 'web_routes': {'external_exact': ['/returns'], 'external_paths': ['/help']}}
    check('web', link('/returns?id=1#step'), meta=sibling)
    check('web', link('/help/start'), meta=sibling)
    check('web', link('/helper'), 'Unreachable link', meta=sibling)
    check('web', 'routes nav:\n  home "/" render=build\n' + view('text "Hello"'))
    check('web', 'routes nav:\n  home "/"\n' + view('text "Hello"'), 'route enumeration')
    for kind in ['', 'tab ']:
        header = 'routes nav:\n  ' + kind + 'home "/" render=request\n'
        for dynamic in ['top(nav).url', 'top(nav).fragment', 'fragment(top(nav))',
                        'encodeRouteSegment("x" + top(nav).fragment)', 'searchParam(top(nav), "q")']:
            check('web', header + view('text ' + dynamic))
        for fixed in ['top(nav).name', 'top(nav).tab', '`${top(nav).id}`', '`${depth(nav)}`']:
            check('web', header + view('text ' + fixed), 'route enumeration')
    check('linux', view('column box-shadow="none":\n      text "Card"'), 'BoxShadow')
    for url in ['/', '/books?id=1', 'https://example.org', 'https://[::1]:443/path#fragment',
                'https://example.org:65535/?id=1', 'https://example.org/a b',
                'https://[fe80::1%25eth0]/path', 'https://example.org:+443/',
                'https://example.org/#tag\\\\inside']:
        check('linux', link(url))
    for url in ['//example.org', 'http://127.0.0.1/', 'https://user@example.org/',
                'https://a b/', 'https:///path', 'https://example.org:65536/',
                'https://example.org/#fragment\\n', '\\u0023jump',
                'https://example.org/#fragment\\u0080', 'https://[0:1:2:3:4:5:6:7:8:9]/',
                'https://example.org:/', 'https://example.org:80:1/', 'https://example.org:+/',
                'https://example.org%25zone/', 'https://example.org\\\\other/',
                'https://[::1/path', 'https://[::1]:65536/path', 'https://example.org:xyz/']:
        check('linux', link(url), 'Linux links')
    check('linux', 'component Dynamic:\n  state ref = "/local"\n  view:\n    link href=ref:\n      text "Go"\n')

    check('linux', http())
    check('linux', http(url='http://127.0.0.1:12345/local'))
    check('linux', http(url='https://example.org:65536/data'), 'Linux needs GET')
    check('linux', http('POST'), 'read-only GraphQL')
    check('linux', http(header='X-Info'), 'custom headers')
    check('linux', http('POST', 'X-Info', query=True), 'custom headers')
    check('linux', http('POST', 'X-Info', unused=True))
    check('linux', http(header='Accept', unused=True))
    check('linux', http('POST', 'X-Info', write=True), 'custom headers')
    check('linux', http(header='X-Info', write=True), 'custom headers')
    for method, write in [('POST', False), ('POST', True), ('PATCH', True)]:
        plain = check('linux', http(method, query=not write, write=write))
        for name in ('Content-Type', 'content-type', 'CONTENT-TYPE'):
            explicit = http(method, name, query=not write, write=write)
            # The Linux host already sets this header on JSON requests.
            assert check('linux', explicit) == plain
    explicit = http('POST', 'Content-Type', write=True)
    check('linux', explicit.replace('application/json', 'text/plain'), 'Content-Type', builds=False)
    check('linux', explicit.replace('  body json', '  body json\n  header "content-type" "application/json"'),
          'Content-Type', builds=False)
    check('linux', http('GET', 'Content-Type'), 'Content-Type', builds=False)
    # Errors raised during emission must also fail --check without writing a partial header.
    check('web', view('link href="/" window="new":\n      text "Click"'), 'openWindow', builds=False)
    for args in [[], ['web'], ['unknown', app]]:
        bad = subprocess.run([compiler, '--check', *args], capture_output=True)
        assert bad.returncode == 2 and not bad.stdout
    print(f'Target admission passed {total} cases ({total-refused} accepted, {refused} refused)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path, help='also run the Exact 3 Rust CLI')
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler.resolve(), args.rust.resolve() if args.rust else None, Path(tmp))
