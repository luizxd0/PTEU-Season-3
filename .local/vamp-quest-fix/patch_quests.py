"""Apply the quest SQL NULL fix to both server DLLs and repair Vamp acceptance in the client."""
from pathlib import Path
from struct import pack, pack_into, unpack_from
import hashlib

ROOT = Path(__file__).resolve().parent
EXPECTED = {
    "login": "c73d448896adadeb034ad19bb70e80e01019421dba61dc4e451df352751e1d32",
    "game": "b2b11c7fcecd13f4e17a720e357e6024b2d1bfaa4d8e76eb116c8a0f8ce8bd03",
    "client": "3c8afeb80877274a99b0d5f169c9f8224faed0d91293df70b0e4e63efc764db6",
}
INPUTS = {
    "login": Path("Server-Files/login-server/server.dll"),
    "game": Path("Server-Files/game-server/server.dll"),
    "client": Path("Client/game.dll"),
}

def jump(source, target):
    return b"\xe9" + pack("<i", target - source - 5)

class Image:
    def __init__(self, original):
        self.data = bytearray(original)
        self.pe = unpack_from("<I", original, 60)[0]
        self.optional = self.pe + 24
        self.count = unpack_from("<H", original, self.pe + 6)[0]
        self.first = self.optional + unpack_from("<H", original, self.pe + 20)[0]
        assert unpack_from("<H", original, self.pe + 4)[0] == 0x14c
        self.next_rva = unpack_from("<I", original, self.optional + 56)[0]

    def offset(self, rva):
        for index in range(self.count):
            header = self.first + index * 40
            virtual_size, virtual_address, size, offset = unpack_from("<IIII", self.data, header + 8)
            if virtual_address <= rva < virtual_address + min(size, virtual_size):
                return offset + rva - virtual_address
        raise ValueError(f"Unmapped RVA {rva:x}")

    def replace(self, rva, before, after):
        assert len(before) == len(after)
        offset = self.offset(rva)
        assert self.data[offset:offset + len(before)] == before, f"Unexpected instruction at {rva:x}"
        self.data[offset:offset + len(before)] = after

    def append_code(self, name, code):
        header = self.first + self.count * 40
        assert header + 40 <= unpack_from("<I", self.data, self.optional + 60)[0]
        assert not any(self.data[header:header + 40])
        section_alignment, file_alignment = unpack_from("<II", self.data, self.optional + 32)
        raw_offset = (len(self.data) + file_alignment - 1) // file_alignment * file_alignment
        raw_size = (len(code) + file_alignment - 1) // file_alignment * file_alignment
        pack_into("<8sIIIIIIHHI", self.data, header, name, len(code), self.next_rva,
                  raw_size, raw_offset, 0, 0, 0, 0, 0x60000020)
        pack_into("<H", self.data, self.pe + 6, self.count + 1)
        pack_into("<I", self.data, self.optional + 4,
                  unpack_from("<I", self.data, self.optional + 4)[0] + raw_size)
        pack_into("<I", self.data, self.optional + 56,
                  (self.next_rva + len(code) + section_alignment - 1) // section_alignment * section_alignment)
        self.data.extend(bytes(raw_offset - len(self.data)))
        self.data.extend(code)
        self.data.extend(bytes(raw_size - len(code)))
        return bytes(self.data)

def sql_bridge(rva):
    code = bytearray()
    branches = []
    def guard(instruction, condition):
        code.extend(bytes.fromhex(instruction))
        code.extend(bytes.fromhex(condition))
        branches.append(len(code))
        code.extend(bytes(4))

    guard("83 7c 24 10 ff", "0f 85")  # SQL_NULL_DATA indicator
    guard("83 7d 0c 04", "0f 85")     # PARAMTYPE_String
    guard("85 db", "0f 84")           # destination exists
    guard("83 7d 14 00", "0f 8e")     # positive destination size
    code.extend(bytes.fromhex("c6 03 00"))
    original = len(code)
    code.extend(bytes.fromhex("83 7d 0c 06"))
    code.extend(b"\x0f\x85" + pack("<i", 0xE6022 - (rva + len(code) + 6)))
    code.extend(jump(rva + len(code), 0xE5FDA))
    for offset in branches:
        pack_into("<i", code, offset, original - offset - 4)
    return code

def patch_sql(original):
    image = Image(original)
    site = 0xE5FD4
    image.replace(site, bytes.fromhex("83 7d 0c 06 75 48"),
                  jump(site, image.next_rva) + b"\x90")
    return image.append_code(b".qnull", sql_bridge(image.next_rva))

def patch_client(original):
    image = Image(original)
    site = 0xBBC6C
    displaced = bytes.fromhex("8b 80 f8 00 00 00")
    code = bytearray.fromhex("c7 85 dc fc ff ff 03 00 00 00")  # max Vamp count = 3
    code.extend(displaced)
    code.extend(jump(image.next_rva + len(code), site + len(displaced)))
    image.replace(site, displaced, jump(site, image.next_rva) + b"\x90")

    # Finding Tempskron quest 5040 accepts the item immediately.
    image.replace(0xBBC8C, bytes.fromhex("74 1a"), bytes.fromhex("74 2e"))
    # Otherwise check Morion quest 5050 instead of returning early.
    image.replace(0xBBC95, bytes.fromhex("5f 5e 5b 8b 4d fc"),
                  jump(0xBBC95, 0xBBCA8) + b"\x90")
    return image.append_code(b".vamps", code)

def build():
    for kind, path in INPUTS.items():
        original = path.read_bytes()
        assert hashlib.sha256(original).hexdigest() == EXPECTED[kind], f"Unexpected {kind} DLL"
        backup = ROOT / f"{kind}.original.dll"
        if not backup.exists():
            with backup.open("xb") as stream:
                stream.write(original)
        assert backup.read_bytes() == original
        updated = patch_client(original) if kind == "client" else patch_sql(original)
        output = ROOT / f"{kind}.dll"
        with output.open("xb") as stream:
            stream.write(updated)
        print(kind, hashlib.sha256(updated).hexdigest())

if __name__ == "__main__":
    build()
