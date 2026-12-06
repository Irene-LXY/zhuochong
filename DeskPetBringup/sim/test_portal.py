"""Integration checks through actual HTTP and the shared compiled C++ state machine."""
import json
from pathlib import Path
import socket
import subprocess
import sys
import time
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode
from urllib.request import Request, urlopen

ROOT=Path(__file__).resolve().parents[1]
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
server=subprocess.Popen([sys.executable,'-X','utf8',str(ROOT/'sim/portal_sim.py'),'--port',str(port)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
base=f'http://127.0.0.1:{port}'
results=[]

def request(path,data=None):
    req=Request(base+path,data=None if data is None else urlencode(data).encode())
    try:
        with urlopen(req,timeout=3) as r:return r.status,r.read().decode()
    except HTTPError as e:return e.code,e.read().decode()

def expect(ok,label):
    results.append({'test':label,'passed':bool(ok)})
    if not ok:raise AssertionError(label)
    print('PASS',label,flush=True)

try:
    for _ in range(60):
        try:
            code,body=request('/');break
        except (URLError,ConnectionError):time.sleep(.1)
    else:raise RuntimeError('Simulator did not start')
    expect(code==200 and '电脑逻辑仿真' in body and '桌宠网络设置' in body,'serves actual portal HTML with simulation label')
    code,body=request('/api/scan')
    expect(code==200 and json.loads(body)['networks'][0]['ssid']=='DemoHome-2.4G','mock scan displays selectable network')
    expect(request('/api/connect',{'ssid':'','password':'deskpet123'})[0]==400,'reject empty SSID')
    expect(request('/api/connect',{'ssid':'测'*11,'password':'deskpet123'})[0]==400,'enforce UTF-8 SSID 32-byte limit')
    expect(request('/api/connect',{'ssid':'DemoHome-2.4G','password':'short'})[0]==400,'reject short WPA password')
    expect(request('/api/connect',{'ssid':'DemoHome-2.4G','password':'deskpet123'})[0]==202,'accept candidate without blocking HTTP')
    expect(request('/api/connect',{'ssid':'DemoHome-2.4G','password':'deskpet123'})[0]==409,'reject duplicate submit during connection')
    deadline=time.monotonic()+5
    while time.monotonic()<deadline:
        status=json.loads(request('/api/status')[1])
        if status['state']=='connected':break
        time.sleep(.1)
    expect(status['state']=='connected' and status['saved'],'successful simulated DHCP saves credentials')
    expect('password' not in status,'status does not expose passwords')
    expect(request('/sim/reconfigure',{})[0]==200,'reconfigure available without deleting prior config')
    expect(request('/api/connect',{'ssid':'DemoHome-2.4G','password':'wrongpass'})[0]==202,'accept bad-password test candidate')
    deadline=time.monotonic()+23
    while time.monotonic()<deadline:
        status=json.loads(request('/api/status')[1])
        if status['state']=='provisioning':break
        time.sleep(.2)
    expect(status['state']=='provisioning' and status['saved'] and status['ap'],'20-second failure retains old configuration and AP')
    expect(bool(status['error']),'failure returns actionable message')
finally:
    server.terminate();server.wait(timeout=5)
    (ROOT/'evidence/portal_test_results.json').write_text(json.dumps(results,ensure_ascii=False,indent=2),encoding='utf-8')
print(f'RESULT {len(results)} HTTP checks passed; radio and storage are simulated.')
