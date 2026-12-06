"""Exercise real serial requests without resetting or reconfiguring the device."""
import json
from pathlib import Path
import re
import time
import serial

root = Path(__file__).resolve().parents[1]
device = serial.Serial(port=None, baudrate=115200, timeout=0.1, write_timeout=2)
device.dtr = False
device.rts = False
device.port = 'COM5'
results = []
with device:
    time.sleep(0.3)
    device.reset_input_buffer()
    for index in range(20):
        start = time.monotonic()
        device.write(b'info\n')
        device.flush()
        lines = []
        while time.monotonic() - start < 2:
            line = device.readline().decode('utf-8', errors='replace').strip()
            if line:
                lines.append(line)
            if line.startswith('[INFO] LCD/PMU/'):
                break
        text = '\n'.join(lines)
        uptime = re.search(r'uptime_ms=(\d+)', text)
        network = re.search(r'network=(\w+) ip=([\d.]+)', text)
        complete = len(lines) == 4 and uptime is not None and network is not None and 'model=ESP32-S3' in text
        results.append({'request': index + 1, 'complete': complete,
                        'latency_ms': round((time.monotonic() - start) * 1000, 2),
                        'uptime_ms': int(uptime[1]) if uptime else None,
                        'network': network[1] if network else None,
                        'ip': network[2] if network else None, 'reply': lines})
        time.sleep(0.15)
    device.write(b'unknown_command\n')
    deadline = time.monotonic() + 2
    unknown_reply = ''
    while time.monotonic() < deadline:
        line = device.readline().decode('utf-8', errors='replace').strip()
        if line.startswith('[HELP]'):
            unknown_reply = line
            break
report = {'port': 'COM5', 'baud': 115200, 'requests': results,
          'complete_count': sum(r['complete'] for r in results),
          'unknown_command_handled': bool(unknown_reply),
          'uptime_monotonic': all(a['uptime_ms'] is not None and b['uptime_ms'] is not None and b['uptime_ms'] > a['uptime_ms'] for a, b in zip(results, results[1:]))}
(root / 'evidence/serial_link_test.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps({k:v for k,v in report.items() if k != 'requests'}, ensure_ascii=False))
print('Last reply:\n' + '\n'.join(results[-1]['reply']))
print('Latency range (ms):', min(r['latency_ms'] for r in results), max(r['latency_ms'] for r in results))
if report['complete_count'] != 20 or not report['uptime_monotonic'] or not report['unknown_command_handled']:
    raise SystemExit(1)
