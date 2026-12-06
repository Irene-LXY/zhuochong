"""Local phone-portal preview. Same HTML and C++ state machine as ESP32.
Wi-Fi radio, DHCP and NVS are deliberately simulated; never use real passwords.
"""
import argparse
import json
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs

ROOT = Path(__file__).resolve().parents[1]
HTML = (ROOT / 'include/portal.h').read_text(encoding='utf-8').split('R"HTML(', 1)[1].split(')HTML"', 1)[0]
HTML = HTML.replace('<h1>', '<p style="color:#ad4900"><b>电脑逻辑仿真：不代表真实 Wi-Fi 已连接</b><br>选择 DemoHome-2.4G，测试密码：deskpet123。错误密码约 20 秒后失败。</p><h1>', 1)

class Model:
    def __init__(self):
        self.process = subprocess.Popen([str(ROOT/'build/network_sim.exe')], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.start = time.monotonic()
        self.lock = threading.Lock()
        self.has_ip = False
        self.pending = None
        self.error = ''
        self.status = self.command('boot', 0)
        self.closed = False

    def now(self):
        return int((time.monotonic()-self.start)*1000) & 0xffffffff

    def command(self, cmd, value=0):
        self.process.stdin.write(f'{cmd} {self.now()} {value}\n')
        self.process.stdin.flush()
        return json.loads(self.process.stdout.readline())

    def tick(self):
        if self.pending and time.monotonic()-self.pending[0] >= 2:
            self.has_ip = self.pending[1]
        self.status = self.command('tick', int(self.has_ip))
        if self.status['action'] & 4:
            self.status = self.command('save', 1)
            self.pending = None
        elif self.status['action'] & 16:
            self.error = '模拟连接失败：请使用 DemoHome-2.4G / deskpet123；旧配置保留。'
            self.pending = None
        self.status['error'] = self.error

    def background(self):
        while not self.closed:
            with self.lock:
                self.tick()
            time.sleep(.05)

    def close(self):
        self.closed = True
        self.process.terminate()
        self.process.wait(timeout=5)

def serve(port):
    model = Model()
    thread = threading.Thread(target=model.background, daemon=True)
    thread.start()

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass  # No submitted credentials in logs.

        def send(self, code, value, html=False):
            data = (value if html else json.dumps(value, ensure_ascii=False)).encode('utf-8')
            self.send_response(code)
            self.send_header('Content-Type', 'text/html; charset=utf-8' if html else 'application/json; charset=utf-8')
            self.send_header('Content-Length', str(len(data)))
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            with model.lock:
                if self.path == '/': self.send(200, HTML, True)
                elif self.path == '/api/status': self.send(200, model.status)
                elif self.path == '/api/scan': self.send(200, {'networks': [{'ssid':'DemoHome-2.4G', 'rssi':-42}, {'ssid':'WrongNetwork', 'rssi':-75}]})
                else: self.send(404, {'error':'not found'})

        def do_POST(self):
            size = int(self.headers.get('Content-Length', '0'))
            if size > 1024:
                self.send(413, {'error':'request too large'}); return
            data = parse_qs(self.rfile.read(size).decode('utf-8'), keep_blank_values=True)
            with model.lock:
                if self.path == '/sim/reconfigure':
                    model.has_ip=False; model.pending=None; model.error=''
                    model.status=model.command('provision'); self.send(200, model.status); return
                if self.path != '/api/connect': self.send(404, {'error':'not found'}); return
                ssid=data.get('ssid',[''])[0]; password=data.get('password',[''])[0]
                if not 1 <= len(ssid.encode()) <= 32 or len(password.encode()) > 63 or 0 < len(password.encode()) < 8 or '\0' in ssid+password:
                    self.send(400, {'error':'名称或密码长度不合法'}); return
                status=model.command('submit')
                if not status['accepted']: self.send(409, {'error':'设备忙'}); return
                model.error='';model.has_ip=False
                model.pending=(time.monotonic(),ssid=='DemoHome-2.4G' and password=='deskpet123')
                model.status=status
                self.send(202, {'accepted':True})

    server=ThreadingHTTPServer(('127.0.0.1',port), Handler)
    print(f'SIMULATION ONLY: http://127.0.0.1:{port} (Ctrl+C to stop)', flush=True)
    try: server.serve_forever()
    except KeyboardInterrupt: pass
    finally:
        model.closed=True
        thread.join(timeout=2)
        model.close()
        server.server_close()

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--port',type=int,default=8765)
    serve(parser.parse_args().port)
