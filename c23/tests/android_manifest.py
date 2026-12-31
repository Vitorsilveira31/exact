"""Check the APK manifest rule without an Android SDK or a shared app header."""

from pathlib import Path
import os
from shutil import copy
import subprocess
from tempfile import TemporaryDirectory
from xml.etree import ElementTree


ANDROID = '{http://schemas.android.com/apk/res/android}'
NAME = ANDROID + 'name'


def manifest(work, features, permissions=(), *, custom=False):
    header = work / 'build/app.h'
    header.write_text(''.join(f'#define EX_{feature} 1\n' for feature in features))
    source = work / 'ExactApplication.java' if custom else ''
    # Reproduce a Contract switch within one second on hosts with coarse Make timestamps.
    target = work / 'build/android/AndroidManifest.xml'
    if target.exists():
        os.utime(header, ns=(target.stat().st_atime_ns, target.stat().st_mtime_ns))
    subprocess.run(['make', '-s', f'APPLICATION_SOURCE={source}', '../build/android/AndroidManifest.xml'],
                   cwd=work / 'android', check=True)
    root = ElementTree.parse(target)
    actual = [tag.get(NAME) for tag in root.findall('uses-permission')]
    expected = ['android.permission.' + name for name in permissions]
    assert sorted(actual) == sorted(expected), (features, actual, expected)
    app = root.find('application')
    assert app.get(NAME) == ('dev.exact.c23.ExactApplication' if custom else None)
    assert app.find('activity').get(NAME) == '.Main'
    return root


def check(work):
    (work / 'android').mkdir()
    (work / 'build').mkdir()
    (work / 'ExactApplication.java').touch()
    for name in ('Makefile', 'AndroidManifest.xml', 'manifest.awk'):
        copy(Path('android') / name, work / 'android')
    plain = manifest(work, [])
    assert plain.find('uses-feature') is None
    assert plain.find('application/receiver') is None
    assert len(plain.findall('application/activity/intent-filter')) == 1
    for flag in ('HTTP_SOURCES', 'REMOTE_VIDEO', 'STREAMS', 'STORM', 'MAP', 'LIVE_SOCKET', 'SENTRY', 'VIEWER'):
        manifest(work, [flag], ['INTERNET'])
    for flag in ('STOCK', 'FRAME'):
        camera = manifest(work, [flag], ['CAMERA']).find('uses-feature')
        assert camera.get(NAME) == 'android.hardware.camera'
        assert camera.get(ANDROID + 'required') == 'false'
    location = ['ACCESS_COARSE_LOCATION', 'ACCESS_FINE_LOCATION']
    manifest(work, ['GEO'], location)
    manifest(work, ['ACTIVITIES'], ['POST_NOTIFICATIONS'])
    for flags in (['FENCES'], ['FENCES', 'ACTIVITIES']):
        root = manifest(work, flags, location + ['ACCESS_BACKGROUND_LOCATION', 'POST_NOTIFICATIONS'])
        receiver = root.find('application/receiver')
        assert receiver.get(NAME) == '.Fences' and receiver.get(ANDROID + 'exported') == 'false'
    manifest(work, ['CONTACTS'], ['READ_CONTACTS', 'READ_CALENDAR', 'WRITE_CALENDAR'])
    sheet = manifest(work, ['SHEET'], custom=True)
    _, view = sheet.findall('application/activity/intent-filter')
    assert view.find('action').get(NAME) == 'android.intent.action.VIEW'
    assert view.find('category').get(NAME) == 'android.intent.category.DEFAULT'
    assert [(tag.get(ANDROID + 'scheme'), tag.get(ANDROID + 'mimeType')) for tag in view.findall('data')] == [
        ('content', 'text/csv'), ('content', 'text/tab-separated-values')]


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        check(Path(tmp))
