from pathlib import Path
import hashlib,sys,json
from struct import pack,pack_into,unpack_from
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'vamp-quest-fix'))
from patch_quests import Image,INPUTS,jump
base=json.loads((here.parent/'tier3-classic-flow'/'hashes.json').read_text())
INPUTS=dict(INPUTS,exe=Path('Client/Game.exe'))
base['exe']='4ae7e912630633beee4154c1ca8fdb76489dcecd41504a150474f4d7b652b634'
extras={'clientExt':Path('Client/ClassicClient.dll'),'loginExt':Path('Server-Files/login-server/ClassicServer.dll'),'gameExt':Path('Server-Files/game-server/ClassicServer.dll')}
def digest(data):return hashlib.sha256(data).hexdigest()
def call(site,entry):return b'\xe8'+pack('<i',entry-site-5)
def dll(orig,kind):
    img=Image(orig)
    client=kind=='client'
    lib=b'ClassicClient.dll' if client else b'ClassicServer.dll'
    names=['Lifetime','TrialStatus','Health','Progress'] if client else ['Completed','Master','RemoveCharacter']
    # Preserve original imports, including their IAT addresses. Add a separate RW data page.
    table,size=unpack_from('<II',orig,img.optional+104)
    old=orig[img.offset(table):img.offset(table)+size]
    assert size%20==0 and old[-20:]==bytes(20)
    data=bytearray(old)+bytes(20)
    start=img.next_rva
    def add(b):
        if len(data)%2:data.append(0)
        ptr=start+len(data);data.extend(b);return ptr
    module=add(lib+b'\0')
    symbols=[add(b'\0\0'+n.encode()+b'\0') for n in names]+[0]
    while len(data)%4:data.append(0)
    lookup=pack('<'+'I'*len(symbols),*symbols)
    oft=add(lookup);iat=add(lookup)
    pack_into('<IIIII',data,size-20,oft,0,0,module,iat)
    pack_into('<II',img.data,img.optional+104,start,size+20)
    header=img.first+img.count*40
    img.append_code(b'.locald',data)
    pack_into('<I',img.data,header+36,0xc0000040)
    raw=unpack_from('<I',img.data,header+16)[0]
    for at,delta in [(4,-raw),(8,raw)]:
        pack_into('<I',img.data,img.optional+at,unpack_from('<I',img.data,img.optional+at)[0]+delta)
    img=Image(bytes(img.data));code=bytearray()
    def pc():return img.next_rva+len(code)
    def emit(b):code.extend(b)
    def dispatch(name):
        # call/pop to get EIP. Keep the caller's arguments and stack intact.
        addr=pc()
        emit(b'\xe8\0\0\0\0\x58\xff\xa0'+pack('<i',iat+4*names.index(name)-addr-5))
        return addr
    functions={n:dispatch(n) for n in names}
    def redirect(site,old,n):
        img.replace(site,call(site,old),call(site,functions[n]))
    def bridge(site,original,pre,n):
        old=bytes.fromhex(original)
        img.replace(site,old,jump(site,pc())+b'\x90'*(len(old)-5))
        emit(b'\x9c\x60'+bytes.fromhex(pre))
        emit(call(pc(),functions[n]))
        emit(b'\x61\x9d'+old)
        emit(jump(pc(),site+len(old)))
    if client:
        for r in (0x133e0a,0x133e89,0x133e9f):redirect(r,0x133a50,'Lifetime')
        # Function entry: second stack argument is the finished quest container.
        bridge(0x5df50,'558bec81ec24010000','ff74242c','TrialStatus')
        bridge(0x5da37,'6683b8dc02000003','50 57','Progress')
        bridge(0x9f395,'8b8664010000','56','Health')
    elif kind=='login':
        redirect(0xaf2c5,0xac6e0,'Completed')
        redirect(0xb4a0e,0xac6e0,'Completed')
        redirect(0x9e49f,0x11120,'RemoveCharacter')
    else:
        redirect(0xf0f71,0xb1ef0,'Master')
    return img.append_code(b'.localx',code)
def executable(orig):
    a=Image(orig)
    # Keep the original Yes/No confirmation. Ownership and clan eligibility are
    # evaluated transactionally on this local server instead of by the retired web service.
    a.replace(0x1891a6,call(0x1891a6,0x25e030),bytes.fromhex('b801000000'))
    # Remove legacy rank-up drawing, hover and activation only. Preserve the skill menu.
    a.replace(0xa7dd3,bytes.fromhex('6a016a2c6a2c'),jump(0xa7dd3,0xa7df4)+b'\x90')
    a.replace(0xa7df9,bytes.fromhex('83c420'),b'\x90'*3)
    a.replace(0xa7e55,bytes.fromhex('a198de6703'),jump(0xa7e55,0xa7ed4))
    # Alternate layout: enabled and grey rank-up textures.
    for site,op in [(0xa879d,'8b8724010000'),(0xa87b0,'8b8f28010000')]:
        a.replace(site,bytes.fromhex(op),jump(site,0xa87d3)+b'\x90')
    a.replace(0xab559,bytes.fromhex('393598de6703'),jump(0xab559,0xab5b6)+b'\x90')
    # The old quest engine used to purge the three loan ring codes unconditionally
    # whenever the legacy job quest was inactive. Use the timed-item path instead.
    old=bytes.fromhex('6800020503e8a9eeffff57e8a3eeffff6800040503e899eeffff83c410')
    a.replace(0xd929d,old,b'\x83\xc4\x04'+b'\x90'*(len(old)-3))
    return bytes(a.data)
def build():
    hashes={}
    for k,path in INPUTS.items():
        before=path.read_bytes();assert digest(before)==base[k],k
        bak=here/(k+'.before')
        if not bak.exists():bak.write_bytes(before)
        assert bak.read_bytes()==before
        out=executable(before) if k=='exe' else dll(before,k)
        (here/path.name if k=='exe' else here/(k+'.dll')).write_bytes(out)
        hashes[k]=digest(out)
    for k,path in extras.items():
        hashes[k]=digest((here/path.name).read_bytes())
    (here/'hashes.json').write_text(json.dumps(hashes,indent=2))
    print('Built',list(hashes))
if __name__=='__main__':build()
