// Single-thread flat VPI microbenchmark. Register the same word storage as
// generated models, excluding elaboration, evaluation and lookup from timing.
// clang++ -std=c++26 -O3 -pthread -Inative/compiler tools/SpeedBench/packed_rows.cpp -o packed_rows
#include "velosim_verilated.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>

static void check(bool ok) {
    if (!ok) { std::fputs("packed row check failed\n", stderr); std::abort(); }
}

static PLI_INT32 changed(p_cb_data) { return 0; }

static void measure(int width, int rows, bool four) {
    const int bits = rows * width;
    std::mt19937_64 random(137);
    std::vector<uint64_t> a((bits + 63) / 64), b(a.size());
    for (auto& word : a) word = random();
    if (four) for (auto& word : b) word = random();
    VerilatedContext context;
    auto& rt = vsim_rt::Runtime::instance();
    rt.attach(&context, [] {}, &context, "packed_rows");
    rt.add_scope("t", "t", -1);
    rt.add_sig(0, "data", a.data(), bits, 0, false, bits - 1, 0, true, four ? b.data() : nullptr);
    rt.sigs.back().packed_ranges = {{rows - 1, 0}, {width - 1, 0}};
    rt.net_forces.try_emplace(a.data());
    char name[] = "t.data";
    const auto parent = vpi_handle_by_name(name, nullptr);
    s_vpi_value value{};
    value.format = vpiVectorVal;
    // Check every bit and the final word padding independently before timing.
    for (int row = 0; row < rows; ++row) {
        auto handle = vpi_handle_by_index(parent, row);
        check(handle && vpi_get(vpiSize, handle) == width);
        vpi_get_value(handle, &value);
        check(!vpi_chk_error(nullptr) && value.value.vector);
        for (int k = 0; k < ((width + 31) / 32) * 32; ++k) {
            const int at = row * width + k;
            const auto expected = [&](const auto& words) {
                return k < width && ((words[at / 64] >> (at % 64)) & 1);
            };
            const auto data = value.value.vector[k / 32];
            check(((uint32_t(data.aval) >> (k % 32)) & 1) == expected(a));
            check(((uint32_t(data.bval) >> (k % 32)) & 1) == expected(b));
        }
    }
    const auto row = vpi_handle_by_index(parent, rows - 1);
    s_cb_data cb{};
    cb.reason = cbValueChange;
    cb.obj = row;
    cb.cb_rtn = changed;
    const auto subscription = vpi_register_cb(&cb);
    check(subscription && !VerilatedVpi::callValueCbs());
    auto& plane = four ? b : a;
    plane[0] ^= 1;
    check(!VerilatedVpi::callValueCbs());
    plane[(bits - 1) / 64] ^= 1ULL << ((bits - 1) % 64);
    check(VerilatedVpi::callValueCbs() && !VerilatedVpi::callValueCbs());
    const int iterations = 100000;
    auto ns = [&](auto run) {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        for (int i = 0; i < iterations; ++i) run();
        return std::chrono::duration<double, std::nano>(Clock::now() - start).count() / iterations;
    };
    uint64_t sum = 0;
    const double read = ns([&] {
        vpi_get_value(row, &value);
        sum += uint32_t(value.value.vector[0].aval);
    });
    const double poll = ns([&] { check(!VerilatedVpi::callValueCbs()); });
    std::printf("%d %d %d %.2f %.2f %llu\n", four ? 4 : 2, width, rows, read, poll,
                static_cast<unsigned long long>(sum));
    check(vpi_remove_cb(subscription));
    rt.detach(&context);
}

int main() {
    for (bool four : {false, true}) {
        measure(73, 4, four);
        measure(73, 1024, four);
        measure(64, 1024, four);
        measure(513, 128, four);
    }
}
