// Prints the instructions of a range of the program, with the bytes of each.
// Code that Ghidra did not disassemble (reached only through a table of
// pointers) is disassembled first (not saved unless run with -Write).
// Usage: -postScript Disassemble.java <start address> <count>
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Instruction;

public class Disassemble extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Instruction ins = getInstructionAt(toAddr(args[0]));
        if (ins == null) {
            new DisassembleCommand(toAddr(args[0]), null, true).applyTo(currentProgram, monitor);
            ins = getInstructionAt(toAddr(args[0]));
        }
        int count = Integer.parseInt(args[1]);
        for (int i = 0; ins != null && i < count; i++, ins = ins.getNext()) {
            StringBuilder hex = new StringBuilder();
            for (byte b : ins.getBytes()) {
                hex.append(String.format("%02x", b));
            }
            println(ins.getAddress() + "  " + String.format("%-12s", hex) + "  " + ins);
        }
    }
}
