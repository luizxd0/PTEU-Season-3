from pathlib import Path
from struct import pack, unpack_from, pack_into
import sys, hashlib, json
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'vamp-quest-fix'))
from patch_quests import Image, INPUTS, jump
from install import NEW_HASHES as base

def function(symbol,rva,refs):
    obj=(here/'flow.obj').read_bytes()
    machine,_,_,table,n=unpack_from('<HHIII',obj)
    assert machine==0x14c
    def name(i):
        addr=table+18*i
        a,b=unpack_from('<II',obj,addr)
        if a: return obj[addr:addr+8].rstrip(b'\0').decode()
        s=table+18*n+b
        return obj[s:obj.index(b'\0',s)].decode()
    i=0
    while i<n and name(i)!=symbol: i+=1+obj[table+i*18+17]
    assert i<n
    off,sec=unpack_from('<IH',obj,table+18*i+8)
    assert off==0 and sec>0
    hdr=20+40*(sec-1)
    size,raw,rel=unpack_from('<III',obj,hdr+16)
    code=bytearray(obj[raw:raw+size])
    used=set()
    for j in range(unpack_from('<H',obj,hdr+32)[0]):
        offset,idx,kind=unpack_from('<IIH',obj,rel+10*j)
        assert kind==20 and code[offset-1]==0xe8 and not any(code[offset:offset+4])
        used.add(name(idx))
        pack_into('<i',code,offset,refs[name(idx)]-rva-offset-4)
    assert used==set(refs)
    return code

def server(img,login):
    code=function('_Targets@8',img.next_rva,{})
    img.replace(0xa9210,bytes.fromhex('558bec8b4d0c'),jump(0xa9210,img.next_rva)+b'\x90')
    # Reach the normal completion message after three upgrades. Refuse extra upgrades.
    img.replace(0xa9309,bytes.fromhex('83f8050f87'),bytes.fromhex('83f8030f83'))
    img.replace(0xa9323,bytes.fromhex('83f805'),bytes.fromhex('83f803'))
    img.replace(0xa94c6,bytes.fromhex('83f805'),bytes.fromhex('83f803'))
    if login:
        entry=img.next_rva+len(code)
        code+=function('_Register@12',entry,{'_Original@12':0xb3900,'_Create@12':0xa8820,
            '_Send@12':0x6ba50,'_memset':0xff740,'_Add@8':0x67f70,'_MonsterName@8':0xb7a50})
        for site in (0xb2a52,0xb78d3):
            img.replace(site,b'\xe8'+pack('<i',0xb3900-site-5),b'\xe8'+pack('<i',entry-site-5))
    return img.append_code(b'.tier3',code)

def client(img):
    # The game's own OnUnitKilled holds the unit manager in EDI and ItemData in ESI.
    # Only the wildcard path needs map checks. Named targets compare MonsterID already.
    code=bytearray()
    def emit(h): code.extend(bytes.fromhex(h))
    def branch(op,dest):
        emit(op)
        code.extend(pack('<i',dest-img.next_rva-len(code)-4))
    skip,credit=0x5d698,0x5d629
    emit('8b4740 8b8000020000 85c0')
    branch('0f88',skip)
    emit('8b04854847cf00 85c0')
    branch('0f84',skip)
    emit('8b80d41f0000 0fb78edc020000 83f903')
    branch('0f83',skip)
    # expected stage = 8 + 2*age + (age == 2)
    emit('83f902 8d4c0908 83d9ff 3bc1')
    branch('0f84',credit)
    branch('e9',skip)
    img.replace(0x5d61b,bytes.fromhex('8b83dc390000'),jump(0x5d61b,img.next_rva)+b'\x90')
    return img.append_code(b'.tier3',code)

def build():
    hashes={}
    for kind,path in INPUTS.items():
        original=path.read_bytes()
        assert hashlib.sha256(original).hexdigest()==base[kind]
        backup=here/(kind+'.original.dll')
        if not backup.exists(): backup.write_bytes(original)
        assert backup.read_bytes()==original
        img=Image(original)
        output=client(img) if kind=='client' else server(img,kind=='login')
        (here/(kind+'.dll')).write_bytes(output)
        hashes[kind]=hashlib.sha256(output).hexdigest()
        print(kind,hex(img.next_rva),hashes[kind])
    (here/'hashes.json').write_text(json.dumps(hashes,indent=2))
if __name__=='__main__': build()
