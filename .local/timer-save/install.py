"""Install the tested timer call change for the next startup. Leave running processes alone."""
from build import paths,here,before,digest,build
import os, json,subprocess
after=json.loads((here/'hashes.json').read_text())
def check(path,expected):
    if digest(path.read_bytes())!=expected:raise RuntimeError(f'Unexpected build {path}')
def install():
    if not __debug__:raise RuntimeError('Run with assertions enabled')
    pending={}
    placed=[]
    try:
        for key,path in paths.items():
            backup=here/(key+'.before.dll')
            tmp=here/(key+'.staged.dll')
            check(path,before[key])
            if backup.exists():raise FileExistsError(backup)
            data=build(path.read_bytes())
            if digest(data)!=after[key] or data!=(here/(key+'.dll')).read_bytes():raise RuntimeError(key)
            with tmp.open('xb') as f:
                pending[key]=tmp
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
        subprocess.run([str(here/'test.exe')],cwd=here,check=True)
        for key,path in paths.items():
            backup=here/(key+'.before.dll')
            check(path,before[key])
            check(pending[key],after[key])
            # Same-volume rename keeps any mapped DLL alive until normal server exit.
            os.rename(path,backup)
            try:
                os.rename(pending[key],path)
            except:
                os.rename(backup,path)
                raise
            placed.append(key)
            check(path,after[key])
            check(backup,before[key])
            print('Installed and verified',path)
    except:
        for key in reversed(placed):
            path=paths[key]
            check(path,after[key])
            os.replace(here/(key+'.before.dll'),path)
        raise
    finally:
        for tmp in pending.values():tmp.unlink(missing_ok=True)
if __name__=='__main__':install()
