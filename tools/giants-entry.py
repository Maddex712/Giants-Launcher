"""Make the installed game shortcut reopen Giants Launcher, even from Android Home."""
import hashlib
from pathlib import Path
import sys
from zipfile import ZipFile

kit, dex = map(Path, sys.argv[1:])
root = "skylanders-kit-android-arm64/"
entry = "android/classes.dex"
replacement = dex.read_bytes()
output = kit.with_suffix(".tmp")
with ZipFile(kit) as src:
    old = src.read(root + entry)
    index = src.read(root + "files.sha256")
    def record(data):
        return hashlib.sha256(data).hexdigest().encode() + b"  " + entry.encode()
    if index.count(record(old)) != 1:
        raise ValueError("Unexpected Android entry in kit manifest")
    if old == replacement:
        sys.exit(0)
    changes = {root + entry: replacement,
               root + "files.sha256": index.replace(record(old), record(replacement))}
    with ZipFile(output, "w") as out:
        for info in src.infolist():
            data = changes.get(info.filename)
            out.writestr(info, src.read(info) if data is None else data)
output.replace(kit)
