"""Run the same CatMate input cases locally or over the S3's native USB serial port."""
import argparse
from contextlib import contextmanager
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
TIMER = 'tap 175 248'
HOME = 'tap 55 248'
CAT = 'tap 108 100'
START = [(TIMER, '准备专注', '00:10'), (TIMER, '专注中', '一起安静读书')]
CASES = {
    '专注中摸猫、恢复读书、庆祝、短休、自动下一轮': [
        *START, (HOME, '专注中'), (CAT, '一起安静读书'),
        ('wait 400', '再摸一下吧', '专注中', 'beeps=1'),
        ('wait 1700', '一起安静读书', '00:08', 'completed=0'),
        ('wait 7800', '收获一颗番茄', 'completed=1', 'beeps=2'),
        ('wait 2450', '休息一会儿', '短休息', 'completed=1'),
        ('wait 2650', '专注中', 'completed=1')],
    '暂停期间倒计时冻结，继续后正常完成': [
        *START, ('wait 1240', '00:09'), (TIMER, '已暂停', '00:09'),
        ('wait 12000', '已暂停', '00:09', 'completed=0'),
        (TIMER, '专注中', '00:09'), ('wait 9000', '收获一颗番茄', 'completed=1')],
    '跳过与重置不增加完成次数': [
        *START, ('tap 180 185', '阶段操作'), ('tap 100 82', '短休息', 'completed=0'),
        ('tap 180 185', '阶段操作'), ('tap 100 140', '准备专注', 'completed=0')],
    '双击、滑动阈值、安抚结束': [
        (CAT, 'beeps=0'), (CAT, '开心得想打滚', 'beeps=1'),
        ('swipe 100 100 115 100', '开心得想打滚', 'beeps=1'),
        ('swipe 100 100 116 100', '有点困了', 'beeps=2'),
        ('wait 2700', '陪你坐一会儿')],
    '雨天入睡、晴天恢复、天气异常与重新获取': [
        ('weather rain 15', '15°'), ('wait 9100', '听着雨声睡着了'),
        ('weather sunny 31', '晒着太阳，好开心', '31°'), ('weather error', '更新失败'),
        ('tap 188 20', '天气服务不可用'), ('tap 175 248', '正在获取天气'),
        ('weather rain 16', '16°', '出门带把伞，台阶湿滑，慢点走。')],
    '校时后断网，电量与日历显示': [
        ('wifi on', '已连接', '待校时'), ('sync', '10:00'), ('wifi off', '离线', '10:00'),
        ('battery 73', '10:00'), ('tap 50 248', '电量 73%'),
        ('tap 175 75', '离线走时', '2026 年 12 月')],
    '关闭提示音后保留摸猫反馈': [
        ('tap 50 248', '书房工具'), ('tap 55 135', '设置'),
        ('tap 100 172', '提示音：关闭'), (HOME, '书房工具'), (HOME, '番茄钟'),
        (CAT, 'beeps=0'), ('wait 400', '再摸一下吧', 'beeps=0')],
    '无效坐标、电量、时间参数被拒绝且可继续操作': [
        ('tap 240 10', 'ERR coordinate'), ('swipe 100 100 99 280', 'ERR coordinate'),
        ('battery 101', 'ERR command or arguments'), ('wait -1', 'ERR command or arguments'),
        ('status', '陪你坐一会儿', 'completed=0', 'beeps=0'), (TIMER, '准备专注')],
}


@contextmanager
def local_runner():
    if not (ROOT / 'build/vendor/lvgl-8.3.1/lvgl.h').exists():
        subprocess.run(['shasum', '-a', '256', '-c', 'SHA256SUMS'], cwd=ROOT / 'vendor', check=True)
        (ROOT / 'build/vendor').mkdir(parents=True, exist_ok=True)
        subprocess.run(['tar', '-xzf', 'vendor/lvgl-8.3.1.tgz', '-C', 'build/vendor'], cwd=ROOT, check=True)
    subprocess.run(['make', '-s', '-j6', '-f', 'sim/Makefile', 'build/catmate-logic'], cwd=ROOT, check=True)
    with subprocess.Popen([str(ROOT / 'build/catmate-logic')], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, encoding='utf-8') as proc:
        def send(command):
            proc.stdin.write(command + '\n')
            proc.stdin.flush()
            reply = proc.stdout.readline()
            if not reply:
                raise RuntimeError('本地验证程序意外退出')
            return reply.strip()
        yield send


@contextmanager
def usb_runner(port):
    try:
        import serial
    except ImportError:
        raise SystemExit('请用含 pyserial 的 Python 运行，例如 "$HOME/Library/Caches/CatMate/esptool-4.11/bin/python"')
    with serial.Serial(port, 115200, timeout=1, write_timeout=2) as usb:
        def send(command):
            usb.write((command + '\n').encode('ascii'))
            deadline = time.monotonic() + 45
            while time.monotonic() < deadline:
                reply = usb.readline().decode('utf-8', errors='replace').strip()
                if reply.startswith(('OK ', 'ERR ')):
                    return reply
            raise RuntimeError(f'等待 {command!r} 的回复超时，请检查板卡、固件和端口')
        # Boot logs and delayed replies to earlier greetings must never count as test results.
        usb.reset_input_buffer()
        deadline = time.monotonic() + 7
        next_hello = 0
        while time.monotonic() < deadline:
            if time.monotonic() >= next_hello:
                usb.write(b'hello\n')
                next_hello = time.monotonic() + 1
            reply = usb.readline().decode('utf-8', errors='replace')
            if reply.strip() == 'CATMATE LOGIC 1':
                break
        else:
            raise RuntimeError('没有收到 CatMate 逻辑固件的回复，请核对原生 USB 端口和 flash-logic 固件')
        yield send


def run_cases(send, verbose):
    checks = 0
    for name, steps in CASES.items():
        for command, *expected in [('reset', '待校时', 'completed=0'), *steps]:
            reply = send(command)
            if verbose:
                print(f'> {command}\n{reply}', flush=True)
            if expected[0].startswith('ERR '):
                passed = reply == expected[0]
            else:
                header, *labels = reply.split('|')
                fields = set(header.split() + labels)
                passed = reply.startswith('OK logic ') and all(item in fields for item in expected)
            if not passed:
                raise RuntimeError(f'{name}\n输入 {command}\n预期 {expected}\n收到 {reply}')
            checks += 1
        print(f'PASS  {name}', flush=True)
    print(f'通过 {len(CASES)} 组场景，共检查 {checks} 次命令回复。')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', help='ESP32-S3 原生 USB 串口；省略时在 Mac 本地运行')
    parser.add_argument('--manual', action='store_true', help='逐行发命令，输入 quit 退出')
    parser.add_argument('--verbose', action='store_true', help='打印每条命令和实际回复')
    args = parser.parse_args()
    runner = usb_runner(args.port) if args.port else local_runner()
    with runner as send:
        print('运行端', args.port or 'Mac 本机 LVGL（虚拟时间）')
        if args.manual:
            print('输入 reset / status / tap x y / swipe x y x y / wait ms / weather rain 15 / quit')
            print(send('status'))
            while True:
                command = input('CatMate> ').strip()
                if command == 'quit':
                    return
                if command and command.isascii() and command.isprintable():
                    print(send(command))
        else:
            run_cases(send, args.verbose)


if __name__ == '__main__':
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        pass
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(f'FAIL  {error}')
