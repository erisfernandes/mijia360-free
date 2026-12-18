"""First access in a real browser: plain HTTP with no warning, password, then the HTTPS offer; and the switch in System.
The real tlsd (under qemu-arm) and the real api, for both cameras. Run in WSL as root, alone in its own network:
  unshare -n /opt/pw/bin/python tests/test-https.py [tlsd] [screenshots folder]"""
import http.server, os, pathlib, shutil, socket, subprocess, sys, tempfile, threading, time
from playwright.sync_api import sync_playwright

CAMS = pathlib.Path(__file__).resolve().parents[2]
TLSD = sys.argv[1] if len(sys.argv) > 1 else str(CAMS / 'mijia360/dist/bin/tlsd')
SHOTS = sys.argv[2] if len(sys.argv) > 2 else None
subprocess.run(['ip', 'link', 'set', 'lo', 'up'], check=True)
TOOLS = pathlib.Path(tempfile.mkdtemp())   # the camera's shell tools are busybox ones
for n in ('hexdump', 'sed', 'grep', 'tr', 'dd', 'md5sum', 'cut', 'date', 'head', 'tail', 'usleep'): (TOOLS / n).symlink_to(shutil.which('busybox'))
os.environ['PATH'] = f"{TOOLS}:{os.environ['PATH']}"
bad = 0


def ok(got, want, what):
    global bad
    print('ok  ' if got == want else 'FAIL', what, '' if got == want else f': got {got!r}, wanted {want!r}')
    bad += got != want


def server(xf):
    class H(http.server.SimpleHTTPRequestHandler):
        def __init__(self, *a): super().__init__(*a, directory=str(xf / 'www'))
        def log_message(self, *a): pass
        def api(self):
            env = dict(os.environ, XF=str(xf), REQUEST_METHOD=self.command, QUERY_STRING=self.path.partition('?')[2], HTTP_X_XF='1',
                       CONTENT_TYPE=self.headers.get('Content-Type', ''), CONTENT_LENGTH=self.headers.get('Content-Length', ''), HTTP_COOKIE=self.headers.get('Cookie', ''))
            out = subprocess.run(['busybox', 'sh', str(xf / 'www/cgi-bin/api')], env=env, input=self.rfile.read(int(self.headers.get('Content-Length') or 0)), capture_output=True).stdout
            self.wfile.write(b'HTTP/1.0 ' + out.split(b'Status: ', 1)[1])
        do_POST = api
        def do_GET(self): self.api() if self.path.startswith('/cgi-bin/api') else super().do_GET()
    s = http.server.ThreadingHTTPServer(('127.0.0.1', 8080), H)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def redirect():
    s = socket.create_connection(('127.0.0.1', 80)); s.sendall(b'GET /a HTTP/1.0\r\nHost: cam.test\r\n\r\n')
    r = b''
    while d := s.recv(4096): r += d
    return b'Location: https://cam.test/a' in r


with sync_playwright() as p:
    for cam in ('mijia360', 'xiaofang'):
        print('==', cam)
        t = pathlib.Path(tempfile.mkdtemp()); xf = t / cam; shutil.copytree(CAMS / cam / 'www', xf / 'www')
        (xf / 'start.sh').write_text('#!/bin/sh\n'); (xf / 'start.sh').chmod(0o755)
        conf = xf / 'config.txt'; shutil.rmtree('/tmp/xf', ignore_errors=True)
        s = server(xf)
        d = subprocess.Popen(['qemu-arm', TLSD, str(t / 'tls'), cam + '-free', '8080', str(conf)], stderr=subprocess.DEVNULL)
        time.sleep(6)
        b = p.chromium.launch(args=['--host-resolver-rules=MAP cam.test 127.0.0.1', '--no-sandbox'])
        c = b.new_context(ignore_https_errors=True, locale='pt-BR', viewport={'width': 390, 'height': 844}); pg = c.new_page()
        errors = []; pg.on('pageerror', lambda e: errors.append(str(e)))
        shot = lambda n: SHOTS and pg.screenshot(path=f'{SHOTS}/{cam}-{n}.png')
        key = lambda k: [l for l in conf.read_text().splitlines() if l.startswith(k + '=')]

        pg.goto('http://cam.test/'); pg.wait_for_selector('#e-user')
        ok(pg.url.startswith('http://'), True, 'new camera: plain HTTP')
        ok(pg.is_visible('#https-ask'), False, 'no HTTPS question before the password')
        for i, v in (('user', 'eu'), ('pass', 'senha123'), ('pass2', 'senha123')): pg.fill('#e-' + i, v)
        pg.click('#e-bt'); pg.wait_for_selector('#https-yes', timeout=15000); time.sleep(.5); shot('pergunta')
        ok((pg.is_visible('#e-pass'), pg.is_visible('#e-bt')), (False, False), 'question alone on the screen')
        ok(pg.evaluate('document.documentElement.scrollWidth'), 390, 'nothing past the screen at 390 px')
        ok(key('HTTPS'), ['HTTPS=0'], 'no HTTPS until chosen')
        pg.click('#https-no'); pg.wait_for_selector('#system', timeout=15000)
        ok(pg.url.startswith('http://'), True, 'without HTTPS: signed in on HTTP')

        pg.click('#menu-btn'); pg.click('.cat[data-p=system]')
        pg.click('[data-k=HTTPS]'); pg.wait_for_url('https://cam.test/**', timeout=15000); pg.wait_for_selector('#system', timeout=20000)
        ok(key('HTTPS'), ['HTTPS=1'], 'switch on: moves to HTTPS, still signed in')
        ok(redirect(), True, 'port 80 sends to HTTPS')
        # a Secure cookie from HTTPS must not lock the user out of HTTP afterwards
        pg.evaluate("document.getElementById('signout').click()"); pg.wait_for_selector('#e-bt')
        time.sleep(1); pg.wait_for_selector('#e-user', timeout=15000); pg.fill('#e-user', 'eu'); pg.fill('#e-pass', 'senha123'); pg.click('#e-bt'); pg.wait_for_selector('#system', timeout=15000)
        ok([k['name'] for k in c.cookies() if k['secure']], ['xf'], 'HTTPS cookie is Secure')
        pg.click('#menu-btn'); pg.click('.cat[data-p=system]'); pg.click('[data-k=HTTPS]'); pg.wait_for_url('http://cam.test/**', timeout=15000)
        pg.wait_for_selector('#e-user', timeout=20000); pg.fill('#e-user', 'eu'); pg.fill('#e-pass', 'senha123'); pg.click('#e-bt'); pg.wait_for_selector('#system', timeout=15000)
        ok(pg.url.startswith('http://'), True, 'switch off: signs in on HTTP with the Secure cookie still there')

        conf.write_text(''.join(l + '\n' for l in conf.read_text().splitlines() if not l.startswith('HTTPS=')))
        ok(redirect(), True, 'camera from before this version: keeps HTTPS')
        # the main path: new camera, yes to HTTPS
        conf.write_text(''); c.clear_cookies(); pg.goto('http://cam.test/'); pg.wait_for_selector('#e-user')
        for i, v in (('user', 'eu'), ('pass', 'senha123'), ('pass2', 'senha123')): pg.fill('#e-' + i, v)
        pg.click('#e-bt'); pg.click('#https-yes'); pg.wait_for_url('https://cam.test/**', timeout=15000); pg.wait_for_selector('#system', timeout=20000)
        ok(key('HTTPS'), ['HTTPS=1'], 'yes: HTTPS at once, no second sign-in')
        ok(errors, [], 'no script error')
        b.close(); d.kill(); s.shutdown(); s.server_close(); shutil.rmtree(t); time.sleep(1)
print('ALL OK' if not bad else f'{bad} FAILED'); sys.exit(bool(bad))
