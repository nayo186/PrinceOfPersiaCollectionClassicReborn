// Ghidra 12 computes the target of some near calls (CALL rel16, opcode E8)
// of 16-bit DOS programs in the wrong segment: in PRINCE.EXE, a call at
// 1cc8:0f70 to 1cc8:987a is shown as a call to 1000:64fa. This script works
// out each target as the CPU does (same segment, offset wrapped at 64 KB),
// overrides the call with the right one (the decompiler follows it), and
// creates the function there if there is none. Run it with run.ps1 -Write.
// Usage: -postScript FixNearCalls.java
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.address.SegmentedAddress;
import ghidra.program.model.address.SegmentedAddressSpace;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.RefType;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceManager;
import ghidra.program.model.symbol.SourceType;

import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

public class FixNearCalls extends GhidraScript {
    @Override
    public void run() throws Exception {
        ReferenceManager refs = currentProgram.getReferenceManager();
        List<Instruction> calls = new ArrayList<>();
        InstructionIterator it = currentProgram.getListing().getInstructions(true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            if (ins.getLength() == 3 && (ins.getByte(0) & 0xff) == 0xE8) {
                calls.add(ins);
            }
        }
        int fixed = 0;
        Set<Address> targets = new LinkedHashSet<>();
        for (Instruction ins : calls) {
            // Overlay blocks (DosOverlays.java) have plain addresses: not here
            if (!(ins.getAddress() instanceof SegmentedAddress))
                continue;
            SegmentedAddress at = (SegmentedAddress) ins.getAddress();
            int rel = (short) ((ins.getByte(1) & 0xff) | ((ins.getByte(2) & 0xff) << 8));
            int offset = (at.getSegmentOffset() + 3 + rel) & 0xffff;
            Address target = ((SegmentedAddressSpace) at.getAddressSpace()).getAddress(at.getSegment(), offset);
            Address shown = null;
            for (Reference r : refs.getReferencesFrom(at)) {
                if (r.getReferenceType().isCall()) {
                    shown = r.getToAddress();
                }
            }
            if (shown != null && shown.getOffset() == target.getOffset()) {
                continue;  // already right (same linear address)
            }
            for (Reference r : refs.getReferencesFrom(at)) {
                if (r.getReferenceType().isCall()) {
                    refs.delete(r);
                }
            }
            Reference r = refs.addMemoryReference(at, target, RefType.CALL_OVERRIDE_UNCONDITIONAL,
                SourceType.USER_DEFINED, 0);
            refs.setPrimary(r, true);
            targets.add(target);
            fixed++;
        }
        int created = 0;
        for (Address target : targets) {
            if (getInstructionAt(target) == null) {
                new DisassembleCommand(target, null, true).applyTo(currentProgram, monitor);
            }
            Function f = getFunctionAt(target);
            if (f == null && getFunctionContaining(target) == null) {
                if (createFunction(target, null) != null) {
                    created++;
                }
            }
        }
        println("CALLS " + calls.size() + " fixed=" + fixed + " targets=" + targets.size() + " new functions=" + created);
    }
}
