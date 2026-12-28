"""Package a native Debian 13 GTK account build, without executing or installing it."""
import argparse
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def identity(header):
    text = header.read_text(encoding='utf-8')

    def macro(key):
        values = re.findall(rf'^#define {key} (.+)$', text, re.MULTILINE)
        if len(values) != 1:
            raise ValueError(f'expected a single {key} in the generated app.h')
        return values[0]

    def literal(key):
        # data_string encodes every UTF-8 byte using three octal digits.
        value = macro(key)
        if not re.fullmatch(r'"(?:\\[0-3][0-7]{2})+"', value):
            raise ValueError(f'invalid generated literal for {key}')
        return bytes(int(digits, 8) for digits in value[1:-1].split('\\')[1:]).decode('utf-8')

    if macro('EX_ACCOUNT') != '1' or macro('EX_ORIGIN') != '1':
        raise ValueError('expected a Linux account collection')
    label = r'[a-z](?:[a-z0-9-]*[a-z0-9])?'
    match = re.fullmatch(rf'"({label}(?:\.{label})+)"', macro('EX_ORIGIN_APP'))
    if not match or len(match[1]) > 120:
        raise ValueError('expected a lowercase dotted application ID')
    app = match[1]
    if literal('EX_ACCOUNT_CALLBACK') != app + ':/oauth':
        raise ValueError('callback and application ID disagree')
    name = literal('EX_APP_NAME')
    if not name.isprintable() or name != name.strip() or '\\' in name:
        raise ValueError('expected a single printable application name without backslashes')
    return app, name


def package(header, program, output):
    app, name = identity(header)
    command = f'/usr/lib/{app}/app %u'
    archive = output.absolute()
    if archive.suffix != '.deb' or archive.resolve() in (program.resolve(), header.resolve()):
        raise ValueError('choose a separate .deb output file')
    if not program.is_file() or not os.access(program, os.X_OK):
        raise ValueError('expected an executable product build')
    binary = program.read_bytes()
    # The test driver omits the installed-handler check. Reject that build
    # and accidental header/binary mismatches; inputs are still trusted.
    if not binary.startswith(b'\x7fELF') or command.encode() + b'\0' not in binary:
        raise ValueError('expected the matching production Linux account executable')
    package_id = app + '-c23'
    env = dict(os.environ, LC_ALL='C')
    env.pop('LD_LIBRARY_PATH', None)  # Resolve Debian runtime libraries, not the build sysroot.
    epoch = int(env.setdefault('SOURCE_DATE_EPOCH', '946684800'))
    arch = subprocess.check_output(['dpkg', '--print-architecture'], env=env, text=True).strip()
    with TemporaryDirectory(dir=archive.parent) as folder:
        work = Path(folder)
        stage = work / 'debian' / package_id
        control = stage / 'DEBIAN/control'
        executable = stage / f'usr/lib/{app}/app'
        desktop = stage / f'usr/share/applications/{app}.desktop'
        for path in (control, executable, desktop):
            path.parent.mkdir(parents=True, exist_ok=True)
        executable.write_bytes(binary)
        executable.chmod(0o555)
        desktop.write_text(f'[Desktop Entry]\nType=Application\nName={name}\nExec={command}\n'
                           f'MimeType=x-scheme-handler/{app};\nDBusActivatable=false\n'
                           'Terminal=false\nCategories=Utility;\n', encoding='utf-8')
        subprocess.run(['desktop-file-validate', desktop], check=True, env=env)

        # Resolve the actual ELF imports on the native build host. The
        # credential store and encryption library are loaded by GModule.
        (work / 'debian/control').write_text(
            f'Source: {package_id}\n\nPackage: {package_id}\nArchitecture: any\nDescription: {name}\n',
            encoding='utf-8')
        metadata = subprocess.check_output(['dpkg-shlibdeps', '-O', executable.relative_to(work)],
                                           cwd=work, env=env, text=True)
        deps = dict(line.split('=', 1) for line in metadata.splitlines()).get('shlibs:Depends', '')
        if 'libgtk-3-0t64 ' not in deps or 'libcurl4t64 ' not in deps:
            raise ValueError('expected Debian trixie GTK 3 and libcurl dependencies')
        # Rust's package uses the bare app ID and owns the same two paths.
        control.write_text(f'Package: {package_id}\nVersion: 0+local1\nArchitecture: {arch}\n'
                           'Maintainer: Local Exact C23 build <root@localhost>\n'
                           f'Conflicts: {app}\nDepends: {deps}, libsecret-1-0, libsodium23, '
                           f'desktop-file-utils, libglib2.0-bin\nDescription: {name} (Exact C23)\n',
                           encoding='utf-8')
        for path in [stage, *stage.rglob('*')]:
            if path != executable:
                path.chmod(0o755 if path.is_dir() else 0o644)
            os.utime(path, (epoch, epoch))
        result = work / 'account.deb'
        subprocess.run(['dpkg-deb', '--build', '--root-owner-group', '-Zgzip', '-z9', stage, result],
                       check=True, env=env, stdout=subprocess.DEVNULL)
        result.chmod(0o644)
        result.replace(archive)
    print(f'{archive} ({package_id}, conflicts with {app})')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('header', type=Path)
    parser.add_argument('program', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    try:
        package(args.header, args.program, args.output)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))
