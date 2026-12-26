"""Builds the installer for players: the local Client folder and the launcher. Needs Inno Setup 6.

Usage: python game/BuildPlayerClient.py

Client is only read. Left out: accounts, characters, logs, clan image cache, backups and
modelling tools. game.ini is written with the general settings only, without LastAccount,
the local Server address or any per-character section.

The launcher comes from the PristonTale-Launcher folder beside this repository (build.ps1 there).
The finished installer is also shared at /updates, in C:\\PristonTale-Updates.
"""
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLIENT = ROOT / "Client"
OUTPUT = ROOT / "bin" / "PlayerClient"
LAUNCHER = ROOT.parent / "PristonTale-Launcher" / "target" / "release" / "PristonLauncher.exe"
UPDATES = ROOT.parent / "PristonTale-Updates"
GENERAL = ("Screen", "Graphics", "Camera", "Audio", "Game", "Personalization", "UI", "Login", "Skills")
REMOVE = {("Login", "Server"), ("Game", "LastAccount")}
REPLACE = {("Game", "EnableLootFilter"): "False", ("Personalization", "EnableEquipmentMinLevelFilter"): "False"}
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


def find_compiler() -> Path:
    for base in (os.environ.get("LOCALAPPDATA", "") + r"\Programs", os.environ.get("ProgramFiles(x86)", "")):
        compiler = Path(base) / "Inno Setup 6" / "ISCC.exe"
        if compiler.is_file():
            return compiler
    sys.exit('Inno Setup 6 is missing. Install it with "winget install JRSoftware.InnoSetup".')


def main():
    compiler = find_compiler()
    if not LAUNCHER.is_file():
        sys.exit(f"{LAUNCHER} is missing. Run build.ps1 in the launcher folder first.")
    setup = OUTPUT / "PristonTale-Setup.exe"
    escape = lambda path: str(path).replace("{", "{{")
    files = sorted(rel for f in CLIENT.rglob("*") if f.is_file() and wanted(rel := f.relative_to(CLIENT)))
    OUTPUT.mkdir(parents=True, exist_ok=True)
    # The shared copy is the same file on disk, so it must not be written over during downloads.
    setup.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        listing, ini = Path(temp) / "files.iss", Path(temp) / "game.ini"
        ini.write_bytes(player_ini())
        listing.write_text("".join(
            f'Source: "{escape(CLIENT / rel)}"; DestDir: "{{app}}\\{escape(rel.parent)}"; Flags: ignoreversion\n'
            for rel in files), "utf-8-sig")
        defines = {"Files": f'"{listing}"', "GameIni": ini, "Launcher": LAUNCHER, "Output": OUTPUT, "Version": time.strftime("%Y.%m.%d"),
                   "Icon": ROOT / "game" / "assets" / "installer" / "game.ico"}
        script = Path(temp) / "installer.iss"
        script.write_text("".join(
            f"#define {name} {value if name == 'Files' else chr(34) + str(value) + chr(34)}\n"
            for name, value in defines.items()) + (ROOT / "game" / "PlayerClient.iss").read_text("utf-8"), "utf-8-sig")
        subprocess.run([compiler, "/Qp", script], check=True)
    print(f"{setup}: {len(files) + 1} files, {setup.stat().st_size / 2**30:.2f} GB")
    if UPDATES.is_dir():
        shared, new = UPDATES / setup.name, UPDATES / "PristonTale-Setup.part"
        new.unlink(missing_ok=True)
        os.link(setup, new)  # Takes no extra space.
        os.replace(new, shared)
        print(f"Shared as {shared}")


if __name__ == "__main__":
    main()
