#include "Vt.h"
#include <cstdio>

// Enumerate every four-symbol input and every ordered pair of controls.
// Use radix-four digits for the independent per-position reference.
int main() {
    Vt model;
    for (unsigned word = 0; word < 256; ++word) {
        for (unsigned a = 0; a < 4; ++a) for (unsigned b = 0; b < 4; ++b) {
            model.a = vsim_rt::lv_bit1(a & 1, a >> 1);
            model.b = vsim_rt::lv_bit1(b & 1, b >> 1);
            unsigned selected = 0, ones = 0;
            for (unsigned i = 0; i < 4; ++i) {
                const unsigned digit = (word >> (2*i)) & 3;
                model.data.set_bit(i, digit & 1, digit >> 1);
                selected += digit == a || digit == b;
                ones += digit == 1;
            }
            model.eval();
            if (model.selected.has_unknown() || model.ones.has_unknown() ||
                model.selected.a[0] != selected || model.ones.a[0] != ones) {
                std::fprintf(stderr, "word=%u controls=%u,%u expected=%u,%u\n", word, a, b, selected, ones);
                return 1;
            }
        }
    }
    model.final();
}
