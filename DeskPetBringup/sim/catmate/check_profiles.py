"""Check resolved PlatformIO values (including inherited benchmark settings)."""
import json
from pathlib import Path
import subprocess

repo = Path(__file__).resolve().parents[3]
fw = repo / "Chappie-Core/5.Firmware/SourceCode/ChappieCore"
for folder, profiles in [(repo / "CatMate", ("headless_s3", "logic_s3", "spi_s3")),
                         (fw, ("catmate_n16r2",))]:
    config = dict(json.loads(subprocess.check_output(
        ["pio", "project", "config", "--json-output"], cwd=folder)))
    for profile in profiles:
        opts = dict(config["env:" + profile])
        assert opts["board_build.arduino.memory_type"] == "qio_qspi", profile
        assert opts["board_build.psram_type"] == "qspi", profile
        assert opts["board_build.flash_size"] == opts["board_upload.flash_size"] == "16MB", profile
        assert "-DBOARD_HAS_PSRAM" in opts["build_flags"], profile
        assert (folder / opts["board_build.partitions"]).resolve() == fw / "partitions.csv", profile
        print("PASS", profile, "16MB flash / Quad PSRAM / shared partitions")
