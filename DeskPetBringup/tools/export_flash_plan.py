# Executed by PlatformIO/SCons after framework initialization.
Import("env")
import json
from pathlib import Path

def export_plan(source, target, env):
    images=[{'address':str(address),'source':env.subst(str(path))}
            for address,path in env.get('FLASH_EXTRA_IMAGES',[])]
    images.append({'address':env.subst('$ESP32_APP_OFFSET'),
                   'source':env.subst('$BUILD_DIR/${PROGNAME}.bin')})
    # PlatformIO intentionally encodes DIO in the boot image even for QIO runtime.
    result={'chip':'esp32s3','flash_size':env.BoardConfig().get('upload.flash_size'),
            'flash_mode':env.subst('${__get_board_flash_mode(__env__)}'),
            'flash_freq':env.subst('${__get_board_f_image(__env__)}'),
            'images':images,'hardware_tested':False}
    Path(env.subst('$BUILD_DIR/flash_plan.json')).write_text(json.dumps(result,indent=2),encoding='utf-8')

env.AddPostAction('$BUILD_DIR/${PROGNAME}.bin',export_plan)
