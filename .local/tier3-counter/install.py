import sys, json, os
from build import here,base,INPUTS,extras,digest
base=json.loads((here.parent/'classic-rewards'/'hashes.json').read_text())
paths={'clientExt':extras['clientExt'],'client':INPUTS['client']}
extras={}
if sys.argv[1]=='install':
    for k,path in paths.items():
        bak=here/(k+'.before')
        data=path.read_bytes()
        if digest(data)!=base[k]: raise RuntimeError('Unexpected input '+str(path))
        if not bak.exists():bak.write_bytes(data)
        if bak.read_bytes()!=data:raise RuntimeError('Unexpected backup')

hashes=json.loads((here/'hashes.json').read_text())
def verify(installed):
    for k,p in paths.items():
        if not installed and k in extras:
            if p.exists(): raise RuntimeError(str(p)+' already exists')
        elif digest(p.read_bytes())!=(hashes if installed else base)[k]:
            raise RuntimeError('Unexpected version '+str(p))
def change(install):
    verify(not install)
    written=[]
    temps=[]
    prior={k:p.read_bytes() if p.exists() else None for k,p in paths.items()}
    try:
        pending={}
        for k,p in paths.items():
            if not install and k in extras:
                pending[k]=None
                continue
            src=here/(p.name if install else k+'.before')
            data=src.read_bytes()
            if digest(data)!=(hashes if install else base)[k]:raise RuntimeError(str(src))
            tmp=p.with_suffix(p.suffix+'.classic.tmp')
            with tmp.open('xb') as out:
                temps.append(tmp)
                out.write(data)
            pending[k]=tmp
        verify(not install)
        for k in paths if install else reversed(paths):
            p=paths[k]
            if pending[k] is None:p.unlink()
            else:os.replace(pending[k],p)
            written.append(k)
        verify(install)
    except:
        for k in reversed(written):
            p=paths[k]
            if prior[k] is None:
                if digest(p.read_bytes())==hashes[k]:p.unlink()
            else:
                tmp=p.with_suffix(p.suffix+'.classic.restore')
                with tmp.open('xb') as out:out.write(prior[k])
                os.replace(tmp,p)
        raise
    finally:
        for tmp in temps:tmp.unlink(missing_ok=True)
mode=sys.argv[1]
if mode in ('install','rollback'):change(mode=='install')
elif mode in ('check','before'):verify(mode=='check')
else:raise ValueError(mode)
print(mode,'verified',len(paths),'targets')
