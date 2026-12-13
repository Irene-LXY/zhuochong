"""PlatformIO custom target: package the same image addresses used by upload."""
Import("env")
import hashlib
import subprocess
from pathlib import Path


def package_image(source, target, env):
    bench = Path(env.subst('$PROJECT_DIR')) / 'bench'
    name = 'catmate-n16r2-' + env['PIOENV'].replace('_', '-')
    output = bench / (name + '.bin')
    temp = output.with_suffix('.tmp')
    esptool = Path(env.PioPlatform().get_package_dir('tool-esptoolpy')) / 'esptool.py'
    cmd = [env.subst('$PYTHONEXE'), str(esptool), '--chip', 'esp32s3', 'merge_bin',
           '-o', str(temp), '--flash_size', env.BoardConfig().get('upload.flash_size'),
           '--flash_mode', env.subst('${__get_board_flash_mode(__env__)}'),
           '--flash_freq', env.subst('${__get_board_f_image(__env__)}')]
    for offset, image in env['FLASH_EXTRA_IMAGES']:
        cmd.extend([str(offset), env.subst(str(image))])
    cmd.extend([env.subst('$ESP32_APP_OFFSET'), env.subst('$BUILD_DIR/${PROGNAME}.bin')])
    subprocess.run(cmd, check=True)
    digest = hashlib.sha256(temp.read_bytes()).hexdigest()
    temp.replace(output)
    output.with_suffix('.sha256').write_text(f'{digest}  {output.name}\n')


env.AddCustomTarget('bench_image', '$BUILD_DIR/${PROGNAME}.bin', package_image,
                    title='Package CatMate benchmark', description='Build merged ESP32-S3 image and checksum')
