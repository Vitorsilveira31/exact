"""Verify a Debian account package without installing it or registering its URI scheme."""
import argparse
from configparser import ConfigParser
from email.parser import Parser
from io import BytesIO
from pathlib import Path
import re
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory


builder = Path(__file__).resolve().parents[1] / 'desktop/package-account.py'


def contents(archive, part):
    data = subprocess.check_output(['dpkg-deb', part, archive])
    files = {}
    with tarfile.open(fileobj=BytesIO(data)) as stream:
        for entry in stream:
            assert entry.uid == entry.gid == 0 and not entry.mode & 0o022
            if entry.isdir():
                continue
            assert entry.isfile()
            name = entry.name.removeprefix('./')
            assert name not in files
            files[name] = entry.mode, stream.extractfile(entry).read()
    return files


def check(header, program, work):
    def build(name, config=header, valid=True, umask=0o077):
        output = work / name
        result = subprocess.run([sys.executable, '-B', builder, config, program, output],
                                umask=umask, capture_output=True)
        assert (result.returncode == 0) == valid and output.exists() == valid, (name, result.stderr)
        return output

    archive = build('first.deb')
    assert archive.read_bytes() == build('second.deb', umask=0o022).read_bytes()
    control = contents(archive, '--ctrl-tarfile')
    assert set(control) == {'control'}
    info = Parser().parsestr(control['control'][1].decode())
    app = re.search(r'^#define EX_ORIGIN_APP "([^"]+)"$', header.read_text(), re.MULTILINE)[1]
    assert info['Package'] == app + '-c23' and info['Conflicts'] == app
    assert info['Architecture'] == subprocess.check_output(['dpkg', '--print-architecture'], text=True).strip()
    for dep in ('libgtk-3-0t64', 'libcurl4t64', 'libsecret-1-0', 'libsodium23', 'desktop-file-utils'):
        assert dep in info['Depends']
    files = contents(archive, '--fsys-tarfile')
    exe, menu = f'usr/lib/{app}/app', f'usr/share/applications/{app}.desktop'
    assert set(files) == {exe, menu}
    assert files[exe] == (0o555, program.read_bytes()) and files[menu][0] == 0o644
    desktop = ConfigParser(interpolation=None)
    desktop.read_string(files[menu][1].decode())
    entry = desktop['Desktop Entry']
    assert entry['Exec'] == f'/{exe} %u' and entry['MimeType'] == f'x-scheme-handler/{app};'
    assert not entry.getboolean('DBusActivatable') and not entry.getboolean('Terminal')

    copy = work / 'app.h'
    original = header.read_text()
    for key, text in [('EX_ACCOUNT', '0'), ('EX_ORIGIN_APP', '"../unsafe"'),
                      ('EX_ACCOUNT_CALLBACK', '"wrong"'), ('EX_APP_NAME', '"\\101\\012\\102"'),
                      ('EX_APP_NAME', '"\\101\\134\\102"'), ('EX_APP_NAME', '"\\377"')]:
        modified = re.sub(rf'^#define {key} .*$', lambda _: f'#define {key} {text}', original, flags=re.MULTILINE)
        copy.write_text(modified)
        build('refused.deb', copy, valid=False)
    name = 'Café de São Paulo'
    encoded = ''.join(f'\\{byte:03o}' for byte in name.encode())
    copy.write_text(re.sub(r'^#define EX_APP_NAME .*$', lambda _: f'#define EX_APP_NAME "{encoded}"',
                           original, flags=re.MULTILINE))
    unicode_files = contents(build('name.deb', copy), '--fsys-tarfile')
    assert f'Name={name}\n'.encode() in unicode_files[menu][1]
    print(f'{app} reproducible Debian package passed permissions, dependencies and callback checks')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('header', type=Path)
parser.add_argument('program', type=Path)
args = parser.parse_args()
with TemporaryDirectory() as tmp:
    check(args.header.resolve(), args.program.resolve(), Path(tmp))
