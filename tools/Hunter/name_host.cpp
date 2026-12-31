// A handle can consistently read back its own bad writes. Check both
// directions against the public C++ member on a separately compiled model.
#include "Vt.h"
#include <cstdio>
#include <cstdint>

static bool check(const char* path, uint32_t& member) {
    const auto h = vpi_handle_by_name(const_cast<char*>(path), nullptr);
    if (!h) return false;
    s_vpi_value value{};
    value.format = vpiIntVal;
    vpi_get_value(h, &value);
    if (uint32_t(value.value.integer) != member) return false;
    const auto wanted = member ^ 0x5a5a5a5au;
    value.value.integer = static_cast<PLI_INT32>(wanted);
    vpi_put_value(h, &value, nullptr, vpiInertialDelay);
    VerilatedVpi::doInertialPuts();
    return member == wanted;
}

int main() {
    VerilatedContext context;
    Vt model(&context, "");
    model.eval();
    if (model._aborted || context.gotError()) return 1;
#define CHECK_PORT(p) if (!check("t." #p, model.p)) { std::fprintf(stderr, "VPI mismatch on " #p "\n"); return 2; }
    CHECK_PORT(d)
    CHECK_PORT(name)
    CHECK_PORT(t0)
    CHECK_PORT(s0)
    CHECK_PORT(v)
    CHECK_PORT(rt)
    CHECK_PORT(nm)
    CHECK_PORT(ctx)
    CHECK_PORT(c)
    CHECK_PORT(a)
    CHECK_PORT(a0)
#undef CHECK_PORT
    model.final();
}
