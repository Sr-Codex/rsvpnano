"""Build the approved habit glyphs into the Rev2 firmware and its host targets."""
import subprocess
import sys
from pathlib import Path

Import("env")

targets = ("waveshare_esp32s3_touch_lcd_349_rev2", "native_sim", "native_test")
if env.subst("$PIOENV") in targets and not env.IsCleanTarget():
    tools = Path(env.subst("$PROJECT_DIR")) / "tools"
    output = Path(env.subst("$BUILD_DIR")) / "generated" / "ColmeiaIcons8.generated.inc"
    subprocess.run([sys.executable, str(tools / "generate_colmeia_icons8.py"), "--output", str(output)], check=True)
    env.AppendUnique(CPPDEFINES=["LUME_COLMEIA_ICONS8"])
