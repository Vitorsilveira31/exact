"""Check mounted route fragments and replay the original EditorSteps visits."""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
from tempfile import TemporaryDirectory


def check_tab_search(compiler, rust, root, cc, work):
    app = work / 'app.contract'
    app.write_text('''routes space:
  tab archive "/":
    story "/stories/:slug" ?edition: string = "normal" identity & page: uint = 1
  tab desk "/desk"

component Reader:
  state target = "later"
  derive retained = space.tabs.filter(group => group.name == "archive").map(section => section.stack).flat().find(event => event.name == "story")?.params?.slug ?? "unopened"
  derive current = stack(space).find(entry => entry.name == "story")?.params?.slug ?? "away"
  derive labels = space.tabs.map(t => t.name).join(",")
  derive other = space.tabs.filter(t => t.name != space.tab).at(-1)?.name ?? "-"
  derive stories = space.tabs.map(t => t.stack).flat().filter(e => e.name == "story").length
  derive owner = space.tabs.map(t => t.stack).flat().find(e => e.name == "story" && e.params.slug == target)?.tab ?? "-"
  derive names = stack(space).map(e => e.name).join("/")
  derive active = space.tabs.find(t => t.name == space.tab)?.name ?? "-"
  derive opened = stack(space).find(e => e.id == top(space).id)?.url ?? "-"
  derive lastId = stack(space).map(e => e.id).at(-1) ?? -1
  derive live = lastId == top(space).id && stack(space).map(e => e.id).includes(lastId)
  action open:
    space = push(space, "/stories/later")
  action work:
    space = select(space, "desk")
  view:
    column:
      text `${retained}/${current}` testId="reading"
      text `${labels} ${active} ${other} ${stories} ${owner} ${names} ${opened} ${live}` testId="visits"
      button press=open testId="open":
        text "Open"
      button press=work testId="work":
        text "Work"
''')
    if rust:
        subprocess.run([rust, 'check', 'linux', app], check=True, stdout=subprocess.PIPE)
    (work / 'app.h').write_bytes(subprocess.check_output([compiler, '--target', 'web', app]))
    history = work / 'history'
    subprocess.run([*cc, '-I', work, '-I', root, '-DTEST_ROUTE_HISTORY',
                    Path(__file__).with_name('route-fragments.c'), '-o', history, '-lm'], check=True)
    subprocess.run([history], check=True)
    (work / 'app.h').write_bytes(subprocess.check_output([compiler, app]))
    reader = work / 'reader'
    subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'headless.c',
                    '-o', reader, '-lm'], check=True)
    visit = ['go', '/stories/first%20story']
    for actions, reading, visits in [
            (visit + ['tap', 'open'], 'first story/first story',
             'archive desk 2 archive archive/story/story /stories/later'),
            (visit + ['tap', 'work'], 'first story/away', 'desk archive 1 - desk /desk'),
            (['tap', 'work', 'tap', 'open'], 'unopened/later',
             'desk archive 1 desk desk/story /stories/later'),
            (visit + ['back'], 'unopened/away', 'archive desk 0 - archive /')]:
        result = subprocess.check_output([reader, *actions], text=True)
        lines = [line.strip() for line in result.splitlines()]
        assert f'text [reading] {reading}' in lines, (actions, lines)
        assert f'text [visits] archive,desk {visits} true' in lines, (actions, lines)
    app.write_text(app.read_text().replace('?.params?.slug', '?.params?.undeclared'))
    commands = [[compiler, '--check', 'linux', app]]
    if rust:
        commands.append([rust, 'check', 'linux', app])
    for command in commands:
        result = subprocess.run(command, capture_output=True)
        assert result.returncode == 1 and b'type-unknown-field' in result.stdout + result.stderr, result


def cases(source):
    yield source, ''
    yield redirected(source), ''
    for invalid in ['"/old/:id: uint" -> retired', '"/old" -> cardsEdit',
                    '"/cards/:id/edit" -> cardsEdit', '"/old/:id" -> cardsEdit status=400',
                    '"/old/:id" -> cardsEdit\n  redirect "/old/1" -> home']:
        yield source.replace('  home "/" Cards', '  redirect ' + invalid + '\n  home "/" Cards'), 'route-redirect'
    for pattern in ['/c%61rds/:id/edit', '/old%2f/:id', '/backup%xx', '/x%ff', '/x%00']:
        alias = f'  redirect "{pattern}" -> home\n'
        yield source.replace('  home "/" Cards', alias + '  home "/" Cards'), 'route-pattern'
    # A call can precede the fragment, and expanded route names are public.
    decl = source[source.index('  fragment '):source.index('  cards ')]
    yield source.replace(decl, '').replace('  home "/" Cards\n', '  home "/" Cards\n' + decl), ''
    yield source.replace('path("./sentence")', 'path("cardsEdit.sentence", 7)'), ''
    typed = source.replace('"sentence" Sentence', '"sentence/:part: uint" ?draft: bool = false Sentence')
    typed = typed.replace('path("./sentence")', 'path("./sentence", 3, draft=true)')
    yield typed, ''
    yield typed.replace(', 3,', ', false,'), 'type-argument'
    yield typed.replace('draft=true', 'draft=3'), 'type-argument'
    yield source.replace('"./picker"', '"./missing"'), 'route-unknown'
    # A relative link must resolve at every mount, including the second one.
    yield source.replace('      EditorSteps()\n  home',
                         '      picker "/archive/:id: uint/edit/picker" Picker\n  home'), 'route-unknown'
    for replacement, diagnostic in [
            ('EditorSteps()', 'syntax-fragment-cycle'),
            ('sentence "picker" Picker', 'route-duplicate'),
            ('picker "sentence" Picker', 'route-shadowed'),
            ('picker ":id" Picker', 'route-pattern'),
            ('picker "/absolute" Picker', 'syntax-expected')]:
        yield source.replace('picker "picker" modal Picker', replacement), diagnostic


def redirected(source):
    source = source.replace('      button "Pick"', '      link "History" href="/previous"\n      button "Pick"')
    return source.replace('  cards "/cards"', '''  redirect "/previous" -> archive
  redirect "/edit/:id: uint" -> cardsEdit.sentence status=308
  cards "/cards"''')


def headless_reader(compiler, rust, root, cc, work):
    app = work / 'app.contract'
    if rust:
        subprocess.run([rust, 'check', 'linux', app], check=True, stdout=subprocess.PIPE)
    (work / 'app.h').write_bytes(subprocess.check_output([compiler, app]))
    reader = work / 'reader'
    subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', root / 'headless.c',
                    '-o', reader, '-lm'], check=True)
    return reader


def check_redirects(compiler, rust, root, cc, work):
    app = work / 'app.contract'
    app.write_text('''routes shelf:
  redirect "/legacy/:slug/:section" -> story
  redirect "/old%20page/:id" -> chapter
  home "/"
  story "/stories/:section/:slug"
  chapter "/a b/:id:uint"

component Reader:
  view:
    text top(shelf).url testId="place"
''')
    reader = headless_reader(compiler, rust, root, cc, work)
    for url, expected in [
            ('/leg%61cy/a+b/group?tag=x+y', '/stories/group/a%2Bb?tag=x+y'),
            ('/legacy/%e2%9c%93/%252F', '/stories/%252F/%E2%9C%93'),
            ('/old page/%34%32', '/a%20b/42')]:
        result = subprocess.check_output([reader, 'go', url], text=True)
        assert result.strip() == f'text [place] {expected}', (url, result)
    invalid = [f'/legacy/{slug}/group' for slug in ['%2F', '%5c', '%00', '%fe', '%zz', '%2e', '..']]
    for url in [*invalid, '/old page/01', '/old page/%2531']:
        result = subprocess.run([reader, 'go', url], capture_output=True, text=True)
        assert result.returncode == 1 and 'refused go' in result.stderr, (url, result)


def check_mounted_links(compiler, rust, root, cc, work):
    app = work / 'app.contract'
    source = '''routes atlas:
  fragment Chapters():
    chapter "part/:slug" ?filter: string Reader
  home "/" Index
  pinned "/history/:section/part/first" Index
  shelf "/shelf/:section" Shelf:
    Chapters()
  archive "/history/:section" Shelf:
    Chapters()
  redirect "/old/:section" -> archive
  redirect "/review/:slug/:section" -> shelf.chapter

component Library:
  view:
    column:
      text `${top(atlas).url}#${top(atlas).fragment}` testId="place"
      outlet

component Index:
  view:
    text "Home"

component Shelf:
  view:
    link "Read" href=(path("./chapter", "second", filter="mine #1") + "#step") testId="read"

component Reader(section: string, slug: string, filter: string):
  view:
    text `${section}/${slug}/${filter}` testId="reading"
'''
    app.write_text(source)
    reader = headless_reader(compiler, rust, root, cc, work)
    old = ['go', '/old/20%2026?lang=pt#one']
    for actions, expected in [
            (old, ['/history/20%2026?lang=pt#one']),
            (old + ['tap', 'read'], ['/history/20%2026/part/second?filter=mine%20%231#step', '20 26/second/mine #1']),
            (old + ['tap', 'read', 'back'], ['/history/20%2026?lang=pt#one']),
            (['go', '/review/word/20%2026?filter=here%20%231#one'],
             ['/shelf/20%2026/part/word?filter=here%20%231#one', '20 26/word/here #1'])]:
        output = subprocess.check_output([reader, *actions], text=True)
        assert all(value in output for value in expected), (actions, output)

    app.write_text(source.replace('component Library:\n  view:\n    column:', '''component Library:
  state seen = "-"
  action follow(address: string):
    seen = address
    atlas = open(atlas, address)
  view:
    main navigationKey=`${top(atlas).id}` navigate=follow:
      text seen testId="seen"'''))
    reader = headless_reader(compiler, rust, root, cc, work)
    followed = subprocess.check_output([reader, *old, 'tap', 'read'], text=True)
    assert 'text [seen] /history/20%2026/part/second?filter=mine%20%231#step' in followed, followed

    # Only the second mount conflicts with the earlier named destination.
    commands = [[compiler, '--check', 'linux', app]]
    if rust:
        commands.append([rust, 'check', 'linux', app])
    absolute = source.replace('./chapter", "second"', 'archive.chapter", "x", "first page"')
    escaped = absolute.replace('/history/:section/part/first"', '/history/x/part/first%20page"')
    for program in [source.replace('"second"', '"first"'), escaped,
                    source.replace('part/first"', 'part/8"').replace('"second"', '8'),
                    *(source.replace('"second"', f'"{s}"') for s in ['', '.', '..'])]:
        app.write_text(program)
        for command in commands:
            result = subprocess.run(command, capture_output=True, text=True)
            assert result.returncode == 1 and 'route-unknown' in result.stderr, result
    for key in ['section', 'slug', 'filter']:
        app.write_text(source.replace('?filter: string', f'?filter: string & {key}: string'))
        for command in commands:
            result = subprocess.run(command, capture_output=True, text=True)
            assert result.returncode == 1 and 'route-pattern' in result.stderr, result


def check_outlet_props(compiler, rust, root, cc, work):
    app = work / 'app.contract'
    app.write_text('''routes library:
  tab shelf "/" Index:
    note "/archive/:slug" Story
  tab desk "/desk" Index

component Library:
  view:
    column:
      row role="tablist" testId="tabs":
        text "Tabs"
      outlet
      SideNote()

component Index:
  view:
    text "Home"

component Story(slug: string, visitId: string):
  chrome:
    tab-bar = false
  view:
    column:
      column:
        let label = `${slug}/${visitId}`
        text label testId="title"
      row role="tablist" testId="inside":
        let label = "Inside"
        text label

component SideNote(handle: string = "outside"):
  view:
    text handle testId="extra"
''')
    reader = headless_reader(compiler, rust, root, cc, work)
    visit = ['go', '/archive/first%20note']
    opened = subprocess.check_output([reader, *visit], text=True)
    assert 'text [title] first note/2' in opened and 'text [extra] outside' in opened, opened
    assert '[tabs]' not in opened and '[inside]' in opened, opened
    returned = subprocess.check_output([reader, *visit, 'back'], text=True)
    assert '[tabs]' in returned and '[inside]' not in returned, returned
    story = app.read_text()
    for old, new, diagnostic in [
            ('tab-bar = false', 'tab-bar = slug == "x"', 'lower-chrome-tab-bar-literal'),
            ('role="tablist" testId="tabs"', 'testId="tabs"', 'lower-chrome-tab-bar-unwired'),
            ('  view:\n    text handle', '  chrome:\n    tab-bar = true\n  view:\n    text handle',
             'lower-chrome-non-route')]:
        app.write_text(story.replace(old, new))
        for command in ([[compiler], [rust, 'check', 'linux']] if rust else [[compiler]]):
            result = subprocess.run([*command, app], capture_output=True, text=True)
            assert result.returncode == 1 and diagnostic in result.stderr, result.stderr

    # Only the outlet receives route arguments, even in a catalog app.
    shop = shutil.copytree(root.parent / 'apps/shop', work / 'catalog')
    app = shop / 'app.contract'
    source = app.read_text().replace('        outlet\n', '        outlet\n        Preview()\n', 1)
    for prop in ['handle', 'visitId']:
        app.write_text(source + f'''
component Preview({prop}: string):
  view:
    text {prop} testId="preview"
''')
        if rust:
            ref = subprocess.run([rust, 'check', 'linux', app], capture_output=True)
            assert ref.returncode == 1 and b'syntax-missing-prop' in ref.stderr, ref
        result = subprocess.run([compiler, app], capture_output=True, text=True)
        assert result.returncode == 1 and f"expected argument '{prop}'" in result.stderr, result.stderr
    source = source.replace('/product/:handle', '/product/:sku').replace('/products/:handle', '/products/:sku')
    source = source.replace('ProductRoute(handle:', 'ProductRoute(sku:')
    source = source.replace('ProductVariables(handle=handle)', 'ProductVariables(handle=sku)')
    source = source.replace('productView(productRaw, handle)', 'productView(productRaw, sku)')
    app.write_text(source + '''
component Preview(handle: string = "outside", visitId: string = "local"):
  view:
    text `${handle}/${visitId}` testId="preview"
''')
    reader = headless_reader(compiler, rust, root, cc, shop)
    opened = subprocess.check_output([reader, 'go', '/products/breakwater-jacket'], text=True)
    assert 'text [preview] outside/local' in opened, opened
    assert 'text [product-title] Breakwater Jacket' in opened and '[tabs]' not in opened, opened


def check(compiler, rust, root, work):
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23 -pipe -O0'))
    source = (root.parent / 'contract/tests/fixtures/editor-steps.contract').read_text()
    driver = Path(__file__).with_name('route-fragments.c')
    app, header, runner = work / 'app.contract', work / 'app.h', work / 'visit'
    app.with_suffix('.json').write_text('{"app":{"id":"dev.exact.steps","name":"Steps"},'
                                       '"web_routes":{"client_shell":true}}')
    check_tab_search(compiler, rust, root, cc, work)
    check_redirects(compiler, rust, root, cc, work)
    check_mounted_links(compiler, rust, root, cc, work)
    check_outlet_props(compiler, rust, root, cc, work)
    for host in ('web', 'linux', 'android'):
        for index, (program, diagnostic) in enumerate(cases(source)):
            app.write_text(program)
            if rust:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(bool(diagnostic)), (host, index, program, ref)
                assert diagnostic.encode() in ref.stdout + ref.stderr, (host, index, ref)
            result = subprocess.run([compiler, '--check', host, app], capture_output=True)
            assert result.returncode == int(bool(diagnostic)), (host, index, program, result)
            assert not result.stdout and (not diagnostic or b'.contract:' in result.stderr), result
        app.write_text(redirected(source))
        header.write_bytes(subprocess.check_output([compiler, '--target', host, app]))
        subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', driver,
                        '-o', runner, '-lm'], check=True)
        subprocess.run([runner], check=True)
        print(f'{host} passed {index+1} fragment checks and both editor journeys', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        check(args.compiler, args.rust, Path(__file__).resolve().parents[1], Path(tmp))
