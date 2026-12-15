// A fingerprint of each function, to pair the functions of two versions of
// the program (1.0 and 1.3) whose code moved: one line per function with its
// entry, its number of instructions, its instructions with the addresses
// left out (mnemonics and registers; numbers below 0x100 kept, which are
// fields and small constants), and the DS-sized numbers it uses (to compare
// with the other version's data, which also moved).
// Arguments: output file
//@category PrinceOfPersia

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;

import java.io.PrintWriter;

public class FunctionPrints extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        try (PrintWriter out = new PrintWriter(args[0], "UTF-8")) {
            Listing listing = currentProgram.getListing();
            for (Function f : listing.getFunctions(true)) {
                StringBuilder shape = new StringBuilder();
                StringBuilder numbers = new StringBuilder();
                int count = 0;
                InstructionIterator it = listing.getInstructions(f.getBody(), true);
                while (it.hasNext()) {
                    Instruction ins = it.next();
                    count++;
                    shape.append(ins.getMnemonicString());
                    for (int op = 0; op < ins.getNumOperands(); op++) {
                        shape.append(op == 0 ? " " : ",");
                        for (Object o : ins.getOpObjects(op)) {
                            if (o instanceof Register) {
                                shape.append(((Register) o).getName());
                            } else if (o instanceof Scalar) {
                                long v = ((Scalar) o).getUnsignedValue() & 0xffff;
                                if (v < 0x100)
                                    shape.append(Long.toHexString(v));
                                else {
                                    shape.append('#');
                                    numbers.append(Long.toHexString(v)).append(' ');
                                }
                            } else if (o instanceof Address) {
                                shape.append('@');
                            }
                            shape.append('.');
                        }
                    }
                    shape.append(';');
                }
                out.println(f.getEntryPoint() + "\t" + count + "\t" + shape.toString().hashCode() + "\t"
                            + f.getName() + "\t" + numbers.toString().trim() + "\t" + shape);
            }
        }
    }
}
