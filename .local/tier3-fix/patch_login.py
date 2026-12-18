from pathlib import Path
from struct import pack, pack_into, unpack_from
import hashlib

ORIGINAL_HASH = "58429616ec91da6be35ce5f2f20571bd6f134326252dee2a15e1914dccb41c30"
SAVE_RVA = 0x551A0
PROLOGUE = bytes.fromhex("55 8b ec ff 75 08")

def jump(source, target):
    return b"\xe9" + pack("<i", target - source - 5)

def build():
    original = Path("Server-Files/login-server/server.dll").read_bytes()
    assert hashlib.sha256(original).hexdigest() == ORIGINAL_HASH
    image = bytearray(original)
    pe = unpack_from("<I", image, 60)[0]
    optional = pe + 24
    count = unpack_from("<H", image, pe + 6)[0]
    first = optional + unpack_from("<H", image, pe + 20)[0]
    new_header = first + count * 40
    assert not any(image[new_header:new_header + 40])
    assert new_header + 40 <= unpack_from("<I", image, optional + 60)[0]
    section_rva = unpack_from("<I", image, optional + 56)[0]
    obj = Path(".local/tier3-fix/quest_weapon.obj").read_bytes()
    machine, sections, _, symbols, symbol_count, _, _ = unpack_from("<HHIIIHH", obj)
    assert machine == 0x14c
    strings = symbols + 18 * symbol_count

    def name(address):
        if unpack_from("<I", obj, address)[0]:
            return obj[address:address+8].rstrip(b"\0").decode()
        offset = strings + unpack_from("<I", obj, address+4)[0]
        return obj[offset:obj.index(b"\0", offset)].decode()

    entry = None
    index = 0
    while index < symbol_count:
        address = symbols + 18 * index
        if name(address) == "_SaveWithQuestTarget":
            entry = unpack_from("<IH", obj, address+8)
        index += 1 + obj[address+17]
    assert entry and entry[0] == 0
    header = 20 + (entry[1]-1)*40
    size, raw, relocations = unpack_from("<III", obj, header+16)
    code = bytearray(obj[raw:raw+size])
    trampoline = section_rva + size
    assert unpack_from("<H", obj, header+32)[0] == 1
    offset, symbol, kind = unpack_from("<IIH", obj, relocations)
    assert kind == 0x14 and name(symbols+18*symbol) == "_NativeSave"
    assert code[offset-1] in (0xe8, 0xe9) and code[offset:offset+4] == bytes(4)
    pack_into("<i", code, offset, trampoline-section_rva-offset-4)
    code += PROLOGUE + jump(trampoline+len(PROLOGUE), SAVE_RVA+len(PROLOGUE))
    text_rva, _, text_raw = unpack_from("<III", image, first+12)
    location = text_raw + SAVE_RVA-text_rva
    assert image[location:location+6] == PROLOGUE
    image[location:location+6] = jump(SAVE_RVA, section_rva) + b"\x90"
    alignment, file_alignment = unpack_from("<II", image, optional+32)
    raw_offset = (len(image)+file_alignment-1)//file_alignment*file_alignment
    raw_size = (len(code)+file_alignment-1)//file_alignment*file_alignment
    pack_into("<H", image, pe+6, count+1)
    pack_into("<I", image, optional+4, unpack_from("<I", image, optional+4)[0]+raw_size)
    pack_into("<I", image, optional+56, (section_rva+len(code)+alignment-1)//alignment*alignment)
    pack_into("<8sIIIIIIHHI", image, new_header, b".qweapon", len(code), section_rva,
              raw_size, raw_offset, 0, 0, 0, 0, 0x60000020)
    image.extend(bytes(raw_offset-len(image)))
    image.extend(code)
    image.extend(bytes(raw_size-len(code)))
    output = Path(".local/tier3-fix/server.dll")
    with output.open("xb") as stream:
        stream.write(image)
    print("Login replacement SHA-256", hashlib.sha256(image).hexdigest())

if __name__ == "__main__":
    build()
