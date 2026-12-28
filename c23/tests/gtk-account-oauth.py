"""Exercise the GTK worker against an in-process OAuth issuer. No browser or secrets service."""
from base64 import urlsafe_b64encode
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
from tempfile import TemporaryDirectory
from threading import Thread
from time import sleep
from urllib.parse import parse_qs, urlsplit

root = Path(__file__).resolve().parents[1]
callback = 'com.example.book:/oauth'
client = 'public client+1'
profile = {'subject': 'alice', 'name': 'Alice'}


class Fixture(ThreadingHTTPServer):
    def handle_error(self, request, client_address):
        # Any extra request (including an accidentally followed redirect)
        # must fail the test even when the caller expected an HTTP failure.
        self.unexpected = True


class Provider(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_POST(self):
        form = parse_qs(self.rfile.read(int(self.headers['Content-Length'])).decode(), strict_parsing=True)
        assert self.path == '/oauth/token' and self.headers.get('Authorization') is None
        assert self.headers.get_content_type() == 'application/x-www-form-urlencoded'
        if form.get('grant_type') == ['authorization_code']:
            verifier, = form.pop('code_verifier')
            assert re.fullmatch(r'[-_A-Za-z0-9]{43}', verifier)
            challenge = urlsafe_b64encode(sha256(verifier.encode()).digest()).decode().rstrip('=')
            assert challenge == self.server.challenge
            assert form == {'client_id': [client], 'redirect_uri': [callback],
                            'grant_type': ['authorization_code'], 'code': ['grant+=&']}
            self.reply('exchange')
        else:
            assert form == {'grant_type': ['refresh_token'], 'client_id': [client],
                            'refresh_token': ['test-refresh+=&']}
            self.reply('refresh')

    def do_GET(self):
        assert self.path == '/api/me'
        bearer = self.headers['Authorization']
        assert bearer in ('Bearer test-first', 'Bearer test-next')
        self.reply('profile' if bearer.endswith('first') else 'retry')

    def reply(self, expected):
        assert self.headers['Host'] == self.server.authority
        assert self.server.replies and self.server.replies[0][0] == expected
        _, status, result = self.server.replies.pop(0)
        if result == 'stall':
            # The client must return before its five-second test timeout.
            sleep(8)
            return
        raw = result if isinstance(result, bytes) else json.dumps(result, separators=(',', ':')).encode()
        self.send_response(status)
        if status == 302:
            self.send_header('Location', f'http://{self.server.authority}/forbidden')
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)


def suite(exe, server):
    authority = server.authority = f'127.0.0.1:{server.server_port}'
    issuer = f'http://{authority}'
    env = dict(os.environ, G_DEBUG='fatal-criticals', http_proxy='http://127.0.0.1:1',
               ALL_PROXY='http://127.0.0.1:1', NO_PROXY='', no_proxy='')
    for bad in ('https://example.invalid', 'http://localhost:13', 'http://127.0.0.1:0',
                'http://127.0.0.1:65536', 'http://127.0.0.1:0123', issuer + '/x', issuer + '@invalid'):
        subprocess.run([exe, bad, 'invalid-config'], env=env, check=True, timeout=5)
    seen = set()

    def run(mode, *replies):
        server.replies = list(replies)
        server.unexpected = False
        with subprocess.Popen([exe, issuer, mode], env=env, text=True, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE) as process:
            url = urlsplit(process.stdout.readline().strip())
            assert url.scheme == 'http' and url.netloc == authority and url.path == '/oauth/authorize'
            args = parse_qs(url.query, strict_parsing=True)
            state, = args.pop('state')
            server.challenge, = args.pop('code_challenge')
            assert state not in seen and re.fullmatch(r'[-_A-Za-z0-9]{32}', state)
            seen.add(state)
            assert args == {'client_id': [client], 'redirect_uri': [callback], 'response_type': ['code'],
                            'scope': ['openid profile'], 'code_challenge_method': ['S256']}
            assert process.communicate('\n', timeout=5)[0] == ''
            assert process.returncode == 0, mode
            assert not server.replies, mode
            assert not server.unexpected, mode

    token = dict(iss=issuer, sub='alice', access_token='test-first', refresh_token='test-refresh+=&',
                 token_type='Bearer', expires_in=3600)
    exchange = ('exchange', 200, token)
    unauthorized = ('profile', 401, {})
    refresh = ('refresh', 200, dict(issuer=issuer, subject='alice', token_type='bearer', access_token='test-next'))
    run('ok', exchange, ('profile', 200, profile))
    run('cancel')
    run('interrupt', ('exchange', 200, 'stall'))
    run('cancel-profile', exchange)
    run('rotated', exchange, unauthorized, refresh, ('retry', 200, profile))
    run('rotated-expiry', exchange, refresh, ('retry', 200, profile))
    run('rotated-again', exchange, unauthorized, refresh, ('retry', 200, profile),
        ('retry', 401, {}), refresh, ('retry', 200, profile))
    run('rotated-failed', exchange, unauthorized, refresh, ('retry', 401, {}))
    run('expired', exchange, unauthorized, ('refresh', 400, {'error': 'invalid_grant'}))
    run('unavailable', exchange, unauthorized,
        ('refresh', 400, b'{"error":"invalid_grant","error":"invalid_grant"}'))
    run('unavailable', exchange, unauthorized, ('refresh', 503, {'error': 'invalid_grant'}))
    run('unavailable', exchange, unauthorized, ('refresh', 200, {**token, 'sub': 'bob'}))
    run('unavailable', ('exchange', 200, {**token, 'refresh_token': None}), unauthorized)
    run('unavailable', exchange, ('profile', 200, {'subject': 'bob'}))
    run('unavailable', exchange, ('profile', 200, b'{"subject":"alice","subject":"bob"}'))
    run('unavailable', exchange, ('profile', 302, {}))
    run('reject', ('exchange', 302, {}))
    for invalid in ({'issuer': issuer}, {'iss': 'http://127.0.0.1:9'}, {'subject': 'alice'},
                    {'token_type': 'Basic'}, {'access_token': 'bad\r\nheader'}, {'expires_in': 0},
                    {'sub': 'test-first'}, {'sub': 'leak-test-refresh+=&'}, {'sub': 'grant+=&'}):
        run('reject', ('exchange', 200, {**token, **invalid}))
    run('oversize', ('exchange', 200, b' ' * 32768 + json.dumps(token).encode()))
    print(f'GTK OAuth: {len(seen)} loopback cases passed, plus 7 refused issuer configurations')


with TemporaryDirectory() as tmp, Fixture(('127.0.0.1', 0), Provider) as server:
    exe = Path(tmp) / 'worker'
    flags = subprocess.check_output(['pkg-config', '--cflags', '--libs', 'gio-2.0', 'libcurl'], text=True)
    subprocess.run([*shlex.split(os.getenv('HOSTCC', 'cc')),
                    *shlex.split(os.getenv('CFLAGS', '-std=c23 -Wall -Wextra -Werror')),
                    '-I', root, root / 'tests/gtk-account-oauth.c', '-o', exe, *shlex.split(flags)], check=True)
    thread = Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        suite(exe, server)
    finally:
        server.shutdown()
        thread.join()
