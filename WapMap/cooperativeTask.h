#pragma once

#include <windows.h>
#include <chrono>
#include <exception>
#include <functional>
#include <stdexcept>
#include <utility>

// Runs stackful work in bounded slices on the calling thread. In particular,
// renderer calls never migrate to a worker without a graphics context.
class CooperativeTask {
    struct Cancelled {};
    void* fiber = nullptr;
    void* caller = nullptr;
    bool cancelled = false;
    bool finished = false;
    std::exception_ptr error;
    std::chrono::steady_clock::time_point deadline;
    std::function<void(CooperativeTask&)> work;

    static void WINAPI Run(void* parameter) {
        auto& task = *static_cast<CooperativeTask*>(parameter);
        try {
            if (task.cancelled) throw Cancelled{};
            task.work(task);
        } catch (const Cancelled&) {
        } catch (...) {
            task.error = std::current_exception();
        }
        task.finished = true;
        SwitchToFiber(task.caller);
    }

public:
    explicit CooperativeTask(std::function<void(CooperativeTask&)> work) : work(std::move(work)) {
        fiber = CreateFiberEx(0, 0, FIBER_FLAG_FLOAT_SWITCH, Run, this);
        if (!fiber) throw std::runtime_error("Unable to create cooperative task");
    }
    CooperativeTask(const CooperativeTask&) = delete;
    CooperativeTask& operator=(const CooperativeTask&) = delete;

    ~CooperativeTask() {
        if (!finished) {
            cancelled = true;
            Resume(); // Unwind the suspended stack before releasing it.
        }
        DeleteFiber(fiber);
    }

    void Checkpoint() {
        if (cancelled) throw Cancelled{};
        if (std::chrono::steady_clock::now() >= deadline) {
            SwitchToFiber(caller);
            if (cancelled) throw Cancelled{};
        }
    }

    bool Resume(std::chrono::milliseconds budget = std::chrono::milliseconds(12)) {
        if (finished) return true;
        const bool converted = !IsThreadAFiber();
        caller = converted ? ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH) : GetCurrentFiber();
        if (!caller) throw std::runtime_error("Unable to enter cooperative task");
        deadline = std::chrono::steady_clock::now() + budget;
        SwitchToFiber(fiber);
        if (converted) ConvertFiberToThread();
        return finished;
    }

    void RethrowError() const { if (error) std::rethrow_exception(error); }
};
