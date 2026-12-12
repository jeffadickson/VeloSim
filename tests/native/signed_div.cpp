#include "Vt.h"
#include <cstdint>
#include <cstdio>

int main() {
    Vt model;
    // +2^63 truncated to 64 bits is the original sign bit. Never evaluate
    // the overflowing signed division in the reference implementation.
    model.a = uint64_t{1} << 63;
    model.b = UINT64_MAX;
    model.eval();
    if (model.q != model.a || model.r != 0) {
        std::fprintf(stderr, "minimum / -1: q=%llx r=%llx\n",
                     static_cast<unsigned long long>(model.q), static_cast<unsigned long long>(model.r));
        return 1;
    }
    // Promote to int before division. The explicit zero-divisor result
    // applies only to the two-state compatibility mode.
    for (int x = -128; x < 128; ++x) {
        for (int y = -128; y < 128; ++y) {
            model.x = static_cast<uint8_t>(x);
            model.y = static_cast<uint8_t>(y);
            model.eval();
            if (model.q8 != static_cast<uint8_t>(y ? x / y : 0) ||
                model.r8 != static_cast<uint8_t>(y ? x % y : 0)) {
                std::fprintf(stderr, "byte division failed at %d / %d\n", x, y);
                return 2;
            }
        }
    }
    model.final();
}
