#include "Vt.h"
#include <cstdio>

int main() {
    Vt model;
    for (unsigned value = 0; value < 256; ++value) {
        model.data = value;
        for (unsigned controls = 0; controls < 4; ++controls) {
            model.a = controls & 1;
            model.b = controls >> 1;
            model.eval();
            // Count matching positions directly, including the top bit and
            // zero fill of the 129-bit operand. A duplicate adds no matches.
            unsigned single = 0, pair = 0, wide = 0;
            for (unsigned i = 0; i < 129; ++i) {
                unsigned bit = i < 8 ? (value >> i) & 1 : unsigned(i == 128);
                wide += bit == model.a;
                if (i < 8) {
                    single += bit == model.a;
                    pair += bit == model.a || bit == model.b;
                }
            }
            if (model.single_count != single || model.pair_count != pair ||
                model.duplicate_count != single || model.wide_count != wide || model.unknown_count != 0) {
                std::fprintf(stderr, "value=%u controls=%u got=%u,%u,%u,%u,%u\n", value, controls,
                    unsigned(model.single_count), unsigned(model.pair_count), unsigned(model.duplicate_count),
                    unsigned(model.wide_count), unsigned(model.unknown_count));
                return 1;
            }
        }
    }
    model.final();
}
