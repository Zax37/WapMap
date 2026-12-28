#ifndef H_PARALLELFOR
#define H_PARALLELFOR

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <future>
#include <thread>
#include <vector>

namespace SHR {
    // Calls func(i) for every i in [0, count) on a few threads and waits for all of them. The calling thread helps,
    // unless whileWaiting is given: then it only keeps calling that, so it can be used to keep the window responsive.
    // If whileWaiting throws, no more items are started and the exception is passed on once the threads are done.
    template<typename Func>
    void ParallelFor(size_t count, Func func, const std::function<void()> &whileWaiting = {}) {
        if (count == 0) return;
        std::atomic<size_t> next{0};
        auto worker = [&] {
            for (size_t i = next++; i < count; i = next++) func(i);
        };

        size_t threads = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8);
        threads = std::min(threads, count / 8 + 1); // not worth starting them for just a few items
        std::vector<std::future<void>> helpers; // they're waited for when it's destroyed
        for (size_t i = whileWaiting ? 0 : 1; i < threads; i++)
            helpers.push_back(std::async(std::launch::async, worker));

        if (whileWaiting) {
            try {
                for (auto &helper : helpers)
                    while (helper.wait_for(std::chrono::milliseconds(1)) != std::future_status::ready)
                        whileWaiting();
            } catch (...) {
                next = count;
                throw;
            }
        } else {
            worker();
        }
        for (auto &helper : helpers) helper.get();
    }
}

#endif // H_PARALLELFOR
