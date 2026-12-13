// 16-bit DOS programs reach their texts through the data segment (DS), and
// Ghidra does not link those uses by itself. This script finds a text in the
// program's bytes, works out its offset inside DGROUP, and decompiles every
// function with an instruction that uses that offset as a constant.
// Usage (arguments after the script name):
//   -postScript DecompileByDsString.java <DGROUP segment, e.g. 0x2ba3> <text>... <output file>
// The text is searched as plain bytes (write \x20 for spaces: Ghidra's .bat
// breaks arguments on them).
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.scalar.Scalar;

import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Map;

public class DecompileByDsString extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        long dgroup = Long.decode(args[0]);
        Map<Function, String> functions = new LinkedHashMap<>();
        for (int i = 1; i + 1 < args.length; i++) {
            String text = args[i].replace("\\x20", " ");
            byte[] bytes = text.getBytes(StandardCharsets.ISO_8859_1);
            Address found = currentProgram.getMemory().findBytes(
                currentProgram.getMinAddress(), bytes, null, true, monitor);
            while (found != null) {
                long linear = found.getOffset();          // Ghidra's segmented addresses: offset = linear
                long dsOffset = linear - dgroup * 16;
                if (dsOffset >= 0 && dsOffset < 0x10000) {
                    println("TEXT \"" + text + "\" at " + found + " DS:0x" + Long.toHexString(dsOffset));
                    collectUses(dsOffset, text, functions);
                }
                found = currentProgram.getMemory().findBytes(found.add(1), bytes, null, true, monitor);
            }
        }
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[args.length - 1], "UTF-8")) {
            for (Map.Entry<Function, String> entry : functions.entrySet()) {
                Function f = entry.getKey();
                DecompileResults res = dec.decompileFunction(f, 60, monitor);
                out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint() + " (uses " + entry.getValue() + ")");
                out.println(res.decompileCompleted() ? res.getDecompiledFunction().getC() : "// decompile failed");
            }
        }
        println("DECOMPILED " + functions.size() + " functions");
    }

    private void collectUses(long dsOffset, String text, Map<Function, String> functions) {
        InstructionIterator it = currentProgram.getListing().getInstructions(true);
        while (it.hasNext() && !monitor.isCancelled()) {
            Instruction ins = it.next();
            for (int op = 0; op < ins.getNumOperands(); op++) {
                for (Object o : ins.getOpObjects(op)) {
                    if (o instanceof Scalar && ((Scalar) o).getUnsignedValue() == dsOffset) {
                        Function f = getFunctionContaining(ins.getAddress());
                        println("  USE " + ins.getAddress() + "  " + ins
                            + (f != null ? "  in " + f.getName() : "  (no function)"));
                        if (f != null) {
                            functions.putIfAbsent(f, "\"" + text + "\"");
                        }
                    }
                }
            }
        }
    }
}
