"""Check command arguments and calls against the upstream negative corpus."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from rejections import fixtures


def test(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Commands","id":"dev.exact.commands"}}')
    corpus = list(fixtures())

    def sample(code, token=''):
        return next(source for name, source in corpus if name == code and token in source)

    def check(source, diagnostic='', hosts=('web', 'linux', 'android'), *, reference=True):
        for host in hosts:
            app.write_text(source)
            if rust and reference:
                ref = subprocess.run([rust, 'check', host, app], capture_output=True)
                assert ref.returncode == int(bool(diagnostic)), (source, ref)
                assert diagnostic.encode() in ref.stdout + ref.stderr, ref
            result = subprocess.run([compiler, '--check', host, app], capture_output=True)
            assert result.returncode == int(bool(diagnostic)), (source, result)
            assert not result.stdout and diagnostic.encode() in result.stderr, result

    buzz = sample('type-haptic')
    check(buzz, 'type-haptic')
    check(buzz.replace('"heavy"', '"impact-heavy"'))
    check(buzz.replace('big ?', 'big ? "selection" : big ?'), 'type-haptic')
    check(buzz.replace('big ? "heavy" : "impact-light"',
                       'match some("x") { case some(x) => x, case none => "heavy" }'), 'type-haptic')
    check(buzz.replace('big ?', '"one" == "two" ?').replace('"heavy"', '"success"'))
    absent = sample('type-sound-undeclared')
    check(absent, 'type-sound-undeclared')
    play = sample('type-play-sound', 'playbackRate=5')
    for arg in ('playbackRate=5', 'playbackRate=0.24', 'gain=-0.1', 'pan=1.001'):
        check(play.replace('playbackRate=5', arg), 'type-play-sound')
    for arg in ('playbackRate=0.25, gain=0, pan=-1', 'playbackRate=4, gain=1, pan=1',
                'gain=2 - 1'):
        check(play.replace('playbackRate=5', arg), hosts=('android',))
    midi = sample('type-send-midi')
    for data in ('144, 60, 100, 62, 100', '', '192', '240', '253', '144, 128, 7',
                 '144, 60, 0.5', '256'):
        check(midi.replace('144, 60, 100, 62, 100', data), 'type-send-midi')
    # MIDI dispatch needs a device grant. Only check the accepted C23 syntax here.
    check(midi.replace('144, 60, 100, 62, 100', '192, 3, 248, 144, 60, 100'), reference=False)
    check(midi.replace('62, 100', '62, 50 + 50'), reference=False)
    ambiguous = sample('syntax-call-ambiguous')
    check(ambiguous, 'syntax-call-ambiguous')
    check(ambiguous.replace('    setScheme(s)\n', ''))
    wrapper = ambiguous.replace('action setScheme', 'action choose').replace('press=setScheme', 'press=choose')
    check(wrapper)
    check(wrapper.replace('  view:', '  action setScheme(v: string):\n    scheme = v\n  view:'),
          'syntax-call-ambiguous')
    child = """component App:
  state scheme = "light"
  action choose(s: string):
    scheme = s
  view:
    Child(setScheme=choose)
component Child:
  props:
    setScheme: action
  action go:
    setScheme("dark")
  view:
    button "Go" press=go
"""
    check(child, 'syntax-call-ambiguous')
    for callback in ('pick', 'send', 'refresh', 'let'):
        check(child.replace('setScheme', callback))
    check("""component App:
  state focus = "idle"
  state close = false
  state send = 0
  state refresh = false
  state let = "idle"
  action update:
    let label = "ready"
    focus = label
    close=true
    send = send + 1
    refresh = true
    let = label
  view:
    button focus press=update
""")
    collection = Path(__file__).resolve().parents[2] / 'contract/corpus/origin-collection.contract'
    notes = collection.read_text()
    check(notes.replace('draft', 'write'), hosts=('linux',))
    notes = notes.replace('typeTitle', 'write').replace('  action save(', '    write("")\n  action save(')
    check(notes, hosts=('linux',))
    sends = sample('analyze-send-twice')
    # The undeclared worker in this fixture is available only on Android.
    check(sends, 'analyze-send-twice', ('android',))
    check(sends.replace('    save()\n    save()', '    if true:\n      save()\n    save()'),
          'analyze-send-twice', ('android',))
    check(sends.replace('    save()\n    save()', '    if true:\n      save()\n    else:\n      save()'),
          hosts=('android',))
    jump = """component App:
  action jump:
    openWindow("/desk", reuse=false)
  view:
    button "Open" press=jump
"""
    check(jump, 'type-open-window')
    routed = 'routes nav:\n  home "/"\n  desk "/desk"\n' + jump
    check(routed.replace('"/desk",', '"/missing",'), 'route-no-match')
    check(routed.replace('reuse=false', 'reuse=42'), 'type-open-window')
    default_window = routed.replace('"/desk", reuse=false', 'path("desk")')
    check(default_window)
    check(default_window.replace('desk "/desk"', 'desk "/desk" window=single'))
    check(routed.replace('"/desk", reuse=false', 'reuse=true, "/desk"'))
    check(routed, 'Windows does not run the command', ('windows',))
    post = """component App:
  action ping:
    postMessage("newest", "terminal")
  view:
    column:
      button "Ping" press=ping testId="terminal"
"""
    check(post, 'type-post-message')
    canvas = 'canvas surface=terminal(name="log", work="lines") width=180 height=80 aria-label="Log"\n'
    panel = post + '      ' + canvas
    manifest = app.with_suffix('.json')
    config = json.loads(manifest.read_text())
    for name in ('terminal', 'console'):
        config['surfaces'] = {name: 'terminal_view::Terminal'}
        manifest.write_text(json.dumps(config))
        check(post.replace('terminal', name), 'type-post-message', ('macos',))
        screen = panel.replace('terminal', name)
        check(screen, hosts=('macos', 'linux', 'web'))
        check('component App:\n  view:\n    ' + canvas.replace('terminal', name), hosts=('macos',))
        check(screen.replace('action ping:', 'state cmd = "newest"\n  action ping:')
              .replace('postMessage("newest"', 'postMessage(cmd'), hosts=('macos',))
        check(screen.replace('"newest"', '42'), 'type-post-message', ('macos',))
    config['surfaces'] = {'console': 'terminal_view::Terminal', 'terminal': 'custom_view::Console'}
    manifest.write_text(json.dumps(config))
    mixed = panel.replace('terminal', 'console') + '      canvas surface=terminal() width=80 height=80\n'
    check(mixed, 'contract-module-target-unsupported', ('macos',), reference=False)
    config['surfaces'] = {'terminal': 'custom_view::Console'}
    manifest.write_text(json.dumps(config))
    check(panel, 'contract-module-target-unsupported', ('macos',), reference=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        test(args.compiler, args.rust, Path(tmp))
