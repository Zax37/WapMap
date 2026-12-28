#include "../../WapMap/cooperativeTask.h"
#include <cassert>
#include <iostream>
#include <thread>

static bool IsFiber() {
#ifdef _WIN32
    return IsThreadAFiber();
#else
    return false;
#endif
}

int main() {
    const auto thread = std::this_thread::get_id();
    int steps = 0;
    bool unwound = false;
    struct Scope { bool& done; ~Scope() { done = true; } };
    {
        CooperativeTask task([&](CooperativeTask& task) {
            Scope scope{unwound};
            for (int i = 0; i < 3; ++i) {
                assert(std::this_thread::get_id() == thread);
                ++steps;
                task.Checkpoint();
            }
        });
        assert(!task.Resume(std::chrono::milliseconds(0)) && steps == 1);
        assert(!IsFiber());
        assert(!task.Resume(std::chrono::milliseconds(0)) && steps == 2);
        assert(!unwound);
    }
    assert(unwound && steps == 2); // Cancellation unwinds without doing more work.
    bool started = false;
    { CooperativeTask task([&](CooperativeTask&) { started = true; }); }
    assert(!started); // Cancelling a queued map must not mount its assets.
    CooperativeTask failure([](CooperativeTask&) { throw std::runtime_error("bad asset"); });
    assert(failure.Resume());
    bool caught = false;
    try { failure.RethrowError(); } catch (const std::runtime_error&) { caught = true; }
    assert(caught);
    int completed = 0;
    CooperativeTask first([&](CooperativeTask& task) { task.Checkpoint(); ++completed; });
    CooperativeTask second([&](CooperativeTask& task) { task.Checkpoint(); ++completed; });
    assert(!first.Resume(std::chrono::milliseconds(0)));
    assert(!second.Resume(std::chrono::milliseconds(0)));
    assert(first.Resume() && second.Resume() && completed == 2);
    assert(!IsFiber());
    std::cout << "Cooperative asset task regression checks passed\n";
}
