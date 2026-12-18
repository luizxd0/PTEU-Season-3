from build import here, INPUTS, base
import hashlib, json, os, subprocess, sys

new=json.loads((here/'hashes.json').read_text())
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def replace(src,dst,expected):
    stage=dst.with_suffix('.tier3.tmp')
    with stage.open('xb') as f:
        f.write(src.read_bytes())
        f.flush()
        os.fsync(f.fileno())
    assert sha(stage)==expected
    os.replace(stage,dst)
def check():
    for kind,dst in INPUTS.items():
        assert sha(dst)==new[kind],kind
    subprocess.run([str(here/'test.exe'),*map(str,INPUTS.values())],check=True)

def rollback():
    for kind,dst in INPUTS.items():
        if sha(dst)==new[kind]:
            replace(here/(kind+'.original.dll'),dst,base[kind])
        assert sha(dst)==base[kind]

def install():
    for kind,dst in INPUTS.items():
        assert sha(dst)==sha(here/(kind+'.original.dll'))==base[kind]
        assert sha(here/(kind+'.dll'))==new[kind]
    try:
        for kind,dst in INPUTS.items():
            replace(here/(kind+'.dll'),dst,new[kind])
        check()
    except BaseException:
        rollback()
        raise

if __name__=='__main__': {'install':install,'rollback':rollback,'check':check}[sys.argv[1]]()
