"""Make the drop-in Windows build. Local photos and previews stay out of the ZIP."""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile
import hashlib

base = Path(__file__).resolve().parent
bundle = base / "build/Keyside-v0.3.2-test.1-win64.zip"
files = {
    "plugins/Keyside.asi": "build/Keyside.asi",
    "README.md": "README.md",
    "Install.ps1": "Install.ps1",
    "LOCATIONS.md": "LOCATIONS.md",
    "VISE-LICENSE.txt": "sdk/VISE-LICENSE.txt",
    "HOME-SWEET-HOME-LICENSE.txt": "HOME-SWEET-HOME-LICENSE.txt",
    "listings.json": "src/catalog.json",
}
with ZipFile(bundle, "w", ZIP_DEFLATED, compresslevel=9) as out:
    for name, source in files.items():
        out.write(base / source, name)
with ZipFile(bundle, "r") as data:
    assert data.testzip() is None and set(data.namelist()) == set(files)
    for name, source in files.items():
        assert data.read(name) == (base / source).read_bytes()
print(bundle.name, hashlib.sha256(bundle.read_bytes()).hexdigest())
