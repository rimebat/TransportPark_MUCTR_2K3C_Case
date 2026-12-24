"""Local offline UI. C++ validates both the existing journal and every proposed edit."""
import argparse
import hashlib
import json
import os
import re
import subprocess
import tempfile
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1]
SEED = ROOT / 'examples' / 'dispatch.txt'
CHANGES = {'add-car', 'add-bus', 'add-truck', 'add-driver', 'add-route',
           'remove-vehicle', 'remove-driver', 'remove-route', 'plan', 'start', 'complete', 'cancel'}
TYPES = {'.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript',
         '.svg': 'image/svg+xml', '.png': 'image/png', '.ttf': 'font/ttf', '.txt': 'text/plain'}


def argument(value):
    # std::quoted on the C++ side accepts backslash-escaped quotes and backslashes.
    if not isinstance(value, str) or not 1 <= len(value.strip()) <= 96 or any(ord(c) < 32 for c in value):
        raise ValueError('Проверьте заполнение полей.')
    return '"' + value.strip().replace('\\', '\\\\').replace('"', '\\"') + '"'


class Journal:
    def __init__(self, binary, path):
        self.binary = binary
        self.path = path
        self.lock = threading.Lock()

    def run(self, source, args):
        result = subprocess.run([self.binary, *args], input=source, text=True, encoding='utf-8',
                                capture_output=True, timeout=10)
        if result.returncode:
            raise ValueError(result.stderr.strip()[:300] or 'Модуль расчёта не ответил.')
        return json.loads(result.stdout)

    def save(self, data):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile('w', encoding='utf-8', dir=self.path.parent, delete=False) as f:
            temp = Path(f.name)
            try:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
                f.close()
                temp.replace(self.path)
            finally:
                temp.unlink(missing_ok=True)

    def request(self, data):
        if not isinstance(data, dict):
            raise ValueError('Ожидался объект запроса.')
        op, args = data.get('op'), data.get('args', [])
        if not isinstance(op, str) or not isinstance(args, list) or len(args) > 10:
            raise ValueError('Неверная команда.')
        params = [argument(item) for item in args]
        with self.lock:
            current = (self.path if self.path.is_file() else SEED).read_text(encoding='utf-8')
            revision = hashlib.sha256(current.encode()).hexdigest()
            if op == 'compare' and len(args) == 3:
                return {'prices': self.run(current, [op, *args])}
            if op == 'state':
                return {**self.run(current, []), 'revision': revision}
            if data.get('revision') != revision:
                raise ValueError('Смена уже изменена. Обновите страницу.')
            if op == 'reset':
                proposed = SEED.read_text(encoding='utf-8')
            elif op in CHANGES:
                if not args or not re.fullmatch(r'[A-Z0-9-]{1,24}', args[0]):
                    raise ValueError('Некорректный номер записи.')
                proposed = current.rstrip('\n') + '\n' + ' '.join([op, *params]) + '\n'
            else:
                raise ValueError('Неизвестная команда.')
            updated = self.run(proposed, [])
            self.save(proposed)
            return {**updated, 'revision': hashlib.sha256(proposed.encode()).hexdigest()}


class Handler(BaseHTTPRequestHandler):
    def log_request(self, code='-', size='-'):
        # The macOS launcher reserves its output area for builds, errors and CTest.
        if self.server.quiet and str(code).startswith(('2', '3')):
            return
        super().log_request(code, size)

    def send(self, code, body, mime='application/json'):
        if isinstance(body, dict):
            body = json.dumps(body, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header('Content-Type', mime + ('; charset=utf-8' if mime.startswith('text/') or mime == 'application/json' else ''))
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Content-Security-Policy', "default-src 'self'; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'")
        self.end_headers()
        self.wfile.write(body)

    def local(self):
        return self.headers.get('Host') == self.server.host and self.headers.get('Origin', self.server.url) == self.server.url

    def do_GET(self):
        if not self.local():
            return self.send(403, {})
        if self.path == '/health':
            return self.send(200, {'app': 'TransportPark'})
        name = self.path.split('?')[0][1:] or 'index.html'
        path = ROOT / 'web' / name
        if path.name != name or path.suffix not in TYPES or not path.is_file() or path.is_symlink():
            return self.send(404, {})
        self.send(200, path.read_bytes(), TYPES[path.suffix])

    def do_POST(self):
        if not self.local() or self.path != '/api' or self.headers.get_content_type() != 'application/json':
            return self.send(403, {})
        try:
            length = int(self.headers.get('Content-Length', '0'))
            if not 0 < length < 8192:
                raise ValueError('Неверный размер команды.')
            response = self.server.journal.request(json.loads(self.rfile.read(length)))
        except ValueError as exc:
            return self.send(400, {'error': str(exc)})
        except (OSError, subprocess.SubprocessError) as exc:
            print(exc)
            return self.send(500, {'error': 'Проверьте сборку и доступ к локальному файлу смены.'})
        self.send(200, response)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--binary', type=Path, default=ROOT / 'build-show' / 'fleet_bridge')
    parser.add_argument('--journal', type=Path, default=ROOT / '.local' / 'shift.txt')
    parser.add_argument('--port', type=int, default=8765)
    parser.add_argument('--open', action='store_true')
    parser.add_argument('--quiet', action='store_true')
    args = parser.parse_args()
    host = f'127.0.0.1:{args.port}'
    url = 'http://' + host
    if not args.binary.is_file():
        parser.error('Сначала запустите ./Start.command')
    try:
        server = ThreadingHTTPServer(('127.0.0.1', args.port), Handler)
    except OSError:
        if args.open:
            with urlopen(url + '/health', timeout=2) as res:
                if json.load(res).get('app') == 'TransportPark':
                    webbrowser.open(url)
                    return
        raise
    with server:
        server.host, server.url, server.quiet = host, url, args.quiet
        server.journal = Journal(args.binary, args.journal)
        print(f'Вектор   {url}    Для остановки нажмите Ctrl+C', flush=True)
        if args.open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == '__main__':
    main()
