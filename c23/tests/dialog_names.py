"""Web requires a dialog name. The native targets leave that check to the host."""
from pathlib import Path
from subprocess import run, PIPE, DEVNULL
from sys import argv
from tempfile import TemporaryDirectory


def check(source, named, target='web'):
    result = run([argv[1], '--target', target, source], stdout=DEVNULL, stderr=PIPE, text=True)
    if named or target != 'web':
        assert result.returncode == 0, (source, result.stderr)
    else:
        assert result.returncode == 1 and 'lower-dialog-unnamed' in result.stderr, (source, result.stderr)


fixtures = Path('../engine/api/tests/completions')
for name in ['dialog-invoker', 'dialog-reveal-unmount', 'dialogs']:
    check(fixtures / (name + '.contract'), False)

with TemporaryDirectory() as directory:
    app = Path(directory) / 'app.contract'
    for tag, named in [
        ('dialog', False),
        ('dialog aria-label="" title="  "', False),
        ('dialog aria-labelledby="\u2003"', False),
        ('dialog aria-label="Title"', True),
        ('dialog aria-label="" title="Title"', True),
        ('dialog aria-labelledby="title"', True),
        ('dialog aria-label=label', True),
        ('column role="dialog"', False),
        ('column role="ALERTDIALOG"', False),
        ('column role="group dialog"', True),
        ('column role="future-role dialog"', False),
        ('column role="alertdialog" title="Title"', True),
    ]:
        app.write_text(f'component App:\n  state label = ""\n  view:\n    {tag}:\n      text "Title" id="title"\n')
        check(app, named)
        check(app, named, 'linux')

    for title, layout, named in [
        ('"Remove item?"', '', True),
        ('"  "', '', False),
        ('label', '', False),
        ('"Remove item?"', ' gap=0', False),
        ('"Remove item?"', ' gap=10', False),
        ('"Remove item?"', ' align-items="center"', False),
        ('"Remove item?" width=40', '', False),
    ]:
        app.write_text(f'''component App:
  state label = "Remove item?"
  view:
    dialog id="confirm" role="alertdialog"{layout}:
      text {title}
      button "Cancel" commandfor="confirm" command="close"
''')
        check(app, named)
print('Dialog names, role fallbacks and alert titles passed')
