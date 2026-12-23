// Lists every call to the functions given and decompiles the functions that
// make them (each once), with the address of each call. Writes their C to a
// file.
// Usage (arguments after the script name):
//   -postScript CallersOf.java <segment:offset>... <output file>
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

import java.io.PrintWriter;
import java.util.LinkedHashMap;
import java.util.Map;

public class CallersOf extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Map<Function, StringBuilder> callers = new LinkedHashMap<>();
        for (int i = 0; i + 1 < args.length; i++) {
            Address target = toAddr(args[i]);
            for (Reference ref : getReferencesTo(target)) {
                if (!ref.getReferenceType().isCall())
                    continue;
                Function f = getFunctionContaining(ref.getFromAddress());
                if (f == null)
                    continue;
                callers.computeIfAbsent(f, k -> new StringBuilder())
                    .append(" ").append(args[i]).append(" from ").append(ref.getFromAddress());
            }
        }
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[args.length - 1], "UTF-8")) {
            for (Map.Entry<Function, StringBuilder> e : callers.entrySet()) {
                Function f = e.getKey();
                DecompileResults r = dec.decompileFunction(f, 60, monitor);
                out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint() + " //" + e.getValue());
                out.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// failed");
            }
        }
        println("DONE " + callers.size());
    }
}
