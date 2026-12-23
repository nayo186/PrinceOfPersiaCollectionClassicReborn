// Prints the instructions of ranges of the program, with the bytes of each.
// Code that Ghidra did not disassemble (reached only through a table of
// pointers) is disassembled first (not saved unless run with -Write).
// Usage: -postScript Disassemble.java <start address> <count> [<start> <count>...]
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Instruction;

public class Disassemble extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        for (int a = 0; a + 1 < args.length; a += 2) {
            Instruction ins = getInstructionAt(toAddr(args[a]));
            if (ins == null) {
                new DisassembleCommand(toAddr(args[a]), null, true).applyTo(currentProgram, monitor);
                ins = getInstructionAt(toAddr(args[a]));
            }
            if (a > 0) {
                println("---");
            }
            int count = Integer.parseInt(args[a + 1]);
            for (int i = 0; ins != null && i < count; i++, ins = ins.getNext()) {
                StringBuilder hex = new StringBuilder();
                for (byte b : ins.getBytes()) {
                    hex.append(String.format("%02x", b));
                }
                println(ins.getAddress() + "  " + String.format("%-12s", hex) + "  " + ins);
            }
        }
    }
}
