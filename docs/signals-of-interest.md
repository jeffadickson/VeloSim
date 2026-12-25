# Signals of interest

A design rule for the generator (`native/compiler/cpp_codegen.cpp` and its `.inc` files) and the runtime
(`velosim_verilated.hpp`):

> A model reads, writes, compares and tracks only the bits that changed and that something uses. Code that does more says
> why in a comment.

Most slowdowns found so far broke this rule: whole buses copied and compared because of one field, all logic evaluated
again after any change, waveform and VPI bookkeeping with nobody looking, assertions that settled the design twice.

## What it means in practice

- **Work follows changes.** The cost of a step depends on what changed in it, not on the size of the design. A loop over
  all signals, all waiting processes or all properties in a step needs a reason.
- **Work follows use.** A wire that nothing reads isn't calculated. If only one field of it is read, only that field is.
  Tracing, VPI, coverage, forces and unknown bits cost nothing in a model that doesn't use them.
- **One feature doesn't slow the rest.** If a construct can't be tracked, only the logic that depends on it loses the
  tracking. A new `return keep("...")` in `plan_settle()` turns it off for the whole model, so it is a last resort.
- **Copies are work.** Values move by reference or by field. A function argument, a port or a loop doesn't copy an array
  of which it reads one element.
- **No memory from the heap in a step.** Objects that every clock creates and frees belong in storage that stays.

## When more is right

Doing more can be faster. A test for a change costs a few instructions, and a wrong branch guess costs as much as about 50.
Cheap logic therefore shares one test, and a model measures at run time whether its tests pay off (`_choose_version`).
Copying a block of registers is cheaper than finding out which of them changed. Such places name the measurement in a
comment.

## Checking a change

`tools/SignalsOfInterest` holds small designs, each with one pattern that invites wasted work, and `measure.sh`, which counts
instructions per clock cycle in VeloSim and Verilator. Add a design there when a new pattern turns up. Counts are not run
times: Callgrind counts each byte of a `rep movsb`, which is how `memcpy` moves more than about 2 KB, so large copies look
far more expensive than they are.

`refarray` is expected to differ: Verilator 5.050 copies only the chosen element of an `inout` array into the task, and the
others read 0.
