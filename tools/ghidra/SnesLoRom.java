// Lays out a SNES LoROM cartridge imported as a raw binary (language
// 65816:LE:24:snes): each 32 KB of the ROM at bank:8000-FFFF from bank 00,
// mirrored at 80+, the work RAM (7E-7F, its first 8 KB also at 00:0000), the
// PPU and CPU registers; then disassembles from the reset, NMI and IRQ
// vectors. Run once after importing, with -noanalysis.
// @category SNES
import java.io.ByteArrayInputStream;
import java.math.BigInteger;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.lang.Register;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;

public class SnesLoRom extends GhidraScript {
    private AddressSpace space;

    private Address at(long address) {
        return space.getAddress(address);
    }

    @Override
    public void run() throws Exception {
        Memory memory = currentProgram.getMemory();
        space = currentProgram.getAddressFactory().getDefaultAddressSpace();
        MemoryBlock raw = memory.getBlocks()[0];
        byte[] rom = new byte[(int) raw.getSize()];
        raw.getBytes(raw.getStart(), rom);
        memory.removeBlock(raw, monitor);

        int banks = rom.length / 0x8000;
        for (int bank = 0; bank < banks; ++bank) {
            Address start = at(((long) bank << 16) | 0x8000);
            MemoryBlock block = memory.createInitializedBlock(String.format("rom_%02x", bank), start,
                new ByteArrayInputStream(rom, bank * 0x8000, 0x8000), 0x8000, monitor, false);
            block.setPermissions(true, false, true);
            MemoryBlock mirror = memory.createByteMappedBlock(String.format("rom_%02x", bank + 0x80),
                at(((long) (bank + 0x80) << 16) | 0x8000), start, 0x8000, false);
            mirror.setPermissions(true, false, true);
        }
        MemoryBlock wram = memory.createUninitializedBlock("wram", at(0x7E0000), 0x20000, false);
        wram.setPermissions(true, true, false);
        MemoryBlock low = memory.createByteMappedBlock("lowram", at(0x000000), at(0x7E0000), 0x2000, false);
        low.setPermissions(true, true, false);
        MemoryBlock ppu = memory.createUninitializedBlock("ppu_io", at(0x002100), 0x100, false);
        ppu.setPermissions(true, true, false);
        ppu.setVolatile(true);
        MemoryBlock cpu = memory.createUninitializedBlock("cpu_io", at(0x004000), 0x400, false);
        cpu.setPermissions(true, true, false);
        cpu.setVolatile(true);

        // The reset starts in emulation mode (8-bit registers); the
        // interrupts come in native mode
        entry("reset", word(rom, 0x7FFC), true);
        entry("nmi", word(rom, 0x7FEA), false);
        entry("irq", word(rom, 0x7FEE), false);
        println("SNES LoROM: " + banks + " banks");
    }

    private static int word(byte[] rom, int offset) {
        return (rom[offset] & 0xFF) | (rom[offset + 1] & 0xFF) << 8;
    }

    private void entry(String name, int vector, boolean emulation) throws Exception {
        Address address = at(vector);
        setFlag("ctx_EF", address, emulation ? 1 : 0);
        setFlag("ctx_MF", address, 1);
        setFlag("ctx_XF", address, 1);
        disassemble(address);
        createFunction(address, name);
    }

    private void setFlag(String register, Address address, int value) throws Exception {
        Register flag = currentProgram.getRegister(register);
        currentProgram.getProgramContext().setValue(flag, address, address, BigInteger.valueOf(value));
    }
}
