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
    names=['Lifetime','TrialStatus','Health','Progress','TimerObjectives'] if client else ['Completed','Master','RemoveCharacter']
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
        # ECX is the matched QuestData, EDX the hovered skill. At this point
        # [EBP-8] holds the original quest. Keep the existing comparison/branches.
        site=0x5d2d3
        check=bytes.fromhex('6683793000')
        img.replace(site,check,jump(site,pc()))
        emit(call(pc(),functions['TimerObjectives']))
        emit(bytes.fromhex('8bc8')+check)
        emit(jump(pc(),site+5))
        bridge(0x5da37,'6683b8dc02000003','50 57','Progress')
        bridge(0x9f395,'8b8664010000','56','Health')
    elif kind=='login':
        redirect(0xaf2c5,0xac6e0,'Completed')
        redirect(0xb4a0e,0xac6e0,'Completed')
        redirect(0x9e49f,0x11120,'RemoveCharacter')
    else:
        redirect(0xf0f71,0xb1ef0,'Master')
    return img.append_code(b'.localx',code)

if __name__=='__main__':
    prior=here.parent/'classic-rewards'
    orig=(prior/'client.before').read_bytes()
    assert digest(orig)==base['client']
    data=dll(orig,'client')
    (here/'game.dll').write_bytes(data)
    fixture=Image(data)
    pack_into('<I',fixture.data,fixture.optional+16,0)
    pack_into('<II',fixture.data,fixture.optional+96+8*9,0,0)
    (here/'load-client').mkdir(exist_ok=True)
    (here/'load-client'/'game.dll').write_bytes(fixture.data)
    hashes={k:digest((here/n).read_bytes()) for k,n in [('client','game.dll'),('clientExt','ClassicClient.dll')]}
    (here/'hashes.json').write_text(json.dumps(hashes,indent=2))
    print(hashes)
