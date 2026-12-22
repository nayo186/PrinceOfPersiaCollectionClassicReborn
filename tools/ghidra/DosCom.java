// Prepares a program imported as raw 16-bit code (a DOS .COM, or the FM
// Towns version's MAIN.COM / MAIN.PRG, loaded at 1000:0100): disassembles
// from its entry, makes the function "entry" there and runs Ghidra's
// analysis. Then run FixNearCalls.java (both with run.ps1 -Write).
// Usage: -postScript DosCom.java [entry addresses..., default 1000:0100]
// (a module with a table of entries, such as SUBPROG.COM at 2810:0000, gives
// each of them)
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class DosCom extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        String[] entries = args.length > 0 ? args : new String[] { "1000:0100" };
        for (String text : entries) {
            Address entry = toAddr(text);
            disassemble(entry);
            if (getFunctionAt(entry) == null)
                createFunction(entry, entries.length == 1 ? "entry" : null);
        }
        analyzeAll(currentProgram);
        println("functions: " + currentProgram.getFunctionManager().getFunctionCount());
    }
}
