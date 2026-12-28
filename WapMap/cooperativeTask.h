#pragma once

#ifdef _WIN32
#include <windows.h>
#else
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700 // macOS hides ucontext without it
#endif
#include <ucontext.h>
#include <cstdint>
#include <memory>
#endif
#include <chrono>
#include <exception>
#include <functional>
#include <stdexcept>
#include <utility>

// Runs stackful work in bounded slices on the calling thread. In particular,
// renderer calls never migrate to a worker without a graphics context.
class CooperativeTask {
    struct Cancelled {};
#ifdef _WIN32
    void* fiber = nullptr;
    void* caller = nullptr;
#else
    static constexpr size_t stackSize = 8 << 20; // committed by the system only when used
    std::unique_ptr<char[]> stack;
    ucontext_t fiber{};
    ucontext_t caller{};
#endif
    bool cancelled = false;
    bool finished = false;
    std::exception_ptr error;
    std::chrono::steady_clock::time_point deadline;
    std::function<void(CooperativeTask&)> work;

    void Execute() {
        auto& task = *this;
        try {
            if (task.cancelled) throw Cancelled{};
            task.work(task);
        } catch (const Cancelled&) {
        } catch (...) {
            task.error = std::current_exception();
        }
        task.finished = true;
        SwitchToCaller();
    }

#ifdef _WIN32
    static void WINAPI Run(void* parameter) { static_cast<CooperativeTask*>(parameter)->Execute(); }

    void SwitchToCaller() { SwitchToFiber(caller); }
#else
    // makecontext passes only ints
    static void Run(unsigned high, unsigned low) {
        reinterpret_cast<CooperativeTask*>(static_cast<std::uintptr_t>(std::uint64_t{high} << 32 | low))->Execute();
    }

    void SwitchToCaller() { swapcontext(&fiber, &caller); }
#endif

public:
    explicit CooperativeTask(std::function<void(CooperativeTask&)> work) : work(std::move(work)) {
#ifdef _WIN32
        fiber = CreateFiberEx(0, 0, FIBER_FLAG_FLOAT_SWITCH, Run, this);
        if (!fiber) throw std::runtime_error("Unable to create cooperative task");
#else
        if (getcontext(&fiber)) throw std::runtime_error("Unable to create cooperative task");
        stack.reset(new char[stackSize]);
        fiber.uc_stack.ss_sp = stack.get();
        fiber.uc_stack.ss_size = stackSize;
        const auto address = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this));
        makecontext(&fiber, reinterpret_cast<void (*)()>(Run), 2, static_cast<unsigned>(address >> 32),
                    static_cast<unsigned>(address));
#endif
    }
    CooperativeTask(const CooperativeTask&) = delete;
    CooperativeTask& operator=(const CooperativeTask&) = delete;

    ~CooperativeTask() {
        if (!finished) {
            cancelled = true;
            Resume(); // Unwind the suspended stack before releasing it.
        }
#ifdef _WIN32
        DeleteFiber(fiber);
#endif
    }

    void Checkpoint() {
        if (cancelled) throw Cancelled{};
        if (std::chrono::steady_clock::now() >= deadline) {
            SwitchToCaller();
            if (cancelled) throw Cancelled{};
        }
    }

    bool Resume(std::chrono::milliseconds budget = std::chrono::milliseconds(12)) {
        if (finished) return true;
#ifdef _WIN32
        const bool converted = !IsThreadAFiber();
        caller = converted ? ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH) : GetCurrentFiber();
        if (!caller) throw std::runtime_error("Unable to enter cooperative task");
        deadline = std::chrono::steady_clock::now() + budget;
        SwitchToFiber(fiber);
        if (converted) ConvertFiberToThread();
#else
        deadline = std::chrono::steady_clock::now() + budget;
        if (swapcontext(&caller, &fiber)) throw std::runtime_error("Unable to enter cooperative task");
#endif
        return finished;
    }

    void RethrowError() const { if (error) std::rethrow_exception(error); }
};
