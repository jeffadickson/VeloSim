// Independent scalar truth table. Codes 0,1,2,3 denote 0,1,Z,X.
#include "velosim_lv.hpp"
#include <cstdio>

int main() {
    const auto scalar = [](unsigned code) { return vsim_rt::lv_bit1(code & 1, code >> 1); };
    unsigned failures = 0;
    for (unsigned cond = 0; cond < 4; ++cond) {
        for (unsigned yes = 0; yes < 4; ++yes) {
            for (unsigned no = 0; no < 4; ++no) {
                const unsigned expected = cond == 0 ? no : cond == 1 ? yes : yes == no ? yes : 3;
                const auto result = vsim_rt::lv_cond(scalar(cond), scalar(yes), scalar(no));
                const unsigned actual = result.bit_a(0) + 2 * result.bit_b(0);
                if (actual != expected) {
                    std::fprintf(stderr, "%u ? %u : %u expected %u got %u\n", cond, yes, no, expected, actual);
                    ++failures;
                }
            }
        }
    }
    return failures ? 1 : 0;
}
