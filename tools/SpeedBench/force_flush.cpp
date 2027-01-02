// Single-thread flat VPI variable-force benchmark. See README.md.
#include "velosim_verilated.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static void check(bool ok) {
    if (!ok) { std::fputs("force flush check failed\n", stderr); std::abort(); }
}

static void measure(int size) {
    std::vector<uint32_t> values(size);
    VerilatedContext context;
    auto& rt = vsim_rt::Runtime::instance();
    rt.attach(&context, [] {}, &context, "force_flush");
    rt.add_scope("t", "t", -1);
    for (int i = 0; i < size; ++i) {
        const auto name = "v" + std::to_string(i);
        rt.add_sig(0, name.c_str(), &values[i], 32, 0, false);
    }
    auto handle = [](int i) {
        auto path = "t.v" + std::to_string(i);
        auto h = vpi_handle_by_name(path.data(), nullptr);
        check(h != nullptr);
        return h;
    };
    const auto target = handle(0);
    const int indices[] = {1, size / 2, size - 1};
    s_vpi_value value{};
    value.format = vpiIntVal;
    for (int active : {0, 3}) {
        for (int j = 0; j < active; ++j) {
            value.value.integer = indices[j];
            vpi_put_value(handle(indices[j]), &value, nullptr, vpiForceFlag);
            check(!vpi_chk_error(nullptr));
        }
        for (bool deposit : {false, true}) {
            // Double until one sample spans at least 10 ms. This keeps
            // fast empty flushes measurable without expensive long scans.
            using Clock = std::chrono::steady_clock;
            for (int n = 16; ; n *= 2) {
                values[0] = 0;
                for (int i : indices) values[i] = 0;
                const auto start = Clock::now();
                for (int i = 1; i <= n; ++i) {
                    if (deposit) {
                        value.value.integer = i;
                        vpi_put_value(target, &value, nullptr, vpiInertialDelay);
                    }
                    VerilatedVpi::doInertialPuts();
                    // Keep consecutive empty flushes distinct under optimization.
                    std::atomic_signal_fence(std::memory_order_seq_cst);
                }
                const auto elapsed = Clock::now() - start;
                check(!vpi_chk_error(nullptr));
                check(values[0] == (deposit ? uint32_t(n) : 0u));
                for (int i : indices) check(values[i] == (active ? uint32_t(i) : 0u));
                if (elapsed >= std::chrono::milliseconds(10) || n >= (1 << 25)) {
                    const double ns = std::chrono::duration<double, std::nano>(elapsed).count();
                    std::printf("%d %d %s %.2f\n", size, active, deposit ? "queued" : "empty", ns / n);
                    break;
                }
            }
        }
    }
    for (int i : indices) {
        vpi_put_value(handle(i), &value, nullptr, vpiReleaseFlag);
        check(!vpi_chk_error(nullptr));
        values[i] = 0;
    }
    VerilatedVpi::doInertialPuts();
    for (int i : indices) check(values[i] == 0);
    rt.detach(&context);
}

int main() {
    measure(16);
    measure(65536);
}
