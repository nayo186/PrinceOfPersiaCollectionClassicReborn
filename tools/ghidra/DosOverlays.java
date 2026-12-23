// Loads the overlays of a DOS program into its Ghidra project: the pieces
// of code and data kept after the program's image in the .EXE, which its
// overlay manager reads into memory when they are needed (Prince of Persia
// 2's PRINCE.EXE: 16 of them; see docs/POP2_EXE.md).
//
// The manager's table: a word with the count, a word, then 18 bytes for each
// overlay: its segment in memory (from the image's start), a word, its place
// in the file (paragraphs), flags (0x0100: loaded at start and kept), the
// paragraphs it uses in memory, its count of relocations, a word, its number,
// and its paragraphs in the file. In the file: its relocations (offset,
// segment: where a segment word is, as in the MZ header), padded to a
// paragraph, then its bytes.
//
// The overlay kept in memory (its data) is written in its place; each other
// one becomes an overlay block of Ghidra named OVL<n> at its segment (several
// share the same memory). Segment words get the image's segment added, as
// Ghidra's loader does for the image. Then the program is analysed again.
// With a third argument, the manager's entries (segment:offset of the first,
// from the image's start): 10 bytes each, "call manager; jmp far
// segment:offset; overlay number"; a function is made at each target, in its
// overlay, and the entry is named ovl<n>_<segment>_<offset>.
// Usage (run with -Write): DosOverlays.java <.EXE> <table: segment:offset of
// the count, from the image's start, hex> [<entries>]
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.address.Address;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;

import java.io.ByteArrayInputStream;
import java.nio.file.Files;
import java.nio.file.Paths;

public class DosOverlays extends GhidraScript {
    private static final int kImageSegment = 0x1000;   // where Ghidra's loader puts the image

    private static int word(byte[] d, int at) {
        return (d[at] & 0xFF) | (d[at + 1] & 0xFF) << 8;
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        byte[] file = Files.readAllBytes(Paths.get(args[0]));
        String[] where = args[1].split(":");
        int header = word(file, 8) * 16;
        int table = header + Integer.parseInt(where[0], 16) * 16 + Integer.parseInt(where[1], 16);
        int count = word(file, table);
        Memory memory = currentProgram.getMemory();
        MemoryBlock[] blocks = new MemoryBlock[count];
        int[] loads = new int[count];
        for (int n = 0; n < count; n++) {
            int e = table + 4 + n * 18;
            int segment = word(file, e);
            int place = word(file, e + 4) * 16;
            int flags = word(file, e + 6);
            int relocations = word(file, e + 10);
            int paragraphs = word(file, e + 16);
            int start = place + (relocations * 4 + 15) / 16 * 16;
            byte[] bytes = new byte[paragraphs * 16];
            System.arraycopy(file, start, bytes, 0, Math.min(bytes.length, file.length - start));
            for (int r = 0; r < relocations; r++) {
                int offset = word(file, place + r * 4);
                int at = (word(file, place + r * 4 + 2) - segment) * 16 + offset;
                if (at < 0 || at + 1 >= bytes.length) {
                    println("overlay " + n + ": relocation outside it at " + Integer.toHexString(at));
                    continue;
                }
                int value = word(bytes, at) + kImageSegment;
                bytes[at] = (byte) value;
                bytes[at + 1] = (byte) (value >> 8);
            }
            Address base = toAddr(String.format("%04x:0000", segment + kImageSegment));
            if ((flags & 0x0100) != 0) {
                // Kept in memory: into the blocks already there (uninitialized)
                for (int k = 0; k < bytes.length;) {
                    Address a = base.add(k);
                    MemoryBlock block = memory.getBlock(a);
                    if (block == null) {
                        k++;
                        continue;
                    }
                    if (!block.isInitialized())
                        block = memory.convertToInitialized(block, (byte) 0);
                    int part = (int) Math.min(bytes.length - k, block.getEnd().subtract(a) + 1);
                    memory.setBytes(a, bytes, k, part);
                    k += part;
                }
                println(String.format("overlay %d: data at %s, %d bytes", n, base, bytes.length));
            } else {
                MemoryBlock block = memory.createInitializedBlock("OVL" + n, base,
                    new ByteArrayInputStream(bytes), bytes.length, monitor, true);
                block.setExecute(true);
                block.setRead(true);
                blocks[n] = block;
                loads[n] = segment;
                println(String.format("overlay %d: %s, %d bytes", n, block.getStart(), bytes.length));
            }
        }
        if (args.length > 2) {
            String[] first = args[2].split(":");
            int segment = Integer.parseInt(first[0], 16);
            int at = header + segment * 16 + Integer.parseInt(first[1], 16);
            for (int k = 0; file[at] == (byte) 0xE8 && file[at + 3] == (byte) 0xEA; k++, at += 10) {
                int offset = word(file, at + 4), target = word(file, at + 6), n = word(file, at + 8);
                if (n >= count || blocks[n] == null)
                    continue;
                Address entry = toAddr(String.format("%04x:%04x", segment + kImageSegment,
                                                     Integer.parseInt(first[1], 16) + k * 10));
                Address code = blocks[n].getStart().add((target - loads[n]) * 16L + offset);
                String name = String.format("ovl%d_%04x_%04x", n, target, offset);
                createLabel(entry, name, true, SourceType.USER_DEFINED);
                new DisassembleCommand(code, null, true).applyTo(currentProgram, monitor);
                if (getFunctionAt(code) == null)
                    createFunction(code, name);
            }
        }
        analyzeAll(currentProgram);
    }
}
