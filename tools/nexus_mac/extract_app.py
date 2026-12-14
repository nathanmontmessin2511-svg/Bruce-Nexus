"""Verify the V0.5 build and copy only its application payload. Never writes to a device."""
import hashlib
from pathlib import Path
import struct
import sys
import zipfile

BUILD = "f3a0f6d"
BINARY = "Bruce-lilygo-t-embed-cc1101.bin"
DIGEST = "2837299818d422ded94ea213fb4ce7b3462556bfd8100e06340ae5b333c13d3b"


def extract(path):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            if archive.getinfo(BINARY).file_size != 4639680:
                raise ValueError("Taille incorrecte")
            image = archive.read(BINARY)
    else:
        image = path.read_bytes()
    if hashlib.sha256(image).hexdigest() != DIGEST:
        raise ValueError("Ce fichier ne correspond pas au binaire GitHub f3a0f6d")
    entry = struct.unpack_from("<HBBII", image, 0x8020)
    if entry != (0x50AA, 0, 0, 0x10000, 0x470000):
        raise ValueError("Table inattendue")
    app = image[entry[3]:]
    if len(app) > entry[4] or hashlib.sha256(app[:-32]).digest() != app[-32:]:
        raise ValueError("Application invalide")
    out = path.with_name(f"NEXUS-{BUILD}-application-only-0x10000.bin")
    with out.open("xb") as file:
        file.write(app)
    return out


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("python3 extract_app.py archive.zip")
    print(extract(Path(sys.argv[1])))
