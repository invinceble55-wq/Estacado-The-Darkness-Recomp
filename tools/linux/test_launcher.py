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

    dialog = root / "dialog"
    kde = root / "kdialog"
    gnome = root / "zenity"
    kde.write_text("#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$HOME/dialog\"\n")
    kde.chmod(0o755)
    env["DISPLAY"] = ":mock"
    run("--help")
    run("--check", code=1)
    assert not dialog.exists()
    run(code=1)
    assert "entire Estacado Proton package" in dialog.read_text()
    dialog.unlink()
    for filename in ("TheDarkness.exe", "TheDarknessSettings.exe", "rexgpu-xenos.dll",
                     "rexruntime.dll", "mspack_lzx.dll", "TheDarkness.package.toml",
                     "TheDarkness.pc.example.toml", "presets/steam_deck_800p_compatibility.toml"):
        (package / filename).parent.mkdir(exist_ok=True)
        (package / filename).touch()
    run("--check", code=1)
    assert not dialog.exists()
    run(code=1)
    assert "umu-launcher" in dialog.read_text() and "TheDarknessSettings.exe" in dialog.read_text()
    dialog.unlink()
    kde.rename(gnome)
    del env["DISPLAY"]
    run(code=1)
    assert not dialog.exists()
    env["WAYLAND_DISPLAY"] = "mock"
    env["ESTACADO_NO_DIALOG"] = "1"
    run(code=1)
    assert not dialog.exists()
    del env["ESTACADO_NO_DIALOG"]
    run(code=1)
    assert "--no-markup" in dialog.read_text().splitlines() and "umu-launcher" in dialog.read_text()
    dialog.unlink()
    del env["WAYLAND_DISPLAY"]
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
