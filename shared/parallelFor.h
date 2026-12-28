#ifndef H_PARALLELFOR
#define H_PARALLELFOR

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <future>
#include <thread>
#include <vector>

namespace SHR {
    // Calls func(i) for every i in [0, count) on a few threads, including the calling one, and waits for all of them.
    template<typename Func>
    void ParallelFor(size_t count, Func func) {
        std::atomic<size_t> next{0};
        auto worker = [&] {
            for (size_t i = next++; i < count; i = next++) func(i);
        };

        size_t threads = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8);
        threads = std::min(threads, count / 8 + 1); // not worth starting them for just a few items
        std::vector<std::future<void>> helpers;
        for (size_t i = 1; i < threads; i++)
            helpers.push_back(std::async(std::launch::async, worker));
        worker();
        for (auto &helper : helpers) helper.get();
    }
}

#endif // H_PARALLELFOR
