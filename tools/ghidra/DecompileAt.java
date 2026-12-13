// Decompiles the functions that start at the addresses given, creating them
// first when Ghidra has none there (code reached only through a table of
// pointers, such as the cutscenes). Writes their C to a file.
// Usage (arguments after the script name):
//   -postScript DecompileAt.java <segment:offset>... <output file>
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

import java.io.PrintWriter;

public class DecompileAt extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        // Create every function first, so calls between them are known
        for (int i = 0; i + 1 < args.length; i++) {
            Address at = toAddr(args[i]);
            if (getFunctionAt(at) == null) {
                new DisassembleCommand(at, null, true).applyTo(currentProgram, monitor);
                new CreateFunctionCmd(at).applyTo(currentProgram, monitor);
            }
        }
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[args.length - 1], "UTF-8")) {
            for (int i = 0; i + 1 < args.length; i++) {
                Function f = getFunctionAt(toAddr(args[i]));
                if (f == null) {
                    out.println("// ===== no function at " + args[i]);
                    continue;
                }
                DecompileResults r = dec.decompileFunction(f, 60, monitor);
                out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
                out.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// failed");
            }
        }
        println("DONE");
    }
}
