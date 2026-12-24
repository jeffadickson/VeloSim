// C side of csharp_exportsettle.sv.
#include "svdpi.h"

extern "C" void set_value(const svBitVecVal* v);

extern "C" void settle_poke(int v) {
    svSetScope(svGetScopeFromName("top.t.h"));
    const svBitVecVal words[2] = {static_cast<svBitVecVal>(v), 0};
    set_value(words);
}
