// For each function, the functions it calls, in the order of its
// instructions: one line per function, its entry, a tab and the entries it
// calls separated by spaces. To pair the functions of two versions (1.0 and
// 1.3) that FunctionPrints.java could not pair: two paired functions call
// their own versions of the same functions in the same order.
// Arguments: output file
//@category PrinceOfPersia

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.Address;
import ghidra.program.model.symbol.Reference;

import java.io.PrintWriter;

public class CallLists extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            Listing listing = currentProgram.getListing();
            for (Function f : listing.getFunctions(true)) {
                StringBuilder line = new StringBuilder(f.getEntryPoint().toString()).append('\t');
                InstructionIterator it = listing.getInstructions(f.getBody(), true);
                while (it.hasNext()) {
                    Instruction ins = it.next();
                    if (!ins.getFlowType().isCall())
                        continue;
                    for (Reference ref : ins.getReferencesFrom()) {
                        if (!ref.getReferenceType().isCall())
                            continue;
                        Function callee = getFunctionAt(ref.getToAddress());
                        if (callee != null)
                            line.append(callee.getEntryPoint()).append(' ');
                    }
                }
                out.println(line.toString().trim());
            }
        }
    }
}
