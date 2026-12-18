"""Build a replacement for the bundled Win32 game server with the Wolverine update."""
import argparse
import hashlib
from pathlib import Path
from struct import pack, pack_into, unpack_from

BUNDLED_SHA256 = "67a2a306c40fd48bfe123d584ad7250dd98eb115826ce43a984a9956e4aef6b8"
MAP_UPDATE = 0x91750
SET_HEALTH = 0x0A690
ANIMATE = 0x0A770
UPDATE_PROLOGUE = bytes.fromhex("55 8b ec 81 ec d8 05 00 00")
LEGACY_EVENT_MOTION = 0x92141
LEGACY_EVENT_NEXT = 0x9218B
LEGACY_MOTION_LOAD = bytes.fromhex("8b 86 d0 46 00 00")


def u16(data, offset):
    return unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return unpack_from("<I", data, offset)[0]


def aligned(number, alignment):
    return (number + alignment - 1) // alignment * alignment


def relative_jump(source, target):
    return b"\xe9" + pack("<i", target - (source + 5))


def link_map_update(obj, section_rva):
    machine, sections, _, symbol_table, symbol_count, optional_size, _ = unpack_from("<HHIIIHH", obj)
    assert machine == 0x14C and optional_size == 0
    symbol_strings = symbol_table + 18 * symbol_count

    def symbol_name(address):
        if u32(obj, address):
            return obj[address:address + 8].rstrip(b"\0").decode("ascii")
        start = symbol_strings + u32(obj, address + 4)
        return obj[start:obj.index(b"\0", start)].decode("ascii")

    entry = None
    index = 0
    while index < symbol_count:
        address = symbol_table + 18 * index
        if symbol_name(address) == "@UpdateMapWithWolverines@12":
            entry = (u32(obj, address + 8), u16(obj, address + 12))
            break
        index += 1 + obj[address + 17]

    assert entry is not None
    entry_offset, entry_section = entry
    assert entry_offset == 0 and 1 <= entry_section <= sections
    header = 20 + 40 * (entry_section - 1)
    assert obj[header:header + 8].rstrip(b"\0") == b".text$mn"
    code_size, code_offset, relocation_offset = unpack_from("<III", obj, header + 16)
    code = bytearray(obj[code_offset:code_offset + code_size])
    assert code and len(code) == code_size

    trampoline_rva = section_rva + len(code)
    targets = {
        "@NativeUpdate@12": trampoline_rva,
        "@NativeSetHealth@12": SET_HEALTH,
        "@NativeAnimate@12": ANIMATE,
    }
    used = set()
    for index in range(u16(obj, header + 32)):
        offset, symbol, kind = unpack_from("<IIH", obj, relocation_offset + 10 * index)
        assert kind == 0x14 and 1 <= offset <= len(code) - 4
        assert code[offset - 1] in (0xE8, 0xE9) and u32(code, offset) == 0
        name = symbol_name(symbol_table + 18 * symbol)
        pack_into("<i", code, offset, targets[name] - (section_rva + offset + 4))
        used.add(name)

    assert used == targets.keys()
    code += UPDATE_PROLOGUE + relative_jump(trampoline_rva + len(UPDATE_PROLOGUE),
                                            MAP_UPDATE + len(UPDATE_PROLOGUE))
    return code


def skip_wild_wolverines_in_legacy_event(code_rva):
    # ESI is the current unit. Keep town NPCs on the original event path.
    bridge = bytearray.fromhex(
        "83 be 34 39 00 00 01 "  # cmp [esi + character.type], Monster
        "75 14 "                 # jne load_model_motion
        "8b 86 dc 39 00 00 "    # mov eax, [esi + character.monsterId]
        "2d a7 04 00 00 "       # sub eax, 1191
        "83 f8 02"              # cmp eax, 2 (Bronze through Golden)
    )
    branch_end = code_rva + len(bridge) + 6
    bridge += b"\x0f\x86" + pack("<i", LEGACY_EVENT_NEXT - branch_end)
    bridge += LEGACY_MOTION_LOAD
    bridge += relative_jump(code_rva + len(bridge), LEGACY_EVENT_MOTION + len(LEGACY_MOTION_LOAD))
    return bridge


def patch_server(original, obj):
    original_hash = hashlib.sha256(original).hexdigest()
    if original_hash != BUNDLED_SHA256:
        raise ValueError(f"This patch requires the original bundled game DLL. Found SHA-256 {original_hash}")

    image = bytearray(original)
    pe = u32(image, 0x3C)
    assert image[pe:pe + 4] == b"PE\0\0"
    assert u16(image, pe + 4) == 0x14C
    sections = u16(image, pe + 6)
    optional = pe + 24
    assert u16(image, optional) == 0x10B
    section_alignment, file_alignment = unpack_from("<II", image, optional + 32)
    first_section = optional + u16(image, pe + 20)
    assert image[first_section:first_section + 8].rstrip(b"\0") == b".text"

    next_section = first_section + 40 * sections
    assert next_section + 40 <= u32(image, optional + 60)
    assert not any(image[next_section:next_section + 40])
    section_rva = u32(image, optional + 56)
    assert section_rva % section_alignment == 0
    code = link_map_update(obj, section_rva)
    legacy_bridge_rva = section_rva + len(code)
    code += skip_wild_wolverines_in_legacy_event(legacy_bridge_rva)
    raw_offset = aligned(len(image), file_alignment)
    raw_size = aligned(len(code), file_alignment)

    text_rva = u32(image, first_section + 12)
    text_offset = u32(image, first_section + 20)
    update_offset = text_offset + MAP_UPDATE - text_rva
    assert image[update_offset:update_offset + len(UPDATE_PROLOGUE)] == UPDATE_PROLOGUE
    image[update_offset:update_offset + len(UPDATE_PROLOGUE)] = (
        relative_jump(MAP_UPDATE, section_rva) + b"\x90" * (len(UPDATE_PROLOGUE) - 5)
    )

    legacy_offset = text_offset + LEGACY_EVENT_MOTION - text_rva
    assert image[legacy_offset:legacy_offset + len(LEGACY_MOTION_LOAD)] == LEGACY_MOTION_LOAD
    image[legacy_offset:legacy_offset + len(LEGACY_MOTION_LOAD)] = (
        relative_jump(LEGACY_EVENT_MOTION, legacy_bridge_rva) + b"\x90"
    )

    pack_into("<H", image, pe + 6, sections + 1)
    pack_into("<I", image, optional + 4, u32(image, optional + 4) + raw_size)
    pack_into("<I", image, optional + 56, aligned(section_rva + len(code), section_alignment))
    pack_into("<8sIIIIIIHHI", image, next_section, b".wolv", len(code), section_rva,
              raw_size, raw_offset, 0, 0, 0, 0, 0x60000020)
    image.extend(b"\0" * (raw_offset - len(image)))
    image.extend(code)
    image.extend(b"\0" * (raw_size - len(code)))
    return image


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("object", type=Path)
    parser.add_argument("replacement", type=Path)
    args = parser.parse_args()
    new_image = patch_server(args.original.read_bytes(), args.object.read_bytes())
    with args.replacement.open("xb") as output:
        output.write(new_image)
    print(f"Replacement SHA-256 {hashlib.sha256(new_image).hexdigest()}")
