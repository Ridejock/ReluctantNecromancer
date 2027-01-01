#!/usr/bin/env python3
"""Check a release ZIP against the jam's published archive limits."""

import hashlib
import stat
import sys
import zipfile
from pathlib import Path, PurePosixPath

MIB = 1024 * 1024
MAX_COMPRESSED = 512 * MIB
MAX_UNPACKED = 2048 * MIB
MAX_FILE = 512 * MIB
MAX_ENTRIES = 10_000
MAX_RATIO = 200
FORBIDDEN = {
    ".zip", ".7z", ".rar", ".tar", ".gz", ".tgz", ".bz2", ".xz", ".zst",
    ".iso", ".img", ".vhd", ".vhdx", ".dmg",
}


def nested_signature(data):
    if data.startswith((b"PK\x03\x04", b"PK\x05\x06", b"7z\xbc\xaf\x27\x1c",
                        b"Rar!\x1a\x07", b"\x1f\x8b", b"\xfd7zXZ\x00",
                        b"\x28\xb5\x2f\xfd")):
        return True
    return data[257:262] == b"ustar"


def check(path, windows=True):
    errors = []
    size = path.stat().st_size
    if size > MAX_COMPRESSED:
        errors.append("ZIP exceeds 512 MiB.")
    with zipfile.ZipFile(path) as archive:
        entries = archive.infolist()
        names = [e.filename for e in entries]
        if len(entries) > MAX_ENTRIES:
            errors.append("ZIP contains more than 10,000 entries.")
        if len(set(names)) != len(names):
            errors.append("ZIP contains duplicate entry names.")
        total = sum(e.file_size for e in entries)
        if total > MAX_UNPACKED:
            errors.append("Unpacked files exceed 2 GiB.")
        if total > MAX_RATIO * max(size, 1):
            errors.append("Overall expansion exceeds 200x.")

        required = ["ReluctantNecromancer.exe" if windows else "ReluctantNecromancer", ".itch.toml",
                    "THIRD_PARTY_LICENSES.txt", "CREDITS.md"]
        for name in required:
            if name not in names:
                errors.append(f"Missing root file: {name}")
        if windows and not any(n.startswith("shaders/") and n.endswith(".dxil") for n in names):
            errors.append("Missing Direct3D 12 (.dxil) shaders.")

        for e in entries:
            name = e.filename
            parts = PurePosixPath(name)
            if parts.is_absolute() or ".." in parts.parts or "\\" in name or ":" in name:
                errors.append(f"Unsafe path: {name}")
            if e.file_size > MAX_FILE:
                errors.append(f"File exceeds 512 MiB: {name}")
            if e.file_size > MAX_RATIO * max(e.compress_size, 1):
                errors.append(f"Expansion exceeds 200x: {name}")
            if e.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                errors.append(f"Unsupported compression: {name}")
            if e.flag_bits & 1:
                errors.append(f"Encrypted file: {name}")
                continue
            mode = e.external_attr >> 16
            if stat.S_ISLNK(mode):
                errors.append(f"File link: {name}")
            if e.is_dir():
                continue
            if parts.suffix.lower() in FORBIDDEN:
                errors.append(f"Nested archive or disk image: {name}")
            elif e.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                with archive.open(e) as f:
                    if nested_signature(f.read(512)):
                        errors.append(f"Nested archive content: {name}")
        if not errors:
            bad = archive.testzip()
            if bad:
                errors.append(f"Corrupt file: {bad}")
    return errors


def main():
    args = sys.argv[1:]
    windows = True
    if args and args[0] == "--linux":
        windows = False
        args = args[1:]
    if len(args) != 1:
        print("Usage: check_package.py [--linux] <release.zip>", file=sys.stderr)
        return 2
    path = Path(args[0])
    matches = sorted(path.parent.glob(path.name))
    if len(matches) != 1:
        print(f"Expected one release ZIP matching {path}, found {len(matches)}.", file=sys.stderr)
        return 1
    path = matches[0]
    try:
        errors = check(path, windows)
    except (OSError, zipfile.BadZipFile, RuntimeError) as error:
        print(f"{path}: {error}", file=sys.stderr)
        return 1
    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    with path.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    print(f"OK: {path}\nSHA-256: {digest}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
