"""Coordinate the Linux Notes GTK trial with an isolated loopback issuer."""

from base64 import urlsafe_b64encode
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import re
from secrets import token_urlsafe
import subprocess
import sys
from threading import Event, Lock, Thread
from urllib.parse import parse_qs, urlencode, urlsplit


root = Path(__file__).resolve().parents[2]
auth = json.loads((root / 'apps/notes/release/app.json').read_bytes())['auth']
issuer = 'http://127.0.0.1:8787'
client = auth['clientId']
callback = auth['callback']


class Issuer(ThreadingHTTPServer):
    allow_reuse_port = False

    def __init__(self):
        super().__init__(('127.0.0.1', 8787), Request)
        self.lock = Lock()
        self.failed = Event()
        self.pending = []
        self.states = set()
        self.challenges = set()
        self.tokens = {}
        self.private = set()

    def handle_error(self, request, client_address):
        # Never log a URL, form, authorization header or response on failure.
        self.failed.set()

    def issue(self, subject):
        access, refresh = token_urlsafe(), token_urlsafe()
        self.tokens[subject] = access, refresh
        self.private.update((access.encode(), refresh.encode()))
        return dict(token_type='Bearer', iss=issuer, sub=subject, expires_in=3600,
                    access_token=access, refresh_token=refresh)


class Request(BaseHTTPRequestHandler):
    timeout = 5

    def log_message(self, *args):
        pass

    def send_error(self, code, *args):
        self.server.failed.set()
        super().send_error(code)

    def authorize(self, subject):
        server = self.server
        url = urlsplit(self.path)
        assert self.command == 'GET' and url.path == '/oauth/authorize'
        assert not (url.netloc or url.scheme or url.fragment)
        args = parse_qs(url.query, strict_parsing=True, keep_blank_values=True)
        state, = args.pop('state')
        challenge, = args.pop('code_challenge')
        assert args == {'response_type': ['code'], 'code_challenge_method': ['S256'],
                        'scope': [' '.join(auth['scopes'])], 'redirect_uri': [callback],
                        'client_id': [client]}
        assert re.fullmatch(r'[A-Za-z0-9_-]{32}', state) and state not in server.states
        assert re.fullmatch(r'[A-Za-z0-9_-]{43}', challenge) and challenge not in server.challenges
        server.states.add(state)
        server.challenges.add(challenge)
        code = token_urlsafe()
        server.grant = subject, challenge, code
        return callback + '?' + urlencode(dict(code=code, state=state, iss=issuer))

    def redeem(self, step, subject):
        server = self.server
        assert self.command == 'POST' and self.path == '/oauth/token'
        assert self.headers.get_content_type() == 'application/x-www-form-urlencoded'
        length = int(self.headers['Content-Length'])
        assert 0 < length < 4096
        form = parse_qs(self.rfile.read(length).decode(), strict_parsing=True, keep_blank_values=True)
        if step == 'exchange':
            owner, challenge, code = server.grant
            assert subject == owner
            verifier, = form.pop('code_verifier')
            assert re.fullmatch(r'[A-Za-z0-9_-]{43}', verifier)
            assert urlsafe_b64encode(sha256(verifier.encode()).digest()).decode().rstrip('=') == challenge
            assert form == {'grant_type': ['authorization_code'], 'redirect_uri': [callback],
                            'client_id': [client], 'code': [code]}
            del server.grant
        else:
            assert step == 'refresh'
            assert form == {'grant_type': ['refresh_token'], 'client_id': [client],
                            'refresh_token': [server.tokens[subject][1]]}
        return server.issue(subject)

    def dispatch(self):
        server = self.server
        with server.lock:
            step, subject, status = server.pending[0]
            assert self.headers.get_all('Host') == ['127.0.0.1:8787']
            assert 'Cookie' not in self.headers
            if self.command == 'GET':
                assert not int(self.headers.get('Content-Length', 0))
            location = None
            if step == 'profile':
                assert self.command == 'GET' and self.path == '/api/me'
                assert self.headers.get_all('Authorization') == ['Bearer ' + server.tokens[subject][0]]
                payload = {'subject': subject} if status == 200 else {}
            else:
                assert 'Authorization' not in self.headers
                if step == 'authorize':
                    location = self.authorize(subject)
                    payload = {}
                else:
                    payload = self.redeem(step, subject)
            body = json.dumps(payload).encode()
            self.send_response(status)
            if location:
                self.send_header('Location', location)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            server.pending.pop(0)

    do_GET = do_POST = dispatch


def login(subject):
    return [('authorize', subject, 302), ('exchange', subject, 200), ('profile', subject, 200)]


def run(exe, data, server):
    switch = [('profile', 'alice', 401), ('refresh', 'alice', 200), ('profile', 'alice', 200)]
    phases = [('add', login('alice'), 1),
              ('offline', [('profile', 'alice', 503)], 1),
              ('switch', switch + login('bob'), 2),
              ('reopen', login('alice'), 2)]
    accounts = data / 'exact-c23/accounts'
    for phase, requests, count in phases:
        with server.lock:
            server.pending = requests
        result = subprocess.run([exe, phase], capture_output=True, timeout=45)
        with server.lock:
            # Only report the expected step and phase, never the child logs.
            next_step = server.pending[0][0] if server.pending else 'complete'
            assert not server.failed.is_set(), (phase, next_step, 'unexpected HTTP request')
            assert result.returncode == 0, (phase, next_step, result.returncode)
            assert not server.pending, (phase, next_step, 'missing HTTP request')
            assert all(token not in result.stdout + result.stderr for token in server.private)
        files = [p for p in accounts.rglob('*') if p.is_file()]
        assert len(files) == count, (phase, 'wrong number of account partitions')
        for file in files:
            assert not file.is_symlink()
            payload = file.read_bytes()
            assert payload and all(text not in payload for text in (b'Birch', b'Cedar', b'Oak'))
            assert all(token not in payload for token in server.private)


def require_session():
    home = Path.home()
    data = home / 'data'
    pid = os.getenv('EXACT_TEST_KEYRING_PID', '')
    if (not __debug__ or not pid.isdecimal() or not home.name.startswith('exact-account-')
            or os.getenv('XDG_DATA_HOME') != str(data) or not (data / 'keyrings/login.keyring').is_file()
            or not os.getenv('DBUS_SESSION_BUS_ADDRESS') or not os.getenv('DISPLAY')):
        raise SystemExit('Use tests/account-session.sh with xvfb-run and a disposable keyring')
    owner = subprocess.check_output(
        ['gdbus', 'call', '--session', '-d', 'org.freedesktop.DBus', '-o', '/org/freedesktop/DBus',
         '-m', 'org.freedesktop.DBus.GetConnectionUnixProcessID', 'org.freedesktop.secrets'],
        timeout=5, text=True,
    )
    if owner.strip() != f'(uint32 {pid},)':
        raise SystemExit('The disposable keyring does not own the Secret Service')
    return data


def harness(exe, exercise):
    data = require_session()
    os.environ.pop('AT_SPI_BUS_ADDRESS', None)
    os.environ.update(GDK_BACKEND='x11', GIO_USE_VFS='local')
    if auth['issuer'] != issuer or auth['authorizationEndpoint'] != issuer + '/oauth/authorize' or \
            auth['tokenEndpoint'] != issuer + '/oauth/token':
        raise SystemExit('The Notes fixture does not select the test issuer')
    # Do not start any process if another service owns the fixture's port.
    try:
        server = Issuer()
    except OSError:
        raise SystemExit('Cannot bind the isolated Notes issuer on 127.0.0.1:8787') from None
    with server:
        worker = Thread(target=server.serve_forever, daemon=True)
        worker.start()
        try:
            # An unsolicited callback with no live app must not open account data.
            accounts = data / 'exact-c23/accounts'
            assert not accounts.exists()
            result = subprocess.run([exe, callback + '?state=cold'], capture_output=True, timeout=5)
            assert result.returncode == 0 and not accounts.exists()
            assert not server.failed.is_set()
            exercise(exe, data, server)
        finally:
            server.shutdown()
            worker.join()
        with server.lock:
            assert not server.failed.is_set() and not server.pending and len(server.states) == 3


if __name__ == '__main__':
    harness(Path(sys.argv[1]).resolve(), run)
    print('GTK Notes passed sign-in, offline restore, token refresh, account switching and reopen')
