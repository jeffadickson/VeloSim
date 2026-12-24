// Finds a model's hot spots without a profiler installed. Loaded into an unchanged model with LD_PRELOAD, it notes
// where the program is after every few milliseconds of processor time, and writes the places to $SPEED_BENCH_SAMPLES
// at the end: one line per sample, either an address in the program or the name of a library function.
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <link.h>
#include <sys/time.h>
#include <ucontext.h>
#include <atomic>

namespace {
constexpr size_t limit = 1 << 18;
uintptr_t samples[limit];
std::atomic<size_t> count;

void take(int, siginfo_t*, void* context) {
    const size_t at = count.fetch_add(1, std::memory_order_relaxed);
    if (at < limit) samples[at] = static_cast<uintptr_t>(static_cast<ucontext_t*>(context)->uc_mcontext.gregs[REG_RIP]);
}

struct Program { uintptr_t base = 0, begin = 0, end = 0; };

int main_program(dl_phdr_info* info, size_t, void* data) { // The first object is the program itself.
    auto& program = *static_cast<Program*>(data);
    program.base = info->dlpi_addr;
    program.begin = ~uintptr_t{0};
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const auto& part = info->dlpi_phdr[i];
        if (part.p_type != PT_LOAD) continue;
        const uintptr_t start = info->dlpi_addr + part.p_vaddr;
        if (start < program.begin) program.begin = start;
        if (start + part.p_memsz > program.end) program.end = start + part.p_memsz;
    }
    return 1;
}

struct Sampler {
    Sampler() {
        if (!std::getenv("SPEED_BENCH_SAMPLES")) return;
        struct sigaction action{};
        action.sa_sigaction = take;
        action.sa_flags = SA_SIGINFO | SA_RESTART;
        sigaction(SIGPROF, &action, nullptr);
        const itimerval every{{0, 1000}, {0, 1000}};
        setitimer(ITIMER_PROF, &every, nullptr);
    }
    ~Sampler() {
        const itimerval never{};
        setitimer(ITIMER_PROF, &never, nullptr);
        const char* path = std::getenv("SPEED_BENCH_SAMPLES");
        std::FILE* out = path ? std::fopen(path, "w") : nullptr;
        if (!out) return;
        Program program;
        dl_iterate_phdr(main_program, &program);
        for (size_t i = 0; i < count && i < limit; ++i) {
            Dl_info info{};
            if (samples[i] >= program.begin && samples[i] < program.end) std::fprintf(out, "0x%zx\n", samples[i] - program.base);
            else if (dladdr(reinterpret_cast<void*>(samples[i]), &info) && info.dli_sname) std::fprintf(out, "%s\n", info.dli_sname);
            else std::fprintf(out, "library\n");
        }
        std::fclose(out);
    }
} sampler;
} // namespace
