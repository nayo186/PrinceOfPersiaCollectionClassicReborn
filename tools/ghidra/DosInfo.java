// Prints the memory blocks of a DOS (16-bit) program and the first
// instructions at its entry point, to find its data segment (DGROUP).
// Usage: tools\ghidra\run.ps1 DosInfo.java
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryBlock;

public class DosInfo extends GhidraScript {
    @Override
    public void run() throws Exception {
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            println("BLOCK " + block.getName() + " " + block.getStart() + "-" + block.getEnd()
                + (block.isInitialized() ? "" : " (uninitialized)"));
        }
        for (Address entry : currentProgram.getSymbolTable().getExternalEntryPointIterator()) {
            println("ENTRY " + entry);
            Instruction ins = getInstructionAt(entry);
            for (int i = 0; ins != null && i < 25; i++, ins = ins.getNext()) {
                println("  " + ins.getAddress() + "  " + ins);
            }
        }
    }
}
