"""Run on Linux with python3 tools/linux/test_launcher.py /path/to/estacado."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    package = root / "Player & settings"
    package.mkdir()
    exe = package / "estacado"
    shutil.copy(sys.argv[1], exe)
    runner = root / "umu-run"
    data = root / "user data"
    env = dict(PATH=tmp, HOME=tmp, XDG_DATA_HOME=str(data))

    def run(*args, code=0):
        p = subprocess.run([str(exe), *args], env=env, cwd=root, text=True,
                           capture_output=True, timeout=10)
        assert p.returncode == code, (args, p.returncode, p.stdout, p.stderr)
        return p.stdout.splitlines()

    run("--help")
    run("--check", code=1)
    for filename in ("TheDarkness.exe", "TheDarknessSettings.exe", "rexgpu-xenos.dll",
                     "rexruntime.dll", "mspack_lzx.dll", "TheDarkness.package.toml",
                     "TheDarkness.pc.example.toml", "presets/steam_deck_800p_compatibility.toml"):
        (package / filename).parent.mkdir(exist_ok=True)
        (package / filename).touch()
    run("--check", code=1)
    runner.write_text("""#!/bin/sh
printf '%s\\n' "$PWD" "$WINEPREFIX" "$STEAM_COMPAT_DATA_PATH" "$@"
""")
    runner.chmod(0o755)
    run("--check")
    assert not data.exists()
    run("--play", "--check", code=1)
    run("--proton", "relative", code=1)
    assert run()[-4:] == [str(package), str(data / "Estacado/pfx"), "",
                          str(package / "TheDarknessSettings.exe")]
    assert run("--play")[-1] == str(package / "TheDarkness.exe")
    env["ESTACADO_DATA_DIR"] = "relative"
    run(code=1)
    env["ESTACADO_DATA_DIR"] = str(root / "prefix & data")
    assert run("--proton", str(runner), "--play")[-5:] == [
        str(package), "", env["ESTACADO_DATA_DIR"], "run", str(package / "TheDarkness.exe")]
    print("Linux launcher checks passed")
