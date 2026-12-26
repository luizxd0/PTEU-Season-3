"""Builds the client download for players from the local Client folder.

Usage: python game/BuildPlayerClient.py [output.zip]

Client is only read. Left out: accounts, characters, logs, clan image cache, backups and
modelling tools. game.ini is written with the general settings only, without LastAccount,
the local Server address or any per-character section.
"""
import os
import sys
import time
import zipfile
import zlib
from collections import deque
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLIENT = ROOT / "Client"
FOLDER = "PristonServer"
GENERAL = ("Screen", "Graphics", "Camera", "Audio", "Game", "Personalization", "UI", "Login", "Skills")
REMOVE = {("Login", "Server"), ("Game", "LastAccount")}
REPLACE = {("Game", "EnableLootFilter"): "False", ("Personalization", "EnableEquipmentMinLevelFilter"): "False"}
EMPTY = ("save/data", "save/clanDATA", "save/logs", "save/crash", "save/screenshots")
ROOT_FILES = {"game.exe", "game.dll", "classicclient.dll"}
DROP_SUFFIX = {".psd", ".bak", ".zip", ".rar", ".7z", ".log", ".dmp", ".pdb"}


def wanted(rel: Path) -> bool:
    parts = [p.lower() for p in rel.parts]
    name = parts[-1]
    if len(parts) == 1:
        return name in ROOT_FILES
    if parts[0] == "save" or parts[:2] == ["image", "clandata"]:
        return False
    if name == "thumbs.db" or ".before-" in name or rel.suffix.lower() in DROP_SUFFIX:
        return False
    return rel.suffix.lower() != ".exe" or parts[0] == "directx"


def player_ini() -> bytes:
    out, section = [], None
    for line in (CLIENT / "game.ini").read_text("latin-1").splitlines():
        if line.startswith("["):
            section = line.strip("[] ")
        if section not in GENERAL:
            continue
        key = line.split("=", 1)[0].strip()
        if (section, key) in REMOVE:
            continue
        if (section, key) in REPLACE:
            line = f"{key}={REPLACE[section, key]}"
        out.append(line)
    return ("\r\n".join(out) + "\r\n").encode("latin-1")


def pack(rel: str, data: bytes, when):
    info = zipfile.ZipInfo(f"{FOLDER}/{rel}", when)
    deflate = zlib.compressobj(6, zlib.DEFLATED, -15)
    body = deflate.compress(data) + deflate.flush()
    info.compress_type = zipfile.ZIP_DEFLATED
    if len(body) >= len(data):
        body, info.compress_type = data, zipfile.ZIP_STORED
    info.CRC, info.file_size, info.compress_size = zlib.crc32(data), len(data), len(body)
    info.external_attr = 0o644 << 16
    return info, body


def pack_file(rel: Path):
    path = CLIENT / rel
    when = max(time.localtime(path.stat().st_mtime)[:6], (1980, 1, 1, 0, 0, 0))
    return pack(rel.as_posix(), path.read_bytes(), when)


def append(archive: zipfile.ZipFile, info: zipfile.ZipInfo, body: bytes):
    # The data is already compressed, so it is written as it is.
    info.header_offset = archive.fp.tell()
    archive.fp.write(info.FileHeader())
    archive.fp.write(body)
    archive.start_dir = archive.fp.tell()
    archive.filelist.append(info)
    archive.NameToInfo[info.filename] = info
    archive._didModify = True


def main():
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "bin" / "PlayerClient" / f"{FOLDER}.zip"
    target.parent.mkdir(parents=True, exist_ok=True)
    partial = target.with_suffix(".partial")
    files = sorted(rel for f in CLIENT.rglob("*") if f.is_file() and wanted(rel := f.relative_to(CLIENT)))
    workers = max(2, (os.cpu_count() or 4) // 2)
    try:
        with zipfile.ZipFile(partial, "w") as archive, ThreadPoolExecutor(workers) as pool:
            append(archive, *pack("game.ini", player_ini(), time.localtime()[:6]))
            for folder in EMPTY:
                archive.mkdir(f"{FOLDER}/{folder}")
            waiting = deque()
            for rel in files:
                waiting.append(pool.submit(pack_file, rel))
                if len(waiting) >= workers * 4:
                    append(archive, *waiting.popleft().result())
            while waiting:
                append(archive, *waiting.popleft().result())
        os.replace(partial, target)
    finally:
        partial.unlink(missing_ok=True)
    print(f"{target}: {len(files) + 1} files, {target.stat().st_size / 2**30:.2f} GB")


if __name__ == "__main__":
    main()
