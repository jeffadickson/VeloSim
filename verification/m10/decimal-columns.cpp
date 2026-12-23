// VSIM-M10-QUAL-090. Compute field widths from exact integer extrema.
// Exercise the known and X/Z display paths independently of HDL parsing.
#include "velosim_verilated.hpp"

int main() {
    using namespace vsim_rt;
    for (unsigned w = 1; w <= 64; ++w) {
        const uint64_t mask = UINT64_MAX >> (64 - w);
        for (bool sign : {false, true}) {
            const uint64_t limit = sign ? (uint64_t{1} << (w - 1)) : mask;
            const auto full = (sign ? "-" : "") + std::to_string(limit);
            const auto pad = std::string(full.size() - 1, ' ');
            if (fmt_digits(FmtArg::u64(limit, w, sign), 'd', false, 0) != full ||
                fmt_digits(FmtArg::u64(0, w, sign), 'd', false, 0) != pad + "0" ||
                fmt_digits(FmtArg::u64(0, w, sign), 'd', true, 0) != "0" ||
                fmt_digits(FmtArg::u64(0, w, sign), 'd', false, 3) != "  0") {
                std::fprintf(stderr, "known width=%u signed=%d\n", w, sign);
                return 1;
            }
            for (bool x : {false, true}) {
                auto unknown = FmtArg::wide_own(&mask, w, sign);
                unknown.k = FmtArg::LogicBits;
                unknown.own = {x ? mask : 0, mask};
                if (fmt_digits(unknown, 'd', false, 0) != pad + (x ? "x" : "z")) {
                    std::fprintf(stderr, "unknown width=%u signed=%d\n", w, sign);
                    return 1;
                }
            }
        }
    }
    std::puts("128 width/sign combinations passed");
}
