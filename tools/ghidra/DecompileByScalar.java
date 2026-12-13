// Decompiles every function with an instruction that uses one of the given
// numbers as a constant (a size, a resource number, an offset in DS), and
// lists those instructions.
// Usage (arguments after the script name):
//   -postScript DecompileByScalar.java <number>... <output file>
// Numbers in decimal or 0x hexadecimal.
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.scalar.Scalar;

import java.io.PrintWriter;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.Set;

public class DecompileByScalar extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Set<Long> values = new HashSet<>();
        for (int i = 0; i + 1 < args.length; i++) {
            values.add(Long.decode(args[i]));
        }
        Set<Function> functions = new LinkedHashSet<>();
        InstructionIterator it = currentProgram.getListing().getInstructions(true);
        while (it.hasNext() && !monitor.isCancelled()) {
            Instruction ins = it.next();
            for (int op = 0; op < ins.getNumOperands(); op++) {
                for (Object o : ins.getOpObjects(op)) {
                    if (o instanceof Scalar && values.contains(((Scalar) o).getUnsignedValue())) {
                        Function f = getFunctionContaining(ins.getAddress());
                        println("USE " + ins.getAddress() + "  " + ins + (f != null ? "  in " + f.getName() : "  (no function)"));
                        if (f != null) {
                            functions.add(f);
                        }
                    }
                }
            }
        }
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[args.length - 1], "UTF-8")) {
            for (Function f : functions) {
                DecompileResults res = dec.decompileFunction(f, 60, monitor);
                out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
                out.println(res.decompileCompleted() ? res.getDecompiledFunction().getC() : "// decompile failed");
            }
        }
        println("DECOMPILED " + functions.size() + " functions");
    }
}
