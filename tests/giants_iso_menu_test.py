"""Check the packaged launcher and, optionally, the game APK created by its ISO installer.

Run after apksigner verify. These checks cover the shipped entry points and the
kit index. A real Android launch is still needed to exercise native menu binding.
"""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import sys
from zipfile import ZipFile, ZIP_STORED


def check_launcher(path):
    with ZipFile(path) as launcher:
        for lib in ("giantsback", "giantsui"):
            assert launcher.getinfo(f"lib/arm64-v8a/lib{lib}.so").file_size
        java = launcher.read("classes.dex")
        assert b"GiantsFactory$Standalone;" not in java
        assert b"org.arkeyan.game.StartActivity" not in java
        assert b"Lorg/arkeyan/launcher/GiantsActivity;" in java
        archive = BytesIO(launcher.read("assets/kit.zip"))
    with ZipFile(archive) as kit:
        root = "skylanders-kit-android-arm64/"
        stub = kit.read(root + "android/classes.dex")
        records = kit.read(root + "files.sha256").splitlines()
        row = sha256(stub).hexdigest().encode() + b"  android/classes.dex"
        assert [r for r in records if r.endswith(b"  android/classes.dex")] == [row]
    for activity in (b"StartActivity", b"GameActivity"):
        assert b"Lorg/arkeyan/game/" + activity + b";" in stub
    assert b"dev.maddex.giants" in stub and b"org.arkeyan.launcher.StartActivity" in stub
    assert b"SDLActivity" not in stub
    return stub


def check_game(path, stub):
    with ZipFile(path) as game:
        assert game.read("classes.dex") == stub, "Installed shortcut differs from launcher kit"
        native = [f for f in game.infolist() if f.filename.endswith(".so")]
        assert len(native) == 1 and native[0].filename == "lib/arm64-v8a/libgame.so"
        assert native[0].compress_type == ZIP_STORED and native[0].file_size > 0


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        raise SystemExit("Usage: python3 tests/giants_iso_menu_test.py launcher.apk [game.apk]")
    shortcut = check_launcher(Path(sys.argv[1]))
    if len(sys.argv) == 3:
        check_game(Path(sys.argv[2]), shortcut)
    print("PASS Giants menu packaging")
