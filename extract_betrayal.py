#!/usr/bin/env python3
"""Prepare an SD card for the native Betrayal DSi build.

Run: python extract_betrayal.py "K800i-1.4.20.jar" "E:/"
Then copy betrayal-dsi.nds to the same SD card and launch it in DSi mode.

Resource bank layout follows the upstream handheld port by Akrgood and
LokiDSx. Attribution and notices are at
https://github.com/LokiDSx/GoW-Betrayal-PSVita/blob/master/NOTICE.md
"""

import argparse
from collections import Counter
from pathlib import Path
from tempfile import NamedTemporaryFile
from zipfile import BadZipFile, ZipFile


BANKS = tuple(f"RP{i}" for i in range(1, 34) if i not in (11, 31))
MANIFEST = "META-INF/MANIFEST.MF"
MAX_BANK_BYTES = 1024 * 1024


def read_banks(jar):
    with ZipFile(jar) as archive:
        entries = Counter(archive.namelist())
        if entries[MANIFEST] != 1 or archive.getinfo(MANIFEST).file_size > 65536:
            raise ValueError("Expected one valid MIDlet manifest")
        manifest = archive.read(MANIFEST).splitlines()
        if b"MIDlet-Version: 1.4.20" not in manifest:
            raise ValueError("Expected the Sony Ericsson K800i MIDlet version 1.4.20")

        banks = {}
        for name in BANKS:
            if entries[name] != 1 or not 3 <= archive.getinfo(name).file_size <= MAX_BANK_BYTES:
                raise ValueError(f"Missing, duplicate, or invalid resource bank {name}")
            banks[name] = archive.read(name)
        if banks["RP19"][1:3] != b"\x00\x02":
            raise ValueError("RP19 does not match the K800i resource layout")
        return banks


def write_file(path, data):
    with NamedTemporaryFile(dir=path.parent, prefix=f".{path.name}-", delete=False) as temp:
        staged = Path(temp.name)
        try:
            temp.write(data)
            temp.close()
            staged.replace(path)
        finally:
            temp.close()
            staged.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("jar", type=Path, help="local K800i v1.4.20 JAR")
    parser.add_argument("sd_root", type=Path, help="SD card root or a staging directory")
    args = parser.parse_args()
    try:
        banks = read_banks(args.jar)
        data_dir = args.sd_root / "gow-betrayal" / "data"
        data_dir.mkdir(parents=True, exist_ok=True)
        for name, data in banks.items():
            write_file(data_dir / name, data)
    except (BadZipFile, OSError, RuntimeError, ValueError) as error:
        parser.exit(1, f"Extraction failed: {error}\n")
    print(f"Extracted {len(banks)} banks to {data_dir}")


if __name__ == "__main__":
    main()

