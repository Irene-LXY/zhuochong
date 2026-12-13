"""Use the same pinned LVGL archive as the Mac simulator."""
Import("env")
import hashlib
import json
from pathlib import Path
import tarfile
from tempfile import TemporaryDirectory

project = Path(env.subst('$PROJECT_DIR')).resolve()
app = (project / env.GetProjectOption("custom_catmate_dir", ".")).resolve()
if app == project:
    lib_dir = Path(env.GetProjectConfig().get('platformio','lib_dir'))
else:
    lib_dir = Path(env.subst('$PROJECT_LIBDEPS_DIR/$PIOENV'))
name = 'lvgl-8.3.1'
library = lib_dir / name
if not (library / 'library.json').is_file():
    archive = app / 'vendor' / (name + '.tgz')
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != 'df4d6b69c89a0c89e911e343e6fd38c9db5f526df558d2bcfc678e7d8a27df67':
        raise RuntimeError('LVGL archive checksum mismatch')
    lib_dir.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=lib_dir) as work:
        with tarfile.open(archive) as tar:
            tar.extractall(work)
        unpacked = Path(work) / name
        (unpacked / 'library.json').write_text(json.dumps({
            'name':'lvgl', 'version':'8.3.1', 'build':{'includeDir':'.', 'srcDir':'src'}
        }))
        unpacked.rename(library)

# In ChappieCore build the application and artwork, never the simulator or benchmarks.
if app != project:
    env.Append(CPPPATH=[str(app / 'src'), str(library)])
    env.BuildSources('$BUILD_DIR/catmate', str(app), '+<src/ui.cpp> +<assets/*.c>')
