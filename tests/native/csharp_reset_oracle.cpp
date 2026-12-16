// VSIM-M10-QUAL-208. Compare the context to an independently stepped
// standard engine. Interleaving two contexts must preserve both streams.
#include "velosim_verilated.hpp"
#include <limits>
#include <random>

int main() {
    VerilatedContext a,b;
    for (int seed : {1,17,42,std::numeric_limits<int>::max()}) {
        a.randSeed(seed);
        b.randSeed(seed);
        std::mt19937_64 reference(seed);
        for (unsigned width=1;width<=64;++width) {
            const auto mask=std::numeric_limits<uint64_t>::max()>>(64-width);
            a.randReset(0);
            if (a.resetBits(width)!=0) return 1;
            a.randReset(1);
            if (a.resetBits(width)!=mask) return 2;
            a.randReset(2);
            b.randReset(2);
            const auto expected=reference() & mask;
            if (a.resetBits(width)!=expected || b.resetBits(width)!=expected) return 3;
        }
        a.randSeed(seed);
        if (a.resetBits(64)!=std::mt19937_64(seed)()) return 4;
    }
    const char* args[]={"sim","+verilator+rand+reset+2","+verilator+seed+0"};
    a.commandArgs(3,args);
    if (a.randSeed()<=0 || a.randReset()!=2 || a.gotError()) return 5;
    b.randSeed(a.randSeed());
    if (a.resetBits(64)!=b.resetBits(64)) return 6;
    Verilated::randReset(2);
    Verilated::randSeed(19);
    if (Verilated::randReset()!=2 || Verilated::randSeed()!=19) return 7;
    VerilatedContext invalid;
    invalid.resetBits(0);
    invalid.resetBits(65);
    invalid.randReset(3);
    invalid.randSeed(-1);
    return invalid.gotError() && invalid.errorCount()==4 ? 0 : 8;
}
