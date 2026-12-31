"""Provider signatures, runner fields, visible keys and ordered JSON replies."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory
from rejections import fixtures


def process_identity(compiler, work):
    app = work / 'app.contract'
    source = '''component App:
  resource host = readHost() as shape string
  view:
    text host
'''

    def generate(path):
        return subprocess.check_output([compiler, '--target', 'android', path])

    app.write_text(source)
    header = generate(app)
    assert b'worker_read(0,"readHost"' in header and b'local:processIdentity' not in header
    app.with_suffix('.json').write_text('{"packages":["local/other"]}')
    assert generate(app) == header

    original = Path(__file__).resolve().parents[2] / 'apps/process-identity/app.contract'
    assert b'local:processIdentity' in generate(original)
    app.with_suffix('.json').write_bytes(original.with_suffix('.json').read_bytes())
    app.write_text('source readHost() -> string:\n  url "https://fixture.example/host"\n' + source)
    header = generate(app)
    assert b'#define EX_HTTP_SOURCES 1' in header and b'local:processIdentity' not in header


def run_model(app, main):
    c23 = Path(__file__).resolve().parents[1]
    run = app.with_name('model')
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
    subprocess.run([*cc, '-I', c23, '-I', app.parent, c23 / 'exact.c', '-x', 'c', '-', '-lm', '-o', run],
                   check=True, input=br'''
#include "exact.h"
#include <assert.h>
#include <string.h>
static int find(const char *name) {
    for (int i=0;i<ex_count();++i) if (!strcmp(ex_id(i),name)) return i;
    return -1;
}
''' + main)
    subprocess.run([run], check=True)


def check_post_stream(compiler, work):
    app = work / 'app.contract'
    source = '''type Piece = { text: string }
source preview() -> Piece:
  url "https://fixture.example/preview"
source collect(topic: string, live: bool) -> Piece:
  url "http://127.0.0.1:11434/api/chat"
  method "POST"
  body json
component App:
  resource example = preview() as shape Piece else empty()
  mutation ticket as shape Piece
  state reading = false
  state output = ""
  action submit:
    reading = true
    send ticket = collect("sample", true)
  action mismatch:
    reading = false
    send ticket = collect("sample", true)
  action cancel:
    reading = false
  action begin:
    output = ">"
  action add(item: Piece):
    output = output + item.text
  view:
    column:
      text example.text
      button "Start" press=submit testId="start"
      button "Stop" press=cancel testId="stop"
      button "Mismatch" press=mismatch testId="mismatch"
      text output testId="output"
      text (pending(ticket) ? "waiting" : failed(ticket) ? "failed" : "ready") testId="status"
'''
    profile = dict(gate='reading', when_body='live', on_open='begin', on_record='add', idle_ms=1000)
    manifest = dict(grants=['net.fetch http://127.0.0.1:11434', 'net.fetch https://fixture.example'])

    def generate(valid=True):
        app.with_suffix('.json').write_text(json.dumps(manifest))
        result = subprocess.run([compiler, '--target', 'windows', app], capture_output=True)
        assert result.returncode == int(not valid), result.stderr
        if not valid:
            assert b'ndjson_posts' in result.stderr, result.stderr
        return result.stdout

    app.write_text(source)
    ordinary = generate()
    assert b'#define EX_HTTP_SOURCES 1' in ordinary and b'EX_LOCAL_CHAT' not in ordinary
    manifest['ndjson_posts'] = {'collect': profile}
    assert b'#define EX_LOCAL_CHAT 1' in generate()
    app.write_text(source.replace('11434/api/chat', '8123/lines'))
    generate(False)
    manifest['grants'][0] = 'net.fetch http://127.0.0.1:8123'
    app.with_name('app.h').write_bytes(generate())
    run_model(app, br'''
int main(void) {
    const char *data="{\"text\":\"a\"}\n{\"text\":\"b\"}\n";
    ex_init();
    int status=find("status");
    assert(ex_press(find("mismatch")) && !ex_request_token(1) && !strcmp(ex_text(status),"failed"));
    assert(ex_press(find("start")));
    int token=ex_request_token(1);
    assert(token && !strcmp(ex_request_url(1),"http://127.0.0.1:8123/lines"));
    assert(ex_chat_feed(1,token,data,(int)strlen(data),1));
    assert(!strcmp(ex_text(find("output")),">ab") && !strcmp(ex_text(status),"ready"));
    assert(ex_press(find("start")));
    token=ex_request_token(1);
    assert(token && ex_press(find("stop")) && !ex_request_token(1));
    assert(!ex_chat_feed(1,token,data,(int)strlen(data),1));
}
''')
    for change in (dict(gate='output'), dict(when_body='topic'), dict(on_open='add'),
                   dict(on_record='begin'), dict(idle_ms=99), dict(unknown=True)):
        manifest['ndjson_posts'] = {'collect': {**profile, **change}}
        generate(False)
    manifest['ndjson_posts'] = {'absent': profile}
    generate(False)


def cases():
    yield 'type-source-signature', '''type Table = { text: string, csv: bool }
component App:
  resource sheet = tableText() as shape Table else empty()
  resource other = tableText(1) as shape Table else empty()
  view:
    text sheet.text
'''
    selected = {'type-source-signature', 'bake-midi-field', 'bake-transport-field',
                'type-geometry-argument', 'type-geometry-threshold', 'lower-visible-keys'}
    for code, source in fixtures():
        if code not in selected:
            continue
        yield code, source
        if code == 'type-source-signature':
            yield None, source.replace('same(1)', 'same("y")')
            yield code, source.replace('same(1)', 'same()')
            yield code, source.replace('same(1) as shape S', 'same("y") as shape string')
            send = source.replace('  resource two = same(1) as shape S', '''  mutation outcome as shape S
  action go
    send outcome = same(1)''').replace('    text one.a','    button press=go\n      text one.a')
            yield code, send
            yield None, send.replace('same(1)', 'same("b")')
        if code == 'bake-transport-field':
            yield None, source.replace('beat:', 'anchorBeat:')
        if code == 'bake-midi-field':
            yield None, source.replace('channel: number', 'manufacturer: string')
            yield code, source.replace('outputs: Port[]', 'inputs: string[]')
            yield code, source.replace('outputs: Port[]', 'sent: Port[]')
        if code == 'type-geometry-argument':
            valid = source.replace(', 0.5', ', threshold=0.5')
            yield None, valid
            yield None, valid.replace('0.5', '0')
            yield None, valid.replace('0.5', '1')
            yield None, valid.replace('string[]', 'number[]').replace('["A", "B"]', '[1, 2]').replace(
                'text word', 'text word.toString()')
            yield None, valid.replace('  view:', '  state key = "words"\n  view:').replace('id="words"', 'id=key')
            yield None, source.replace(', 0.5', '')
            yield code, valid.replace('threshold=', 'share=')
            yield 'type-geometry-threshold', valid.replace('0.5', '0.5 + 0.1')
            yield 'lower-visible-keys', valid.replace('string[]', 'bool[]')


def check_document_providers(compiler, rust, app):
    root = Path(__file__).resolve().parents[2]
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))

    def check(name, flag, native, source):
        app.write_text(source)
        if rust:
            subprocess.run([rust, 'check', 'android', app], check=True, stdout=subprocess.DEVNULL)
        header = subprocess.check_output([compiler, '--target', 'android', app])
        assert (f'#define {flag} 1'.encode() in header) == native, source
        assert (f'worker_read(0,"{name}"'.encode() in header) != native, source
        if native:
            app.with_name('app.h').write_bytes(header)
            subprocess.run([*cc, '-I', app.parent, '-fsyntax-only', root / 'c23/exact.c'], check=True)

    for arguments in ('', '42', '"room", ""'):
        check('loadWindow', 'EX_LIVE_LIST', False, f'''component App:
  resource message = loadWindow({arguments}) as shape string
  view:
    text message
''')
    check('loadWindow', 'EX_LIVE_LIST', True, '''type Entry = { id: string, body: string }
type Segment = { rows: Entry[], conversation: string, earlier: string, later: string, anchor: string, total: number, unread: number, queued: number }
component App:
  resource page = loadWindow("room", "") with 1 when true as shape Segment else empty()
  view:
    text page.conversation
''')

    for call, fields, native in (
        ('()', 'text: string, csv: bool', True),
        ('()', 'text: string', False),
        ('()', 'text: string, csv: number', False),
        ('()', 'text: string, csv: bool, title: string', False),
        ('(1)', 'text: string, csv: bool', False),
        ('() when true', 'text: string, csv: bool', False),
    ):
        check('tableText', 'EX_SHEET', native, f'''type Table = {{ {fields} }}
component App:
  resource rows = tableText{call} as shape Table else empty()
  view:
    text rows.text
''')

    files = root / 'apps/files/app.contract'
    schema = files.read_text().split('type Visit =', 1)[0].replace('Entry', 'Item').replace('Directory', 'Group')
    args = '"", 0, "", false, false, 0, ""'
    for params, fields, native in (
        (args, schema, True),
        ('', schema, False),
        (args.replace('false', '0', 1), schema, False),
        (args, schema.replace('more: bool', 'more: number'), False),
        (args, schema.replace('name: string', 'name: number'), False),
    ):
        check('folder', 'EX_FILES', native, fields + f'''component App:
  resource listing = folder({params}) as shape Group else empty()
  view:
    text listing.location
''')


def check_file_names(compiler, rust, app):
    c23 = Path(__file__).resolve().parents[1]
    schema = (c23.parent / 'apps/files/app.contract').read_text().split('type Visit =', 1)[0]
    app.write_text(schema + '''component App:
  resource folderData = folder("", 0, "", false, false, 0, "") as shape Directory else empty()
  resource author = folderNames("key") as shape string
  view:
    text author
''')
    if rust:
        subprocess.run([rust, 'check', 'android', app], check=True, stdout=subprocess.DEVNULL)
    header = subprocess.check_output([compiler, '--target', 'android', app])
    assert b'#define EX_FILES 1' in header and b'worker_read(0,"folderNames"' in header

    app.write_text(schema.replace('Entry', 'Document') + '''fn label(names: string[], index: number) -> string:
  match names.at(index) { case some(value) => value, case none => "empty" }
fn sourceAt(names: string[], index: number) -> string:
  label(names, index)
component App:
  state enabled = true
  state showFirst = true
  state reverse = true
  state selected = ""
  state start = 0
  resource matches = folderNames("docs", ".MD", reverse, 17) when enabled && showFirst as shape string[] else empty()
  resource opposite = folderNames("docs", ".MD", !reverse, 17) when enabled as shape string[] else empty()
  resource pictures = thumbnails(opposite) when reverse as shape string[] else empty()
  resource notes = folder("docs", 0, ".MD", false, false, 17, "") when enabled as shape Directory else empty()
  resource shots = folder("docs", 0, ".png", false, false, 17, "") when enabled as shape Directory else empty()
  resource page = folder("images", 0, "", false, false, 1, "") when enabled as shape Directory else empty()
  resource preview = fileText("title") when enabled && !reverse as shape string
  resource note = fileText("body") when enabled as shape string
  derive strip = page.entries.slice(start, start + 5)
  action toggle:
    enabled = !enabled
  action switchFirst:
    showFirst = !showFirst
  action pick(value: string):
    selected = value
  action sort:
    reverse = !reverse
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      button "First" press=switchFirst testId="switch"
      button "Sort" press=sort testId="sort"
      text (pending(matches) ? "busy" : failed(matches) ? "failed" : sourceAt(matches, 0)) testId="first"
      text label(pictures, 0) testId="thumb"
      text notes.total.toString() testId="notes"
      text shots.total.toString() testId="shots"
      text (pending(page) ? "busy" : failed(page) ? "failed" : page.location) testId="location"
      text (preview + note) testId="text"
      list virtualized=true height=72 testId="primary":
        for word, i in matches key=i:
          text word height=36
      list virtualized=true height=72 testId="secondary":
        for word, i in opposite key=i:
          button press=pick(word) height=36 testId=`pick-${i}`:
            text word
      text selected testId="selected"
      column testId="strip":
        for item in strip key=item.id:
          text item.name
''')
    if rust:
        subprocess.run([rust, 'check', 'android', app], check=True, stdout=subprocess.DEVNULL)
    app.with_name('app.h').write_bytes(subprocess.check_output([compiler, '--target', 'android', app]))
    run_model(app, br'''
#include <stdio.h>
int main(void) {
    const char *data="{\"entries\":[{\"id\":\"a\",\"name\":\"a.md\"},{\"id\":\"b\",\"name\":\"b.md\"},"
                     "{\"id\":\"z\",\"name\":\"z.png\"}]}";
    ex_init();
    int old=ex_files_token(0), first=find("first"), location=find("location");
    int hidden=0, strip=find("strip"), primary=find("primary"), secondary=find("secondary");
    for (int i=0;i<ex_count();++i) if (ex_parent(i)==strip && !ex_visible(i)) ++hidden;
    assert(hidden==5);
    assert(old && !strcmp(ex_text(first),"busy") && !strcmp(ex_text(location),"busy"));
    assert(ex_press(find("switch")) && ex_files_token(0)==old && !strcmp(ex_text(first),"empty"));
    assert(ex_press(find("toggle")) && !ex_files_token(0) && !ex_files_reply(0,old,"{}",2));
    assert(!strcmp(ex_text(first),"empty") && !*ex_text(location));
    assert(ex_press(find("toggle")) && ex_files_token(0)!=old);
    int docs=ex_files_token(0);
    assert(ex_press(find("switch")) && ex_files_token(0)==docs && !strcmp(ex_text(first),"busy"));
    assert(strstr(ex_files_args(0),"\"docs\"") && strstr(ex_files_args(0),"\"revision\":17"));
    assert(ex_press(find("switch")) && ex_files_reply(0,docs,data,(int)strlen(data)));
    assert(!ex_list_count(primary) && ex_list_count(secondary)==2 && ex_list_bind(secondary,1));
    assert(ex_press(find("pick-1")) && !strcmp(ex_text(find("selected")),"b.md"));
    assert(!strcmp(ex_text(find("thumb")),"a.md"));
    assert(ex_press(find("switch")) && !strcmp(ex_text(first),"b.md"));
    assert(ex_list_count(primary)==2 && strstr(ex_files_args(0),"\".png\""));
    assert(ex_press(find("switch")) && !ex_list_count(primary) && ex_list_count(secondary)==2);
    assert(ex_press(find("switch")) && !strcmp(ex_text(first),"b.md"));
    assert(ex_files_reply(0,ex_files_token(0),data,(int)strlen(data)));
    assert(!strcmp(ex_text(find("notes")),"2") && !strcmp(ex_text(find("shots")),"1"));
    assert(strstr(ex_files_args(0),"\"images\""));
    assert(ex_files_reply(0,ex_files_token(0),"{}",2) && !strcmp(ex_text(location),"failed"));
    int body=ex_files_token(1);
    assert(ex_press(find("sort")) && !strcmp(ex_text(first),"a.md") && !ex_files_token(0));
    assert(!strcmp(ex_text(find("thumb")),"empty") && ex_files_reply(1,body,"\"B\"",3));
    assert(strstr(ex_files_args(1),"\"title\"") && ex_files_reply(1,ex_files_token(1),"\"A\"",3));
    assert(!strcmp(ex_text(find("text")),"AB"));
    assert(ex_press(find("toggle")) && !strcmp(ex_text(first),"empty") && !*ex_text(location));

    // Lowercasing U+0130 expands the common prefix beyond the input name's byte limit.
    char low[705],high[705],reply[1600];
    for (int i=0;i<700;i+=2) memcpy(low+i,"\xc4\xb0",2);
    memcpy(high,low,700);
    strcpy(high+700,"z.md");
    strcpy(low+700,"a.md");
    int length=snprintf(reply,sizeof reply,"{\"entries\":[{\"id\":\"z\",\"name\":\"%s\"},"
                        "{\"id\":\"a\",\"name\":\"%s\"}]}",high,low);
    assert(ex_press(find("toggle")) && ex_files_reply(0,ex_files_token(0),reply,length));
    assert(!strcmp(ex_text(first),low));
}
''')


def check_media_commands(compiler, rust, app):
    for kind, refused in (('audio', {'linux', 'macos', 'windows'}), ('video', {'linux', 'windows'})):
        app.write_text(f'component App:\n  view:\n    {kind} "https://example.org/media"\n')
        for host in ('android', 'ios', 'web', 'linux', 'macos', 'windows'):
            for tool, mode in ((rust, 'check'), (compiler, '--check')):
                if tool:
                    result = subprocess.run([tool, mode, host, app], capture_output=True)
                    assert result.returncode == int(host in refused), (kind, host, result)
            if host in refused:
                subprocess.run([compiler, '--target', host, app], check=True, stdout=subprocess.DEVNULL)

    source = '''component Remote:
  state media = "one"
  state track = 3
  state measured = 0
  state status = ""
  action seek(id: string, seconds: number):
    fastSeek(id, seconds)
  action finish(row: number):
    track = row + 1
  action elapsed(row: number, time: number):
    measured = row + time
  action show(message: string, reason: string):
    status = message + reason
  action reset:
    measured = 0
  view:
    column:
      for item in [track] key=item:
        audio media id="deck" timeupdate=elapsed(item) error=show("failed ") pause=reset() ended=finish(item) testId="speaker"
      button "Seek" press=seek("deck", 12) testId="seek"
      text measured testId="seconds"
      text status testId="status"
'''
    app.write_text(source)
    for tool, mode in ((rust, 'check'), (compiler, '--check')):
        if tool:
            subprocess.run([tool, mode, 'android', app], check=True, stdout=subprocess.DEVNULL)
    header = subprocess.check_output([compiler, '--target', 'android', app])
    assert b'#define EX_PLAYER 1' not in header
    app.with_name('app.h').write_bytes(header)
    run_model(app, br'''
int main(void) {
    ex_init();
    int speaker=find("speaker");
    assert(ex_press(find("seek")) && !strcmp(ex_effect_kind(),"fastSeek"));
    assert(strstr(ex_effect_args(),"\"id\":\"deck\"") && strstr(ex_effect_args(),"\"seconds\":12"));
    ex_effect_pop();
    assert(ex_video_event(speaker,EX_TIMEUPDATE,7,"") && !strcmp(ex_text(find("seconds")),"10"));
    assert(ex_video_event(speaker,EX_MEDIA_ERROR,0,"codec") && !strcmp(ex_text(find("status")),"failed codec"));
    assert(ex_video_event(speaker,EX_PAUSE,0,"") && !strcmp(ex_text(find("seconds")),"0"));
    assert(ex_video_event(speaker,EX_ENDED,0,"") && !strcmp(ex_row_key(speaker),"4"));
    assert(ex_video_event(speaker,EX_TIMEUPDATE,7,"") && !strcmp(ex_text(find("seconds")),"11"));
    int j=0;
    while (j<ex_style_count(speaker) && strcmp(ex_style_key(speaker,j),"playback")) ++j;
    assert(j<ex_style_count(speaker) && !strcmp(ex_style_value(speaker,j),"4"));
}
''')
    for handler, diagnostic in (('elapsed(item, 2)', b'analyze-handler-arity'),
                                ('show("prefix")', b'type-handler-payload')):
        app.write_text(source.replace('elapsed(item)', handler))
        for tool, mode in ((rust, 'check'), (compiler, '--check')):
            if tool:
                bad = subprocess.run([tool, mode, 'android', app], capture_output=True)
                assert bad.returncode == 1 and diagnostic in bad.stdout + bad.stderr, bad


def check_media_providers(compiler, rust, app):
    def compile_source(source):
        app.write_text(source)
        if rust:
            subprocess.run([rust, 'check', 'android', app], check=True, stdout=subprocess.DEVNULL)
        return subprocess.check_output([compiler, '--target', 'android', app], text=True)

    for call in ('playlist()', 'conversationText()', 'listNotes()', 'history("other")'):
        header = compile_source(f'''type Page = {{ hasFocus: bool }}
component App:
  resource focus = exactPage() as shape Page
  resource data = {call} as shape string
  view:
    text data
''')
        assert f'worker_read(0,"{call.partition("(")[0]}"' in header, call
        assert '#define EX_PAGE_FOCUS 1' in header, call
        assert all(f'#define EX_{flag} 1' not in header
                   for flag in ('PLAYER', 'CHAT_HISTORY', 'HISTORY', 'FIELDBOOK')), call

    tracks = '''type Song = { id: string, name: string, title: string, format: string }
type SongList = { tracks: Song[], seed: number }
component App:
  resource music = playlist() as shape SongList else empty()
  view:
    text music.tracks.length
'''
    assert '#define EX_PLAYER 1' in compile_source(tracks)
    for source in (tracks.replace('format: string', 'format: number'),
                   tracks.replace('playlist()', 'playlist(1)')):
        assert 'worker_read(0,"playlist"' in compile_source(source)

    media = tracks.partition('  view:')[0] + '''  state song = "a"
  state cycle = 2
  action again:
    cycle = cycle + 1
  view:
    column:
      for revision in [cycle + 1] key=revision:
        audio song ended=again testId="loop"
      for revision in [cycle] key=revision:
        column:
          video song testId="nested"
      video song testId="plain"
      text (failed(music) ? "bad" : "ok") testId="selection"
'''
    app.with_name('app.h').write_text(compile_source(media))
    run_model(app, br'''
#include <stdio.h>
static const char *playback(int i) {
    for (int j=0;j<ex_style_count(i);++j)
        if (!strcmp(ex_style_key(i,j),"playback")) return ex_style_value(i,j);
    return "(missing)";
}
static int accepted(const char *name, const char *seed) {
    char document[512];
    int size=snprintf(document,sizeof document,
        "{\"tracks\":[{\"id\":\"a\",\"title\":\"song\",\"format\":\"MP3\",\"name\":\"%s\"}],\"seed\":%s}",name,seed);
    assert(size>0 && (size_t)size<sizeof document && ex_open_document(document,size));
    return !strcmp(ex_text(find("selection")),"ok");
}
int main(void) {
    ex_init();
    assert(accepted("a.mp3","4294967295") && accepted("","0"));
    assert(!accepted("a.mp3","2.5") && !accepted("../a.mp3","1"));
    assert(!accepted("a.mp3 ","1") && !accepted("a\\u007f.mp3","1"));
    int loop=find("loop"), nested=find("nested"), plain=find("plain");
    assert(!strcmp(playback(loop),"3") && !strcmp(playback(nested),"2") && !*playback(plain));
    assert(ex_video_event(loop,EX_ENDED,0,""));
    assert(!strcmp(playback(loop),"4") && !strcmp(playback(nested),"3") && !*playback(plain));
}
''')

    history = '''type Entry = { number: number, author: string, body: string, bytes: number, preview: string, images: string[] }
type Log = { error: string, messages: Entry[] }
component App:
  resource source = conversationText() as shape string
  resource rows = history(source) when !failed(source) as shape Log else empty()
  view:
    text rows.error
'''
    assert '#define EX_CHAT_HISTORY 1' in compile_source(history)
    for source in (history.replace('history(source)', 'history("other")'),
                   history.replace('images: string[]', 'images: string')):
        header = compile_source(source)
        assert '#define EX_CHAT_HISTORY 1' not in header
        assert '"conversationText"' in header and '"history"' in header

    notes = '''type Page = { hasFocus: bool }
type Entry = { id: number, revision: number, title: string, body: string, folder: string, tags: string, pinned: bool, done: bool }
type Shelf = { rows: Entry[], detail: Entry, total: number, page: number, lastPage: number, counts: number[], generation: number }
component App:
  state groupKey = "all"
  state searchKey = ""
  state offset = 0
  state highlight = 0
  state scratch: Entry? = none
  state revision = 0
  state accepted = 0
  resource focus = exactPage() as shape Page
  resource entries = listNotes(groupKey, searchKey, offset, highlight) as shape Shelf else empty()
  mutation saved as shape bool
  mutation cleared as shape bool then resetEditor
  action update(item: Entry):
    scratch = some(item)
    revision = revision + 1
    send saved = checkpointDraft(item)
  action clearEditor:
    send cleared = discardDraft()
  action resetEditor:
    scratch = none
    accepted = revision
  view:
    column:
      text (match scratch { case some(e) => e.title, case none => "empty" }) testId="title"
      button "Discard" press=clearEditor testId="discard"
'''
    header = compile_source(notes)
    assert '#define EX_FIELDBOOK 1' in header
    app.with_name('app.h').write_text(header)
    run_model(app, br'''
int main(void) {
    const char saved[]="{\"generation\":0,\"notes\":[],\"draft\":{\"id\":0,\"revision\":0,"
        "\"title\":\"Restored\",\"body\":\"\",\"folder\":\"inbox\",\"tags\":\"\",\"pinned\":false,\"done\":false}}";
    ex_init();
    assert(ex_book_restore(saved, sizeof saved-1) && ex_book_dirty());
    assert(!strcmp(ex_text(find("title")),"Restored"));
    assert(ex_press(find("discard")) && !ex_book_dirty());
    assert(!strcmp(ex_text(find("title")),"empty"));
}
''')
    extra = notes.replace('state accepted = 0', 'state accepted = 0\n  state copyRevision = 0')
    app.write_text(extra.replace('    accepted = revision', '    accepted = revision\n    copyRevision = revision'))
    invalid = subprocess.run([compiler, '--target', 'android', app], capture_output=True)
    assert invalid.returncode == 1 and b'ambiguous discardDraft counters' in invalid.stderr, invalid
    notes = notes.partition('  mutation ')[0] + '  view:\n    text entries.total\n'
    for source in (notes.replace('pinned: bool', 'pinned: number'),
                   notes.replace('offset, highlight', 'offset, 0')):
        assert 'worker_read(0,"listNotes"' in compile_source(source)

    messages = '''type Letter = { id: string, sender: string, body: string, meta: string, outgoing: bool }
type Batch = {
  rows: Letter[],
  materialized: number,
  revision: number,
  changed: number,
  bodyBytes: number,
  earlier: string,
  later: string,
  hasEarlier: bool,
  hasLater: bool,
}
component App:
  state cursor: string? = none
  resource page = history(100, 1, 8, "", 0, false, cursor) as shape Batch else empty()
  view:
    text page.changed
'''
    assert '#define EX_HISTORY 1' in compile_source(messages)
    assert 'worker_read(0,"history"' in compile_source(messages.replace('meta: string', 'meta: bool'))


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Checks","id":"dev.exact.checks"}}')
    for code, source in cases():
        app.write_text(source)
        # The Android host refuses these operations even with a valid schema.
        # --target allows host extensions but still validates their projections.
        host_error = next((f'resource.{op}' for op in ('exactMIDI', 'exactTransport')
                           if op + '(' in source), None)
        if rust:
            ref = subprocess.run([rust, 'check', 'android', app], capture_output=True)
            expected = host_error or code
            assert ref.returncode == int(bool(expected)), (source, ref)
            if expected:
                assert expected.encode() in ref.stdout + ref.stderr, (source, ref)
        for mode in ('--check', '--target'):
            result = subprocess.run([compiler, mode, 'android', app],
                                    stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            expected = f'[{code}]' if code else host_error if mode == '--check' else None
            assert result.returncode == int(bool(expected)), (source, result)
            if expected:
                assert expected.encode() in result.stderr, (source, result)
    check_document_providers(compiler, rust, app)
    check_file_names(compiler, rust, app)
    check_media_providers(compiler, rust, app)
    check_media_commands(compiler, rust, app)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        process_identity(args.compiler.resolve(), Path(tmp))
        test(args.compiler.resolve(), args.rust, Path(tmp))
        check_post_stream(args.compiler.resolve(), Path(tmp))
