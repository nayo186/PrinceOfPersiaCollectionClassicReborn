// Prints every function of the program: address, size in bytes and name.
// Usage: -postScript FunctionTable.java <output file>
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;

import java.io.PrintWriter;

public class FunctionTable extends GhidraScript {
    @Override
    public void run() throws Exception {
        try (PrintWriter out = new PrintWriter(getScriptArgs()[0], "UTF-8")) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                out.println(f.getEntryPoint() + " " + f.getBody().getNumAddresses() + " " + f.getName());
            }
        }
    }
}
