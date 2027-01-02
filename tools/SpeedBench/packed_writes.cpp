// Build with the generated flatnets model. See README.md.
#include "Vt.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

static void check(bool ok) {
    if (!ok) { std::fputs("packed write check failed\n", stderr); std::abort(); }
}

static void measure(const char* name, int flag) {
    const auto row = vpi_handle_by_name(const_cast<char*>(name), nullptr);
    check(row != nullptr);
    const auto width = vpi_get(vpiSize, row);
    s_vpi_vecval words[3]{};
    check(width > 0 && width <= 96);
    s_vpi_value value{};
    value.format = vpiVectorVal;
    value.value.vector = words;
    const int iterations = 100000;
    // Keep one bit forced. Time the generated force restoration as well
    // as input conversion and, for queued deposits, a flush per write.
    s_vpi_value right{};
    right.format = vpiIntVal;
    vpi_get_value(vpi_handle(vpiRightRange, row), &right);
    check(!vpi_chk_error(nullptr));
    auto bit = vpi_handle_by_index(row, right.value.integer);
    check(bit != nullptr);
    words[0].aval = 1;
    vpi_put_value(bit, &value, nullptr, vpiForceFlag);
    check(!vpi_chk_error(nullptr));
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    for (int i = 0; i < iterations; ++i) {
        words[0].aval = i << 1;
        words[1].aval = i;
        words[2].aval = i;
        vpi_put_value(row, &value, nullptr, flag);
        if (flag == vpiInertialDelay) VerilatedVpi::doInertialPuts();
    }
    const auto ns = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
    check(!vpi_chk_error(nullptr));
    vpi_get_value(row, &value);
    check(!vpi_chk_error(nullptr) && value.value.vector);
    for (int k = 0; k < width; ++k) {
        const auto data = value.value.vector[k / 32];
        const auto expected = uint32_t(words[k / 32].aval) | (k == 0);
        check(!data.bval && !(((uint32_t(data.aval) ^ expected) >> (k % 32)) & 1));
    }
    std::printf("%s %s %.2f\n", name, flag == vpiNoDelay ? "direct" : "queued", ns / iterations);
    vpi_put_value(bit, nullptr, nullptr, vpiReleaseFlag);
    check(!vpi_chk_error(nullptr));
}

int main() {
    VerilatedContext context;
    Vt model(&context);
    model.eval();
    for (auto* name : {"t.matrix[2]", "t.cube[-1][3]", "t.wide_rows[7]", "t.wide_rows[63]"})
        for (int flag : {vpiNoDelay, vpiInertialDelay}) measure(name, flag);
    model.final();
}
