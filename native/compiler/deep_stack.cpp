#include "deep_stack.hpp"

#include <cerrno>
#include <cstddef>
#include <exception>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <process.h>
#else
#include <pthread.h>
#endif

namespace velosim::compiler {
namespace {

// A debug build needs up to 60 KB for each level of nested statements, an optimized one about 3 KB.
constexpr size_t kLargest = sizeof(void*) >= 8 ? size_t{512} << 20 : size_t{64} << 20;
constexpr size_t kSmallest = size_t{16} << 20;

thread_local bool deep = false;

struct Job {
    const std::function<void()>& work;
    std::exception_ptr failure;

    void run() noexcept {
        deep = true;
        try {
            work();
        } catch (...) {
            failure = std::current_exception();
        }
    }
};

#ifdef _WIN32
unsigned __stdcall enter(void* job) {
    static_cast<Job*>(job)->run();
    return 0;
}

/// 0, or the error that kept the thread from starting.
int run_with(size_t stack, Job& job) {
    // Without the flag the size would be committed at once.
    const auto thread = _beginthreadex(nullptr, static_cast<unsigned>(stack), enter, &job, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!thread) return errno ? errno : EAGAIN;
    const auto handle = reinterpret_cast<HANDLE>(thread);
    WaitForSingleObject(handle, INFINITE);
    CloseHandle(handle);
    return 0;
}
#else
extern "C" void* velosim_enter_deep_stack(void* job) {
    static_cast<Job*>(job)->run();
    return nullptr;
}

/// 0, or the error that kept the thread from starting.
int run_with(size_t stack, Job& job) {
    pthread_attr_t attributes;
    if (const int error = pthread_attr_init(&attributes)) return error;
    int error = pthread_attr_setstacksize(&attributes, stack);
    pthread_t thread{};
    if (!error) error = pthread_create(&thread, &attributes, velosim_enter_deep_stack, &job);
    pthread_attr_destroy(&attributes);
    if (!error) pthread_join(thread, nullptr);
    return error;
}
#endif

} // namespace

void on_deep_stack(const std::function<void()>& work) {
    if (deep) return work();
    Job job{work, nullptr};
    // A limit on address space can rule out the largest size.
    int error = 0;
    for (size_t stack = kLargest; stack >= kSmallest; stack /= 2) {
        error = run_with(stack, job);
        if (!error) break;
    }
    if (error) throw std::system_error(error, std::generic_category(), "no thread for the code generator");
    if (job.failure) std::rethrow_exception(job.failure);
}

} // namespace velosim::compiler
