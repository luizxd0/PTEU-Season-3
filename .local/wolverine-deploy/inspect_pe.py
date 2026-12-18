import hashlib
import pathlib
import sys
from struct import unpack_from

sys.path.insert(0, str(pathlib.Path(__file__).parent / "python"))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

data = pathlib.Path(sys.argv[1]).read_bytes()
print(hashlib.sha256(data).hexdigest())
pe, = unpack_from("<I", data, 0x3c)
sections, = unpack_from("<H", data, pe + 6)
opt_size, = unpack_from("<H", data, pe + 20)
for start, size in zip(sys.argv[2::2], sys.argv[3::2]):
    rva = int(start, 16)
    for i in range(sections):
        section = pe + 24 + opt_size + i * 40
        virtual_size, address, raw_size, offset = unpack_from("<IIII", data, section + 8)
        if address <= rva < address + min(virtual_size, raw_size):
            location = offset + rva - address
            disasm = Cs(CS_ARCH_X86, CS_MODE_32)
            for ins in disasm.disasm(data[location:location + int(size, 16)], rva):
                print(f"{ins.address:08x} {ins.bytes.hex():<20} {ins.mnemonic:<8} {ins.op_str}")
            break
