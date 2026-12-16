"""Verify a known V0.5 through V0.8 build and copy only its application payload. Never writes to a device."""
import hashlib
from pathlib import Path
import struct
import sys
import zipfile

BINARY = "Bruce-lilygo-t-embed-cc1101.bin"
BUILDS = {
    "2837299818d422ded94ea213fb4ce7b3462556bfd8100e06340ae5b333c13d3b": "f3a0f6d",
    "0c65d12e0dbaac0408199080057a292482941fbe718452c47e83696a6e343c96": "b03282b",
    "801d864c50f4f0318f958eb7b7d05152d13ccd348abcc6df8ca215b8e9357216": "b13cd2a",
    "a7bf44adbd0735206783655a150aea59163a3dc2dea4e806a0e58577db06839a": "7b49530",
}


def extract(path):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            if archive.getinfo(BINARY).file_size not in (4639680, 4650304, 4673312, 4683008):
                raise ValueError("Taille incorrecte")
            image = archive.read(BINARY)
    else:
        image = path.read_bytes()
    build = BUILDS.get(hashlib.sha256(image).hexdigest())
    if build is None:
        raise ValueError("Ce fichier ne correspond pas aux compilations vérifiées f3a0f6d, b03282b, b13cd2a et 7b49530")
    entry = struct.unpack_from("<HBBII", image, 0x8020)
    if entry != (0x50AA, 0, 0, 0x10000, 0x470000):
        raise ValueError("Table inattendue")
    app = image[entry[3]:]
    if len(app) > entry[4] or hashlib.sha256(app[:-32]).digest() != app[-32:]:
        raise ValueError("Application invalide")
    out = path.with_name(f"NEXUS-{build}-application-only-0x10000.bin")
    with out.open("xb") as file:
        file.write(app)
    return out


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("python3 extract_app.py archive.zip")
    print(extract(Path(sys.argv[1])))
