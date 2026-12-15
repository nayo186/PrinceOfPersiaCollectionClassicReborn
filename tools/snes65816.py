"""Disassembles 65816 code of a Super Nintendo ROM (LoROM) as it ran.

Ghidra cannot always tell whether an instruction works with 8 or 16 bits
(the code switches inside subroutines). This tool takes the flags each
instruction had when it ran, from a trace written by the emulator (one line
per address: address, P register, emulation flag, first frame, as hex, hex,
0/1, number, separated by tabs), and disassembles only those instructions.

Usage:
    python tools/snes65816.py <rom.sfc> <trace.tsv> <first> <end>
    python tools/snes65816.py <rom.sfc> --flags <P> <first> <end>
    (addresses as bank and offset in hex, e.g. 00aa00 00ab00). With --flags,
    code that did not run: every byte from <first> on, starting with that P
    register (hex: 30 for 8-bit A and index, 00 for 16-bit) and following
    REP and SEP; wrong where the code is entered with other flags.
"""

import sys

# The addressing modes: how many bytes follow the opcode, and how to write it
IMM_M, IMM_X = "#m", "#x"
MODES = {
    "imp": (0, "{op}"), "acc": (0, "{op} A"), "imm8": (1, "{op} #${b:02x}"),
    "dp": (1, "{op} ${b:02x}"), "dpx": (1, "{op} ${b:02x},X"), "dpy": (1, "{op} ${b:02x},Y"),
    "dpi": (1, "{op} (${b:02x})"), "dpil": (1, "{op} [${b:02x}]"), "dpix": (1, "{op} (${b:02x},X)"),
    "dpiy": (1, "{op} (${b:02x}),Y"), "dpily": (1, "{op} [${b:02x}],Y"),
    "sr": (1, "{op} ${b:02x},S"), "sriy": (1, "{op} (${b:02x},S),Y"),
    "abs": (2, "{op} ${w:04x}"), "absx": (2, "{op} ${w:04x},X"), "absy": (2, "{op} ${w:04x},Y"),
    "absi": (2, "{op} (${w:04x})"), "absil": (2, "{op} [${w:04x}]"), "absix": (2, "{op} (${w:04x},X)"),
    "imm16": (2, "{op} #${w:04x}"),
    "absl": (3, "{op} ${l:06x}"), "abslx": (3, "{op} ${l:06x},X"),
    "rel8": (1, "{op} ${t:06x}"), "rel16": (2, "{op} ${t:06x}"), "mv": (2, "{op} ${b2:02x},${b:02x}"),
}

# The eight arithmetic and load groups share their modes by the low nibble
GROUP = {0x01: "dpix", 0x03: "sr", 0x05: "dp", 0x07: "dpil", 0x09: IMM_M, 0x0D: "abs", 0x0F: "absl",
         0x11: "dpiy", 0x12: "dpi", 0x13: "sriy", 0x15: "dpx", 0x17: "dpily", 0x19: "absy",
         0x1D: "absx", 0x1F: "abslx"}
OPS = {}
for base, name in ((0x00, "ORA"), (0x20, "AND"), (0x40, "EOR"), (0x60, "ADC"),
                   (0x80, "STA"), (0xA0, "LDA"), (0xC0, "CMP"), (0xE0, "SBC")):
    for low, mode in GROUP.items():
        if not (name == "STA" and low == 0x09):
            OPS[base + low] = (name, mode)
OPS.update({
    0x00: ("BRK", "imm8"), 0x02: ("COP", "imm8"), 0x04: ("TSB", "dp"), 0x06: ("ASL", "dp"),
    0x08: ("PHP", "imp"), 0x0A: ("ASL", "acc"), 0x0B: ("PHD", "imp"), 0x0C: ("TSB", "abs"),
    0x0E: ("ASL", "abs"), 0x10: ("BPL", "rel8"), 0x14: ("TRB", "dp"), 0x16: ("ASL", "dpx"),
    0x18: ("CLC", "imp"), 0x1A: ("INC", "acc"), 0x1B: ("TCS", "imp"), 0x1C: ("TRB", "abs"),
    0x1E: ("ASL", "absx"), 0x20: ("JSR", "abs"), 0x22: ("JSL", "absl"), 0x24: ("BIT", "dp"),
    0x26: ("ROL", "dp"), 0x28: ("PLP", "imp"), 0x2A: ("ROL", "acc"), 0x2B: ("PLD", "imp"),
    0x2C: ("BIT", "abs"), 0x2E: ("ROL", "abs"), 0x30: ("BMI", "rel8"), 0x34: ("BIT", "dpx"),
    0x36: ("ROL", "dpx"), 0x38: ("SEC", "imp"), 0x3A: ("DEC", "acc"), 0x3B: ("TSC", "imp"),
    0x3C: ("BIT", "absx"), 0x3E: ("ROL", "absx"), 0x40: ("RTI", "imp"), 0x42: ("WDM", "imm8"),
    0x44: ("MVP", "mv"), 0x46: ("LSR", "dp"), 0x48: ("PHA", "imp"), 0x4A: ("LSR", "acc"),
    0x4B: ("PHK", "imp"), 0x4C: ("JMP", "abs"), 0x4E: ("LSR", "abs"), 0x50: ("BVC", "rel8"),
    0x54: ("MVN", "mv"), 0x56: ("LSR", "dpx"), 0x58: ("CLI", "imp"), 0x5A: ("PHY", "imp"),
    0x5B: ("TCD", "imp"), 0x5C: ("JML", "absl"), 0x5E: ("LSR", "absx"), 0x60: ("RTS", "imp"),
    0x62: ("PER", "rel16"), 0x64: ("STZ", "dp"), 0x66: ("ROR", "dp"), 0x68: ("PLA", "imp"),
    0x6A: ("ROR", "acc"), 0x6B: ("RTL", "imp"), 0x6C: ("JMP", "absi"), 0x6E: ("ROR", "abs"),
    0x70: ("BVS", "rel8"), 0x74: ("STZ", "dpx"), 0x76: ("ROR", "dpx"), 0x78: ("SEI", "imp"),
    0x7A: ("PLY", "imp"), 0x7B: ("TDC", "imp"), 0x7C: ("JMP", "absix"), 0x7E: ("ROR", "absx"),
    0x80: ("BRA", "rel8"), 0x82: ("BRL", "rel16"), 0x84: ("STY", "dp"), 0x86: ("STX", "dp"),
    0x88: ("DEY", "imp"), 0x89: ("BIT", IMM_M), 0x8A: ("TXA", "imp"), 0x8B: ("PHB", "imp"),
    0x8C: ("STY", "abs"), 0x8E: ("STX", "abs"), 0x90: ("BCC", "rel8"), 0x94: ("STY", "dpx"),
    0x96: ("STX", "dpy"), 0x98: ("TYA", "imp"), 0x9A: ("TXS", "imp"), 0x9B: ("TXY", "imp"),
    0x9C: ("STZ", "abs"), 0x9E: ("STZ", "absx"), 0xA0: ("LDY", IMM_X), 0xA2: ("LDX", IMM_X),
    0xA4: ("LDY", "dp"), 0xA6: ("LDX", "dp"), 0xA8: ("TAY", "imp"), 0xAA: ("TAX", "imp"),
    0xAB: ("PLB", "imp"), 0xAC: ("LDY", "abs"), 0xAE: ("LDX", "abs"), 0xB0: ("BCS", "rel8"),
    0xB4: ("LDY", "dpx"), 0xB6: ("LDX", "dpy"), 0xB8: ("CLV", "imp"), 0xBA: ("TSX", "imp"),
    0xBB: ("TYX", "imp"), 0xBC: ("LDY", "absx"), 0xBE: ("LDX", "absy"), 0xC0: ("CPY", IMM_X),
    0xC2: ("REP", "imm8"), 0xC4: ("CPY", "dp"), 0xC6: ("DEC", "dp"), 0xC8: ("INY", "imp"),
    0xCA: ("DEX", "imp"), 0xCB: ("WAI", "imp"), 0xCC: ("CPY", "abs"), 0xCE: ("DEC", "abs"),
    0xD0: ("BNE", "rel8"), 0xD4: ("PEI", "dpi"), 0xD6: ("DEC", "dpx"), 0xD8: ("CLD", "imp"),
    0xDA: ("PHX", "imp"), 0xDB: ("STP", "imp"), 0xDC: ("JML", "absil"), 0xDE: ("DEC", "absx"),
    0xE0: ("CPX", IMM_X), 0xE2: ("SEP", "imm8"), 0xE4: ("CPX", "dp"), 0xE6: ("INC", "dp"),
    0xE8: ("INX", "imp"), 0xEA: ("NOP", "imp"), 0xEB: ("XBA", "imp"), 0xEC: ("CPX", "abs"),
    0xEE: ("INC", "abs"), 0xF0: ("BEQ", "rel8"), 0xF4: ("PEA", "imm16"), 0xF6: ("INC", "dpx"),
    0xF8: ("SED", "imp"), 0xFA: ("PLX", "imp"), 0xFB: ("XCE", "imp"), 0xFC: ("JSR", "absix"),
    0xFE: ("INC", "absx"),
})
assert len(OPS) == 256


def rom_offset(address):
    """The ROM offset of a LoROM address (bank 00-7d or 80-ff, 8000-ffff)."""
    return ((address >> 16) & 0x7F) * 0x8000 + (address & 0x7FFF)


def disassemble(rom, address, flags):
    """One instruction at `address` with the P register `flags`: (length, text)."""
    data = rom[rom_offset(address):rom_offset(address) + 4]
    name, mode = OPS[data[0]]
    if mode == IMM_M:
        size, mode = (1, "imm8") if flags & 0x20 else (2, "imm16")
    elif mode == IMM_X:
        size, mode = (1, "imm8") if flags & 0x10 else (2, "imm16")
    else:
        size = MODES[mode][0]
    b = data[1] if size >= 1 else 0
    b2 = data[2] if size >= 2 else 0
    w = b | b2 << 8
    lval = w | (data[3] << 16 if size >= 3 else 0)
    bank = address & 0xFF0000
    after = (address & 0xFFFF) + 1 + size
    if mode == "rel8":
        target = bank | ((after + (b - 256 if b >= 128 else b)) & 0xFFFF)
    elif mode == "rel16":
        target = bank | ((after + (w - 65536 if w >= 32768 else w)) & 0xFFFF)
    else:
        target = 0
    text = MODES[mode][1].format(op=name, b=b, b2=b2, w=w, l=lval, t=target)
    return 1 + size, data[:1 + size].hex(" "), text


def main():
    if len(sys.argv) not in (5, 6):
        print(__doc__)
        return 1
    rom = open(sys.argv[1], "rb").read()
    trace = {}
    if sys.argv[2] == "--flags":
        if len(sys.argv) != 6:
            print(__doc__)
            return 1
        flags = int(sys.argv[3], 16)
        first, end = int(sys.argv[4], 16), int(sys.argv[5], 16)
        address = first
        while address < end:
            size, hexbytes, text = disassemble(rom, address, flags)
            print(f"{address >> 16:02x}:{address & 0xFFFF:04x}  {hexbytes:<12} {text}")
            opcode = rom[rom_offset(address)]
            if opcode == 0xC2:      # REP
                flags &= ~rom[rom_offset(address) + 1]
            elif opcode == 0xE2:    # SEP
                flags |= rom[rom_offset(address) + 1]
            address += size
        return 0
    for line in open(sys.argv[2]):
        parts = line.split("\t")
        trace[int(parts[0], 16)] = int(parts[1], 16)
    first, end = int(sys.argv[3], 16), int(sys.argv[4], 16)
    for address in sorted(a for a in trace if first <= a < end):
        size, hexbytes, text = disassemble(rom, address, trace[address])
        print(f"{address >> 16:02x}:{address & 0xFFFF:04x}  {hexbytes:<12} {text}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
