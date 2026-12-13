"""CatMate ESP32-S3 tests. Device writes require an explicit flash or restore command."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SIZE = 16 * 1024 * 1024
IMAGES = {'flash': 'catmate-n16r2-headless-s3.bin', 'flash-spi': 'catmate-n16r2-spi-s3.bin',
          'flash-logic': 'catmate-n16r2-logic-s3.bin'}


def sha256(path):
    with path.open('rb') as stream:
        digest = hashlib.sha256()
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(block)
        return digest.hexdigest()


def esptool_command(port, rom=False):
    recovery_python = Path.home() / 'Library/Caches/CatMate/esptool-4.11/bin/python'
    if recovery_python.is_file():
        command = [str(recovery_python), '-m', 'esptool', '--chip', 'esp32s3', '--port', port]
        if rom:
            command += ['--no-stub', '--baud', '115200']
        return command
    if rom:
        raise SystemExit('请先按 bench/README.md 的 ROM 排查步骤安装独立的 esptool 4.11。')
    info = json.loads(subprocess.check_output(['pio', 'system', 'info', '--json-output']))
    tool = Path(info['core_dir']['value']) / 'packages/tool-esptoolpy/esptool.py'
    if not tool.is_file():
        raise SystemExit('请先在 CatMate 目录运行 pio pkg install -e headless_s3 安装工具。')
    return [info['python_exe']['value'], str(tool), '--chip', 'esp32s3', '--port', port]


def probe(command):
    result = subprocess.run(command + ['flash_id'], stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    print(result.stdout, flush=True)
    if result.returncode and 'Unable to verify flash chip connection' in result.stdout:
        if '--no-stub' in command:
            raise SystemExit('ROM 也未能读取 Flash ID。请断电重接、手动进入下载模式并核对端口后重试 info --rom。')
        raise SystemExit('读取 Flash ID 时失去响应。请按 README 使用 info --rom 单独检查芯片自带下载器。')
    result.check_returncode()
    mac = re.search(r'^MAC:\s*([a-fA-F0-9:]{17})', result.stdout, re.MULTILINE)
    if not mac or not re.search(r'Detected flash size:\s*16\s*MB\b', result.stdout, re.I):
        raise SystemExit('无法确认 ESP32-S3 和 16 MB Flash，请核对板号、串口和连接。')
    return mac[1].replace(':', '').lower()


def validate(path, checksum):
    if not path.is_file() or not checksum.is_file():
        raise SystemExit(f'缺少文件或 SHA-256 校验文件：{path}')
    if sha256(path) != checksum.read_text().split()[0]:
        raise SystemExit(f'SHA-256 不匹配：{path}')


def backup(command, path, checksum, rom=False):
    if path.exists() or checksum.exists():
        validate(path, checksum)
        if path.stat().st_size != SIZE:
            raise SystemExit('原备份大小异常，请检查。')
        print(f'已保留本板的首次备份：{path}')
        return
    path.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
    # Publish only a complete backup verified against this board.
    fd, temp_name = tempfile.mkstemp(dir=path.parent, suffix='.part')
    os.close(fd)
    temp = Path(temp_name)
    try:
        # Keep the application stopped between reading and checking the original.
        reader = command + ['--after', 'no_reset']
        if rom:
            reader += ['read_flash', '--flash_size', '16MB']
        else:
            reader += ['-b', '460800', 'read_flash']
        subprocess.run(reader + ['0', hex(SIZE), str(temp)], check=True)
        if temp.stat().st_size != SIZE:
            raise SystemExit('读取长度异常，未保存备份。')
        subprocess.run(command + ['verify_flash','0',str(temp)], check=True)
        digest = sha256(temp)
        os.link(temp, path)  # Never overwrite an existing original.
        checksum.write_text(digest + '\n')
        print(f'已备份并校验：{path}')
    finally:
        temp.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['info', 'backup', *IMAGES, 'monitor', 'restore'])
    parser.add_argument('port', help='例如 /dev/cu.usbmodem1101')
    parser.add_argument('--rom', action='store_true',
                        help='使用芯片自带的 ROM 下载器及 115200 速率，跳过 RAM stub')
    args = parser.parse_args()
    if args.rom and args.action == 'monitor':
        parser.error('monitor 监听应用串口，无需 --rom')
    if args.action == 'monitor':
        subprocess.run(['pio','device','monitor','--port',args.port,'--baud','115200',
                        '--echo','--filter','log2file'], cwd=HERE.parent, check=True)
        return
    command = esptool_command(args.port, args.rom)
    mac = probe(command)
    path = Path.home() / 'CatMate-board-backups' / f'{mac}-original.bin'
    checksum = path.with_suffix('.sha256')
    if args.action == 'info':
        print(f'本板的原固件备份位置：{path}')
    elif args.action == 'backup':
        backup(command, path, checksum, args.rom)
    else:
        validate(path, checksum)
        if path.stat().st_size != SIZE:
            raise SystemExit('备份大小异常，未写入。')
        image = path
        if args.action in IMAGES:
            image = HERE / IMAGES[args.action]
            validate(image, image.with_suffix('.sha256'))
        writer = command if args.rom else command + ['-b', '460800']
        if args.action == 'restore':
            subprocess.run(writer + ['write_flash', '0', str(image)], check=True)
            return
        # esptool merge_bin fills gaps with 0xff. Skip the NVS sectors entirely.
        data = image.read_bytes()
        if not (0x10000 < len(data) <= 0x800000) or data[0x9000:0xe000] != b'\xff' * 0x5000:
            raise SystemExit('测试镜像与 N16R2 工程分区不匹配，未写入。')
        with tempfile.TemporaryDirectory() as folder:
            start = Path(folder) / 'boot.bin'
            app = Path(folder) / 'app.bin'
            start.write_bytes(data[:0x9000])
            app.write_bytes(data[0xe000:])
            subprocess.run(writer + ['write_flash', '0', str(start), '0xe000', str(app)], check=True)


if __name__ == '__main__':
    try:
        main()
    except (subprocess.CalledProcessError, OSError) as error:
        sys.exit(str(error))
