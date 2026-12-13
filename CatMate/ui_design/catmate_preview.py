"""CatMate desktop preview. Run with Python 3, optionally with --open."""
import argparse
import json
import re
import socket
import subprocess
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.error import URLError
from urllib.parse import urlencode
from urllib.request import Request, urlopen

UI = Path(__file__).resolve().parent
PROJECT = UI.parents[1] / 'DeskPetBringup'
ORIGIN = 'http://127.0.0.1:8776'
KEY_FILE = Path.home() / '.config' / 'catmate' / 'weather-key'
weather_lock = threading.Lock()
portal_lock = threading.Lock()
last_response = None
expires = 0
portal_process = None
portal_address = None
wifi_done = 0
command_lock = threading.Lock()


def complete_wifi():
    global wifi_done
    with command_lock:
        wifi_done = max(wifi_done + 1, time.time_ns() // 1_000_000)


def console_commands(forward=False):
    if sys.stdin is None:
        return
    print('Type wifidone and press Enter to simulate Wi-Fi setup.', flush=True)
    for line in sys.stdin:
        if line.strip() != 'wifidone':
            continue
        if forward:
            request = Request(ORIGIN+'/api/simulator', method='POST', headers={'X-CatMate-Command':'wifidone'})
            try:
                with urlopen(request, timeout=2):
                    pass
            except OSError:
                print('Preview server unavailable.', flush=True)
                continue
        else:
            complete_wifi()
        print('wifidone OK: simulated Wi-Fi connected.', flush=True)


def weather():
    global last_response, expires
    with weather_lock:
        if last_response and time.monotonic() < expires:
            return last_response
        try:
            query = urlencode(dict(city='420100', extensions='base', output='JSON',
                                   key=KEY_FILE.read_text().strip()))
            with urlopen('https://restapi.amap.com/v3/weather/weatherInfo?' + query, timeout=8) as r:
                data = json.load(r)
            if data.get('status') != '1' or not data.get('lives'):
                code = str(data.get('infocode', ''))
                raise ValueError('高德未返回实况' + ('（' + code + '）' if code.isdigit() else ''))
            item = data['lives'][0]
            temp, humidity = int(item['temperature']), int(item['humidity'])
            if not -80 <= temp <= 65 or not 0 <= humidity <= 100:
                raise ValueError('实况数值无效')
            last_response = 200, dict(city=item['city'], condition=item['weather'], temp=temp,
                                      humidity=humidity, published=item['reporttime'], source='live')
        except FileNotFoundError:
            last_response = 503, dict(error='本机尚未配置天气密钥')
        except (URLError, TimeoutError, OSError):
            last_response = 503, dict(error='暂时无法连接高德')
        except (ValueError, KeyError, IndexError, TypeError) as exc:
            reason = str(exc)
            last_response = 502, dict(error=reason if re.fullmatch(r'高德未返回实况(?:（\d+）)?', reason) else '实况数据无效')
        expires = time.monotonic() + (900 if last_response[0] == 200 else 30)
        return last_response


def portal():
    global portal_process, portal_address
    with portal_lock:
        if portal_process and portal_process.poll() is None:
            return portal_address
        # The repository simulator expects this filename on every platform.
        exe = PROJECT / 'build' / 'network_sim.exe'
        source = PROJECT / 'sim' / 'network_sim.cpp'
        header = PROJECT / 'include' / 'network_flow.h'
        if not exe.exists() or (sys.platform != 'win32' and exe.stat().st_mtime < max(p.stat().st_mtime for p in (source, header))):
            exe.parent.mkdir(exist_ok=True)
            subprocess.run(['c++', '-std=c++14', '-I', str(header.parent), str(source), '-o', str(exe)], check=True)
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            port = probe.getsockname()[1]
        portal_address = f'http://127.0.0.1:{port}/'
        portal_process = subprocess.Popen([sys.executable, str(PROJECT/'sim/portal_sim.py'), '--port', str(port)])
        for _ in range(50):
            try:
                with urlopen(portal_address+'api/status', timeout=.3) as response:
                    if response.status == 200:
                        return portal_address
            except OSError:
                if portal_process.poll() is not None:
                    break
                time.sleep(.05)
        portal_process.terminate()
        raise OSError('portal unavailable')


class Preview(BaseHTTPRequestHandler):
    def send(self, status, body, mime):
        self.send_response(status)
        self.send_header('Content-Type', mime+'; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def log_request(self, code='-', size='-'):
        if self.path != '/api/simulator':
            super().log_request(code, size)

    def do_POST(self):
        if self.path != '/api/simulator':
            self.send_error(404)
        elif (self.headers.get('Host') != ORIGIN.split('//')[1]
              or self.headers.get('Origin') not in (None, ORIGIN)
              or self.headers.get('X-CatMate-Command') != 'wifidone'):
            self.send_error(403)
        else:
            complete_wifi()
            self.send(200, b'{}', 'application/json')

    def do_GET(self):
        if self.headers.get('Host') != ORIGIN.split('//')[1]:
            self.send_error(403)
        elif self.path == '/':
            self.send(200, (UI/'catmate_ui_demo_v3.html').read_bytes(), 'text/html')
        elif self.path == '/api/simulator':
            self.send(200, json.dumps({'wifiDone': wifi_done}).encode(), 'application/json')
        elif self.path == '/api/weather':
            if self.headers.get('Sec-Fetch-Site') == 'cross-site':
                self.send_error(403)
                return
            status, body = weather()
            self.send(status, json.dumps(body, ensure_ascii=False).encode(), 'application/json')
        elif self.path == '/portal':
            try:
                address = portal()
            except (OSError, subprocess.SubprocessError):
                self.send(503, '无法启动仓库配网模拟器，请检查本地仓库和 C++ 编译器。'.encode(), 'text/plain')
                return
            self.send_response(302)
            self.send_header('Location', address)
            self.end_headers()
        elif self.path == '/identity':
            self.send(200, b'catmate-desktop-preview', 'text/plain')
        else:
            self.send_error(404)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--open', action='store_true')
    args = parser.parse_args()
    try:
        server = ThreadingHTTPServer(('127.0.0.1', 8776), Preview)
    except OSError:
        with urlopen(ORIGIN+'/identity', timeout=2) as existing:
            if existing.read() != b'catmate-desktop-preview':
                sys.exit('预览端口被其他程序占用')
        if args.open:
            webbrowser.open(ORIGIN)
        console_commands(forward=True)
        sys.exit(0)
    if sys.stdin is not None:
        threading.Thread(target=console_commands, daemon=True).start()
    if args.open:
        webbrowser.open(ORIGIN)
    print('CatMate 预览 '+ORIGIN+'，按 Ctrl+C 退出。', flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        if portal_process and portal_process.poll() is None:
            import signal
            if sys.platform == "win32":
                portal_process.terminate()  # The model exits when its stdin pipe closes.
            else:
                portal_process.send_signal(signal.SIGINT)
            portal_process.wait(timeout=6)
