"""Check account manifest admission and credential isolation without network or sign-in."""
import argparse
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
fixture = root.parent / 'apps/notes/release'
source = (fixture / 'app.contract').read_text()
manifest = json.loads((fixture / 'app.json').read_text())
issuer = manifest['auth']['issuer']
header = 'header "Authorization" "Bearer {secret:auth.access_token}"'


def auth(**updates):
    return {**manifest, 'auth': {**manifest['auth'], **updates}}


def variants():
    yield 'original', source, manifest, True
    public = json.loads(json.dumps(manifest).replace(issuer, 'http://127.0.0.1:32101'))
    public['auth'].update(clientId='client "B" 世界', scopes=['openid', 'profile', '读'], secret='profile.token')
    yield 'different issuer and client', source.replace(issuer, public['auth']['issuer']).replace(
        'auth.access_token', 'profile.token'), public, True
    yield 'missing auth', source, {k: v for k, v in manifest.items() if k != 'auth'}, False
    for name, updates in [
        ('auth kind', {'kind': 'invalid'}),
        ('alternate token endpoint', {'tokenEndpoint': issuer + '/token'}),
        ('alternate authorization origin', {'authorizationEndpoint': 'http://127.0.0.1:8788/oauth/authorize'}),
        ('alternate callback', {'callback': 'com.exact.other:/oauth'}),
        ('alternate callback path', {'callback': manifest['app']['id'] + ':/other'}),
        ('unbound secret', {'secret': 'wrong.key'}),
        ('unknown auth member', {'extra': True}),
        ('empty scopes', {'scopes': []}),
        ('scope whitespace', {'scopes': ['read books']}),
        ('scope unicode whitespace', {'scopes': ['a\u00a0b']}),
        ('scope wrong type', {'scopes': [1]}),
        ('no client', {'clientId': '  '}),
        ('client control', {'clientId': 'bad\nclient'}),
        ('user info endpoint', {'userInfoEndpoint': issuer + '/api/me'}),
    ]:
        yield name, source, auth(**updates), False
    for bad in ['.private', 'a' * 65, 'Auth.Token']:
        yield 'invalid secret name', source.replace('auth.access_token', bad), auth(secret=bad), False
    for bad in ['http://localhost:8787', 'http://127.0.0.1:0', 'http://127.0.0.1:080',
                'http://127.0.0.1:65536', issuer + '/', issuer + '/other', 'http://127.0.0.2:8787']:
        yield 'issuer ' + bad, source.replace(issuer, bad), json.loads(json.dumps(manifest).replace(issuer, bad)), False
    for name, before, after in [
        ('profile port', issuer, 'http://127.0.0.1:8788'),
        ('profile path', '/api/me', '/api/who'),
        ('profile query', '/api/me', '/api/me?name=anonymized'),
        ('profile secret in address', '/api/me', '/api/me?name={secret:auth.access_token}'),
        ('no bearer', header, ''),
        ('wrong binding', header, header.replace('auth.access_token', 'unbound')),
        ('wrong scheme', header, header.replace('Bearer ', 'Basic ')),
        ('wrong header', header, header.replace('Authorization', 'X-Profile')),
        ('extra header', header, header + '\n  header "Accept" "application/json"'),
        ('double bearer', header, header + '\n  ' + header),
        ('post', header, header + '\n  method "POST"\n  body json'),
        ('no partition', '  partition account keep-sealed\n', ''),
    ]:
        assert source.count(before) == 1, before
        yield name, source.replace(before, after), manifest, False
    no_profile = source[:source.index("source whoAmI")] + source[source.index("collection notes:"):]
    no_profile = ''.join(line for line in no_profile.splitlines(keepends=True)
                         if not any(t in line for t in ('resource profile', 'current(profile)', 'Profile ${profile.subject}')))
    yield 'no profile source', no_profile, manifest, True
    for extra in ['', '\n  ' + header]:
        fetch = 'source other() -> Profile:\n  url "https://other.example/api"' + extra + '\n\n'
        body = source.replace('collection notes:', fetch + 'collection notes:')
        value = '  resource copy = other() as shape Profile else empty(subject="")\n'
        body = body.replace('  resource wall', value + '  resource wall')
        body = body.replace('        text `Signed', '        text copy.subject\n        text `Signed')
        yield 'second request' + (' with bearer' if extra else ''), body, manifest, False
    for bad in ['com.exact.Other', 'invalid', 'com..exact', 'com.exact.bad-']:
        body = json.loads(json.dumps(manifest).replace(manifest['app']['id'], bad))
        yield 'bad app id ' + bad, source, body, False
    yield 'alternate case header', source.replace('Authorization', 'authorization'), manifest, False
    yield 'header extra text', source.replace('auth.access_token}', 'auth.access_token} x'), manifest, False
    yield 'bad profile URL escaping', source.replace('/api/me', '/api/%6de'), manifest, False
    yield 'profile outside issuer', source.replace(issuer, 'https://notes.example'), manifest, False
    yield 'incorrect path', source.replace('/api/me', '/oauth/authorize/../api/me'), manifest, False
    yield 'issuer cross-authority', source, json.loads(json.dumps(manifest).replace(issuer, 'http://127.0.0.1:8788')), False
    yield 'no credential header', source.replace(header, 'header "Accept" "application/json"'), manifest, False



def compiled_public_settings(output, config, profile):
    # Contract strings are C literals with octal escapes for UTF-8 bytes.
    decoded = re.sub(rb'\\([0-7]{3})', lambda m: bytes([int(m[1], 8)]), output)
    settings = config['auth']
    assert b'#define EX_ACCOUNT 1\n' in output
    assert (b'#define EX_ACCOUNT_PROFILE 1\n' in output) == profile
    for field, value in [('ISSUER', settings['issuer']), ('CLIENT', settings['clientId']),
                         ('SCOPES', ' '.join(settings['scopes'])), ('CALLBACK', settings['callback'])]:
        assert f'#define EX_ACCOUNT_{field} "{value}"\n'.encode() in decoded, field
    for forbidden in ['Authorization', '{secret:', settings['secret'], '/api/me', 'EX_HTTP_HEADERS', 'EX_HTTP_SOURCES']:
        assert forbidden.encode() not in decoded, forbidden


def test(work, compiler, rust, outcomes):
    app = work / 'app.contract'
    config = work / 'app.json'

    def check(name, body, meta, accepted, compare=True):
        app.write_text(body)
        config.write_text(meta if isinstance(meta, str) else json.dumps(meta))
        if compare and rust:
            ref = subprocess.run([rust, 'check', 'linux', app], cwd=work, capture_output=True)
            assert ref.returncode == int(not accepted), (name, ref.stderr)
        result = subprocess.run([compiler, '--target', 'linux', app], capture_output=True)
        assert result.returncode == int(not accepted), (name, result.stderr)
        if accepted:
            compiled_public_settings(result.stdout, meta, 'source whoAmI' in body)
            return result.stdout
        else:
            assert not result.stdout, name

    cases = list(variants())
    for case in cases:
        check(*case)

    # The upstream screen does not render AuthOutcome. Exercise those public
    # fields through a temporary view, keeping the real app untouched.
    details = source.replace('    column gap=8:\n', '''    column gap=8:
      text match signInAttempt { case some(r) => r.code, case none => "" }
      text match signOutAttempt { case some(r) => r.code, case none => "" }
      text match signInAttempt { case some(r) => r.message, case none => "" }
''', 1)
    header_data = check('render outcomes', details, manifest, True)
    if outcomes:
        outcomes.write_bytes(header_data)

    # The C host currently admits a direct loopback PKCE profile only.
    password = root.parent / 'contract/tests/fixtures/account/password-auth.json'
    check('password', source, {**manifest, 'auth': json.loads(password.read_text())}, False, False)
    https = 'https://notes.example'
    check('HTTPS issuer', source.replace(issuer, https),
          json.loads(json.dumps(manifest).replace(issuer, https)), False, False)
    check('nested profile', source.replace(header, header + '\n  pointer "/profile"'), manifest, False, False)
    duplicate = json.dumps(manifest).replace('"auth":', '"auth": {}, "auth":')
    check('duplicate auth', source, duplicate, False, False)
    print(f'Linux account manifest passed {len(cases)+1} shared cases and 4 C23 restrictions')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('compiler', type=Path)
parser.add_argument('--outcomes', type=Path)
parser.add_argument('--rust', type=Path, help='check the shared cases with Exact on Linux')
args = parser.parse_args()
with TemporaryDirectory() as tmp:
    test(Path(tmp), args.compiler.resolve(), args.rust.resolve() if args.rust else None, args.outcomes)
