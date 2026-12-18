from pathlib import Path
import hashlib
import os
import subprocess
import sys

sys.path.insert(0, str(Path(".local/vamp-quest-fix").resolve()))
from patch_quests import INPUTS, EXPECTED, ROOT

NEW_HASHES = {
    "login": "6a333f208e10fbe8935f7bf136fd78c9809aec7d125a64807d464aaad5a790ce",
    "game": "c4d4adc4d9d7ae19a9a63a2779f73b1bb40739cb5945edc13e1b04adca1fdd35",
    "client": "5706c87da6da66c88570f4543e5520c3b883897d6ca3842925e473ebd8e4db30",
}
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def install():
    staged = {}
    installed = []
    for kind, path in INPUTS.items():
        source = ROOT / f"{kind}.dll"
        backup = ROOT / f"{kind}.original.dll"
        assert digest(path) == EXPECTED[kind]
        assert digest(backup) == EXPECTED[kind]
        assert digest(source) == NEW_HASHES[kind]
        stage = path.with_suffix(".quest-stage.dll")
        with stage.open("xb") as stream:
            stream.write(source.read_bytes())
            stream.flush()
            os.fsync(stream.fileno())
        staged[kind] = stage
    try:
        for kind, path in INPUTS.items():
            os.replace(staged[kind], path)
            installed.append(kind)
            assert digest(path) == NEW_HASHES[kind]
    except BaseException:
        for kind in reversed(installed):
            stage = INPUTS[kind].with_suffix(".quest-rollback.dll")
            with stage.open("xb") as stream:
                stream.write((ROOT / f"{kind}.original.dll").read_bytes())
            os.replace(stage, INPUTS[kind])
        raise
    for kind, path in INPUTS.items():
        print("Installed", kind, path)
    subprocess.run([str(ROOT / "test.exe"), str(INPUTS["login"]), str(INPUTS["game"]), str(INPUTS["client"])],
                   check=True)
if __name__ == "__main__":
    install()
