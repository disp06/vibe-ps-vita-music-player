"""Keep linked ARM branches within .text fixed when packaging Vita executables."""
import struct
import sys
from pathlib import Path

path = Path(sys.argv[1])
elf = bytearray(path.read_bytes())
assert elf[:6] == b'\x7fELF\x01\x01'
def word(offset):
    return struct.unpack_from('<I', elf, offset)[0]

table = word(32)
size, count = struct.unpack_from('<HH', elf, 46)
sections = [struct.unpack_from('<10I', elf, table+i*size) for i in range(count)]
for index, section in enumerate(sections):
    _, kind, _, _, start, length, link, target, _, width = section
    if kind != 9 or not sections[target][2] & 4:
        continue
    base, offset, span = sections[target][3:6]
    symbols = sections[link]
    kept = bytearray()
    for pos in range(start, start+length, width):
        addr, info = struct.unpack_from('<II', elf, pos)
        # R_ARM_JUMP24. Only omit resolved branches whose source and
        # destination move together. Leave imports and absolute data alone.
        if info & 255 == 29:
            symbol = symbols[4] + (info >> 8)*symbols[9]
            destination = word(symbol+4)
            if base <= destination < base+span and base <= addr < base+span:
                instr = word(offset+addr-base)
                delta = ((instr & 0xffffff) ^ 0x800000) - 0x800000
                if (instr >> 24) & 15 != 10 or addr+8+4*delta != destination:
                    raise ValueError('unexpected ARM branch at %08x' % addr)
                print('Keeping linked branch %08x -> %08x' % (addr,destination))
                continue
        kept.extend(elf[pos:pos+width])
    if len(kept) != length:
        elf[start:start+length] = kept.ljust(length,b'\0')
        struct.pack_into('<I',elf,table+index*size+20,len(kept))
path.write_bytes(elf)
