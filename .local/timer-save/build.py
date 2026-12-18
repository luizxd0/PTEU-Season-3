"""Bring just the guarded timer save in the local 32-bit builds in line with itemserver.cpp."""
from pathlib import Path
from hashlib import sha256
from struct import pack, pack_into
import json,sys

here=Path(__file__).resolve().parent
root=here.parents[1]
sys.path.insert(0,str(here.parent/'vamp-quest-fix'))
from patch_quests import Image
classic=here.parent/'classic-rewards'
before=json.loads((classic/'hashes.json').read_text())
paths={k:root/'Server-Files'/(k+'-server')/'server.dll' for k in ('login','game')}
def digest(b): return sha256(b).hexdigest()

def build(data):
    # All four bindings, the SQL condition and connection cleanup stay intact.
    # Keep ECX = ESI. Use nine bytes of unused padding between functions to
    # supply the extra false argument required by SQLConnection::Execute.
    img=Image(data)
    off=img.offset(0x147158)
    assert data[off:].startswith(b'UPDATE CharacterItemTimer SET TimeLeft=? WHERE CharacterID=? AND ItemTimerType=? AND TimeLeft>=?\0')
    def call(site,fn): return b'\xe8'+pack('<i',fn-site-5)
    def jump(site,target): return b'\xeb'+pack('<b',target-site-2)
    img.replace(0x6e081,call(0x6e081,0xe59b0),jump(0x6e081,0x6e0b5)+b'\x90'*3)
    shim=b'\x6a\x00'+call(0x6e0b7,0xe5ac0)+jump(0x6e0bc,0x6e086)
    img.replace(0x6e0b5,b'\xcc'*len(shim),shim)
    return bytes(img.data)

def fixture(data,folder):
    # Test copies only. Disable host initialization and TLS callbacks.
    img=Image(data)
    pack_into('<I',img.data,img.optional+16,0)
    pack_into('<II',img.data,img.optional+96+8*9,0,0)
    folder.mkdir(exist_ok=True)
    (folder/'server.dll').write_bytes(img.data)

if __name__=='__main__':
    if not __debug__: raise RuntimeError('Run with assertions enabled')
    hashes={}
    for k in paths:
        src=(classic/(k+'.dll')).read_bytes()
        if digest(src)!=before[k]: raise RuntimeError('Unexpected original '+k)
        out=build(src)
        (here/(k+'.dll')).write_bytes(out)
        hashes[k]=digest(out)
        fixture(src,here/('old-'+k))
        fixture(out,here/('test-'+k))
    (here/'hashes.json').write_text(json.dumps(hashes,indent=2))
    print(hashes)
